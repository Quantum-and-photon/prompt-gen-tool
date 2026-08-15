#include "PromptService.h"

#include "DatabaseManager.h"
#include "TemplateEngine.h"
#include "AppContext.h"
#include "ConfigManager.h"
#include "AsyncGenerationWorker.h"
#include "CostCalculator.h"

#include <QJsonDocument>
#include <QUuid>
#include <QDebug>

// ============================================================
//  PromptService.cpp — 提示词业务服务实现
// ============================================================

PromptService& PromptService::instance()
{
    static PromptService s_instance;
    return s_instance;
}

PromptService::PromptService()
    : QObject()
{
    // Relay async generation signals from the worker
    auto& worker = AsyncGenerationWorker::instance();
    connect(&worker, &AsyncGenerationWorker::taskStarted,
            this, &PromptService::asyncGenerateStarted);
    connect(&worker, &AsyncGenerationWorker::taskCompleted,
            this, [this](const QString& taskId, const GenerationResult& result, const GenerationRecord&) {
        emit asyncGenerateCompleted(taskId, result);
    });
    connect(&worker, &AsyncGenerationWorker::taskFailed,
            this, &PromptService::asyncGenerateFailed);
}

// ---- 提示词 CRUD ----

QList<Prompt> PromptService::allPrompts()
{
    return DatabaseManager::instance().allPrompts();
}

QList<Prompt> PromptService::searchPrompts(const QString& keyword)
{
    return DatabaseManager::instance().searchPrompts(keyword);
}

Prompt PromptService::getPrompt(const QString& id)
{
    return DatabaseManager::instance().getPrompt(id);
}

bool PromptService::savePrompt(Prompt& p)
{
    QDateTime now = QDateTime::currentDateTime();

    if (p.id.isEmpty()) {
        // 新增
        p.id = p.generateId();
        p.createdAt = now;
        p.updatedAt = now;

        if (p.version == 0)
            p.version = 1;

        bool ok = DatabaseManager::instance().insertPrompt(p);
        if (ok) {
            qDebug() << "[PromptService] Inserted prompt:" << p.id << p.title;
            emit promptSaved(p.id);
            emit dataChanged();
        } else {
            qDebug() << "[PromptService] Failed to insert prompt:" << p.title;
        }
        return ok;
    } else {
        // 更新
        p.updatedAt = now;

        // 如果 createdAt 为空，尝试保留原值
        if (!p.createdAt.isValid()) {
            Prompt existing = DatabaseManager::instance().getPrompt(p.id);
            if (existing.createdAt.isValid())
                p.createdAt = existing.createdAt;
            else
                p.createdAt = now;
        }

        bool ok = DatabaseManager::instance().updatePrompt(p);
        if (ok) {
            qDebug() << "[PromptService] Updated prompt:" << p.id << p.title;
            emit promptSaved(p.id);
            emit dataChanged();
        } else {
            qDebug() << "[PromptService] Failed to update prompt:" << p.id;
        }
        return ok;
    }
}

bool PromptService::deletePrompt(const QString& id)
{
    bool ok = DatabaseManager::instance().deletePrompt(id);
    if (ok) {
        qDebug() << "[PromptService] Deleted prompt:" << id;
        emit promptDeleted(id);
        emit dataChanged();
    } else {
        qDebug() << "[PromptService] Failed to delete prompt:" << id;
    }
    return ok;
}

bool PromptService::duplicatePrompt(const QString& id)
{
    Prompt original = DatabaseManager::instance().getPrompt(id);
    if (original.id.isEmpty()) {
        qDebug() << "[PromptService] Cannot duplicate: prompt not found:" << id;
        return false;
    }

    Prompt copy = original;
    copy.id = copy.generateId();
    copy.title = original.title + " (Copy)";
    copy.usageCount = 0;
    copy.version = 1;
    copy.favorited = false;
    copy.createdAt = QDateTime::currentDateTime();
    copy.updatedAt = copy.createdAt;

    bool ok = DatabaseManager::instance().insertPrompt(copy);
    if (ok) {
        qDebug() << "[PromptService] Duplicated prompt:" << id << "->" << copy.id;
        emit promptSaved(copy.id);
        emit dataChanged();
    } else {
        qDebug() << "[PromptService] Failed to duplicate prompt:" << id;
    }
    return ok;
}

// ---- 收藏 ----

bool PromptService::setFavorited(const QString& id, bool fav)
{
    bool ok = DatabaseManager::instance().setFavorited(id, fav);
    if (ok) {
        qDebug() << "[PromptService] Set favorited:" << id << fav;
        emit dataChanged();
    }
    return ok;
}

QList<Prompt> PromptService::favoritedPrompts()
{
    return DatabaseManager::instance().favoritedPrompts();
}

// ---- 使用统计 ----

bool PromptService::incrementUsage(const QString& id)
{
    DatabaseManager::instance().incrementUsage(id);
    qDebug() << "[PromptService] Incremented usage:" << id;
    return true;
}

// ---- 版本管理 ----

QList<PromptVersion> PromptService::versionsOf(const QString& id)
{
    return DatabaseManager::instance().versionsOf(id);
}

bool PromptService::saveVersion(const PromptVersion& v)
{
    bool ok = DatabaseManager::instance().insertVersion(v);
    if (ok)
        qDebug() << "[PromptService] Saved version:" << v.versionNumber << "for prompt:" << v.promptId;
    return ok;
}

bool PromptService::createVersionFromCurrent(const Prompt& p)
{
    QList<PromptVersion> existing = versionsOf(p.id);
    int nextVersion = 1;
    for (const auto& v : existing) {
        if (v.versionNumber >= nextVersion)
            nextVersion = v.versionNumber + 1;
    }

    PromptVersion v;
    v.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    v.promptId = p.id;
    v.versionNumber = nextVersion;
    v.content = p.content;
    v.changeNote = QString("Version %1 snapshot").arg(nextVersion);
    v.createdBy = "system";
    v.createdAt = QDateTime::currentDateTime();

    bool ok = DatabaseManager::instance().insertVersion(v);
    if (ok)
        qDebug() << "[PromptService] Created version" << nextVersion << "for prompt:" << p.id;
    return ok;
}

// ---- 模板预览 ----

QString PromptService::previewPrompt(const Prompt& p, const QMap<QString, QString>& variables)
{
    return TemplateEngine::render(p.content, variables);
}

// ---- LLM 生成 ----

GenerationResult PromptService::generatePrompt(const Prompt& p,
                                               const QString& userInput,
                                               const QMap<QString, QString>& variables)
{
    GenerationResult result;

    // 检查 LLM 客户端是否已配置
    if (!LLMClient::instance().isConfigured()) {
        result.success = false;
        result.errorMessage = "LLM client is not configured. Please set API key and base URL in settings.";
        qDebug() << "[PromptService] LLM not configured";
        return result;
    }

    // 渲染模板内容
    QString renderedContent = TemplateEngine::render(p.content, variables);

    // 解析系统提示词
    QString systemPrompt = resolveSystemPrompt(p);

    // 解析模型 ID
    QString modelId = resolveModelId(p);

    // 构建消息列表
    QList<ChatMessage> messages;

    if (!systemPrompt.isEmpty()) {
        ChatMessage sysMsg;
        sysMsg.role = "system";
        sysMsg.content = systemPrompt;
        messages.append(sysMsg);
    }

    ChatMessage userMsg;
    userMsg.role = "user";
    if (userInput.isEmpty()) {
        userMsg.content = renderedContent;
    } else {
        userMsg.content = renderedContent + "\n\n---\n\n" + userInput;
    }
    messages.append(userMsg);

    // 构建生成请求
    GenerationRequest req;
    req.model = modelId;
    req.messages = messages;
    req.temperature = p.temperature;
    req.maxTokens = p.maxTokens;
    req.stream = false;

    qDebug() << "[PromptService] Generating with model:" << modelId
             << "temp:" << p.temperature << "maxTokens:" << p.maxTokens;

    // 调用 LLM (同步)
    result = LLMClient::instance().generate(req);

    // 记录到数据库
    GenerationRecord record;
    record.id = record.generateId();
    record.promptId = p.id;
    record.modelId = modelId;
    record.systemPrompt = systemPrompt;
    record.userInput = userInput.isEmpty() ? renderedContent : userInput;
    record.output = result.output;
    record.temperature = p.temperature;
    record.maxTokens = p.maxTokens;
    record.inputTokens = result.inputTokens;
    record.outputTokens = result.outputTokens;
    record.durationMs = result.durationMs;
    record.cost = CostCalculator::instance().calculate(modelId, result.inputTokens, result.outputTokens);
    record.status = result.success ? GenerationStatus::Success : GenerationStatus::Failed;
    record.errorMessage = result.errorMessage;
    record.createdAt = QDateTime::currentDateTime();

    DatabaseManager::instance().insertGenerationRecord(record);

    // 增加使用计数
    if (!p.id.isEmpty())
        DatabaseManager::instance().incrementUsage(p.id);

    if (result.success) {
        qDebug() << "[PromptService] Generation success, output length:" << result.output.size()
                 << "inputTokens:" << result.inputTokens
                 << "outputTokens:" << result.outputTokens
                 << "duration:" << result.durationMs << "ms";
    } else {
        qDebug() << "[PromptService] Generation failed:" << result.errorMessage;
    }

    return result;
}

// ---- 异步生成 ----

QString PromptService::generatePromptAsync(const Prompt& p,
                                           const QString& userInput,
                                           const QMap<QString, QString>& variables)
{
    qDebug() << "[PromptService] generatePromptAsync for prompt:" << p.id << p.title;
    return AsyncGenerationWorker::instance().generateAsync(p, userInput, variables);
}

// ---- 私有辅助 ----

QString PromptService::resolveModelId(const Prompt& p)
{
    if (!p.modelId.isEmpty())
        return p.modelId;

    // 尝试从 AppContext 获取当前模型
    QString ctxModel = AppContext::instance().currentModelId();
    if (!ctxModel.isEmpty())
        return ctxModel;

    // 尝试从 ConfigManager 获取默认模型
    QString cfgModel = ConfigManager::instance().providerConfig().defaultModel;
    if (!cfgModel.isEmpty())
        return cfgModel;

    return "gpt-3.5-turbo";  // 最终回退
}

QString PromptService::resolveSystemPrompt(const Prompt& p)
{
    // 如果提示词关联了角色，使用角色的系统提示词
    if (!p.roleId.isEmpty()) {
        Role role = DatabaseManager::instance().getRole(p.roleId);
        if (!role.systemPrompt.isEmpty())
            return role.systemPrompt;
    }

    // 使用提示词描述作为系统提示词
    if (!p.description.isEmpty())
        return QString("You are a helpful assistant. Task: %1").arg(p.description);

    return QString("You are a helpful assistant.");
}
