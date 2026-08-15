// ============================================================
//  BatchProcessor.cpp — 批量处理引擎实现
//
//  F-02 修复：
//    重写为基于 LLMClient::generateAsync() 的异步处理模式。
//    原实现在主线程同步循环调用 generatePrompt()，导致 UI 冻结
//    且可能触发 API 速率限制。
//
//    新实现：
//    - 预加载所有提示词到缓存，避免处理期间频繁访问数据库
//    - 使用 generateAsync() 发起非阻塞请求
//    - 通过 LLMClient::generationFinished 信号追踪完成
//    - 顺序模式：项间添加 m_requestDelay 延迟
//    - 并行模式：项间无延迟快速连续处理
//    - cancelBatch() 正确取消在途请求并标记未开始项为 Cancelled
// ============================================================

#include "BatchProcessor.h"

#include "DatabaseManager.h"
#include "TemplateEngine.h"
#include "AppContext.h"
#include "ConfigManager.h"
#include "CostCalculator.h"

#include <QTimer>
#include <QUuid>
#include <QDebug>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonArray>

// ============================================================
//  单例
// ============================================================

BatchProcessor& BatchProcessor::instance()
{
    static BatchProcessor s_instance;
    return s_instance;
}

BatchProcessor::BatchProcessor()
    : QObject()
{
}

// ============================================================
//  并发控制 / 速率限制
// ============================================================

void BatchProcessor::setMaxConcurrent(int max)
{
    // 最小为 1
    m_maxConcurrent = (max < 1) ? 1 : max;
}

int BatchProcessor::maxConcurrent() const
{
    return m_maxConcurrent;
}

void BatchProcessor::setRequestDelay(int ms)
{
    // 最小为 0（无延迟）
    m_requestDelay = (ms < 0) ? 0 : ms;
}

int BatchProcessor::requestDelay() const
{
    return m_requestDelay;
}

// ============================================================
//  启动批量处理
// ============================================================

void BatchProcessor::startBatch(const QList<BatchItem>& items, bool parallel)
{
    if (m_running) {
        qDebug() << "[BatchProcessor] Batch already running, ignoring start request";
        return;
    }

    // 初始化状态
    m_items = items;
    m_currentIndex = 0;
    m_cancelled = false;
    m_running = true;
    m_parallel = parallel;
    m_requestInFlight = false;
    m_result = BatchResult();
    m_result.total = items.size();
    m_promptCache.clear();

    // 确保每个 item 有 id，状态重置为 Pending
    for (auto& item : m_items) {
        if (item.id.isEmpty())
            item.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        item.status = GenerationStatus::Pending;
        item.output.clear();
        item.error.clear();
    }

    // 预加载所有提示词到缓存
    for (const auto& item : m_items) {
        if (!m_promptCache.contains(item.promptId)) {
            Prompt p = DatabaseManager::instance().getPrompt(item.promptId);
            m_promptCache.insert(item.promptId, p);
        }
    }

    qDebug() << "[BatchProcessor] Starting batch:" << items.size()
             << "items, parallel:" << parallel
             << "requestDelay:" << m_requestDelay << "ms"
             << "maxConcurrent:" << m_maxConcurrent;

    // 连接 LLMClient 完成信号
    connect(&LLMClient::instance(), &LLMClient::generationFinished,
            this, &BatchProcessor::onGenerationFinished);

    emit batchStarted(items.size());

    if (items.isEmpty()) {
        finishBatch();
        return;
    }

    // 启动第一项
    QTimer::singleShot(0, this, &BatchProcessor::startNextItem);
}

// ============================================================
//  取消
// ============================================================

void BatchProcessor::cancelBatch()
{
    if (!m_running) {
        qDebug() << "[BatchProcessor] No batch running to cancel";
        return;
    }

    m_cancelled = true;
    qDebug() << "[BatchProcessor] Cancellation requested, current index:" << m_currentIndex;

    // 如果有在途请求，取消它（generationFinished 会被触发）
    if (m_requestInFlight) {
        LLMClient::instance().cancel();
    }
    // 如果没有在途请求（如在项间延迟中），下一个 startNextItem 调用会处理取消
}

// ============================================================
//  状态查询
// ============================================================

bool BatchProcessor::isRunning() const
{
    return m_running;
}

int BatchProcessor::progress() const
{
    if (m_result.total == 0)
        return 0;
    int completed = m_result.success + m_result.failed + m_result.cancelled;
    return (completed * 100) / m_result.total;
}

// ============================================================
//  处理下一项
// ============================================================

void BatchProcessor::startNextItem()
{
    // 检查取消
    if (m_cancelled) {
        cancelRemainingItems();
        finishBatch();
        return;
    }

    // 检查是否完成所有项
    if (m_currentIndex >= m_items.size()) {
        finishBatch();
        return;
    }

    BatchItem& item = m_items[m_currentIndex];

    // 从缓存获取提示词
    Prompt p = m_promptCache.value(item.promptId);
    if (p.id.isEmpty()) {
        // 提示词未找到
        item.status = GenerationStatus::Failed;
        item.error = QString("Prompt not found: %1").arg(item.promptId);
        m_result.failed++;
        qDebug() << "[BatchProcessor] Item" << m_currentIndex << "failed: prompt not found";
        emit itemCompleted(item);
        emit progressChanged(progress());
        m_currentIndex++;
        scheduleNext();
        return;
    }

    // 检查 LLM 是否已配置
    if (!LLMClient::instance().isConfigured()) {
        item.status = GenerationStatus::Failed;
        item.error = "LLM client is not configured. Please set API key and base URL in settings.";
        m_result.failed++;
        qDebug() << "[BatchProcessor] Item" << m_currentIndex << "failed: LLM not configured";
        emit itemCompleted(item);
        emit progressChanged(progress());
        m_currentIndex++;
        scheduleNext();
        return;
    }

    // 构建请求并启动异步生成
    item.status = GenerationStatus::Running;
    GenerationRequest req = buildRequest(p, item);

    qDebug() << "[BatchProcessor] Starting async generation for item" << m_currentIndex
             << "model:" << m_currentModelId
             << "temp:" << p.temperature
             << "maxTokens:" << p.maxTokens;

    m_requestInFlight = true;
    LLMClient::instance().generateAsync(req);
}

// ============================================================
//  异步生成完成回调
// ============================================================

void BatchProcessor::onGenerationFinished(const GenerationResult& result)
{
    // 忽略非批次请求的完成信号
    if (!m_running || !m_requestInFlight) {
        return;
    }

    m_requestInFlight = false;

    BatchItem& item = m_items[m_currentIndex];

    if (m_cancelled) {
        // 批次已取消，当前项标记为 Cancelled
        item.status = GenerationStatus::Cancelled;
        item.error = "Cancelled by user";
        m_result.cancelled++;
        qDebug() << "[BatchProcessor] Item" << m_currentIndex << "cancelled";
    } else if (result.success) {
        item.status = GenerationStatus::Success;
        item.output = result.output;
        m_result.success++;
        qDebug() << "[BatchProcessor] Item" << m_currentIndex
                 << "success, output length:" << result.output.size()
                 << "duration:" << result.durationMs << "ms";
        // 记录到数据库
        recordGeneration(item, result);
    } else {
        item.status = GenerationStatus::Failed;
        item.error = result.errorMessage;
        m_result.failed++;
        qDebug() << "[BatchProcessor] Item" << m_currentIndex
                 << "failed:" << result.errorMessage;
        // 即使失败也记录（状态为 Failed）
        recordGeneration(item, result);
    }

    emit itemCompleted(item);
    emit progressChanged(progress());

    m_currentIndex++;
    scheduleNext();
}

// ============================================================
//  调度下一项
// ============================================================

void BatchProcessor::scheduleNext()
{
    // 检查取消
    if (m_cancelled) {
        cancelRemainingItems();
        finishBatch();
        return;
    }

    // 检查是否完成
    if (m_currentIndex >= m_items.size()) {
        finishBatch();
        return;
    }

    // 顺序模式：添加延迟；并行模式：无延迟
    int delay = m_parallel ? 0 : m_requestDelay;
    QTimer::singleShot(delay, this, &BatchProcessor::startNextItem);
}

// ============================================================
//  取消剩余项
// ============================================================

void BatchProcessor::cancelRemainingItems()
{
    for (int i = m_currentIndex; i < m_items.size(); ++i) {
        if (m_items[i].status == GenerationStatus::Pending ||
            m_items[i].status == GenerationStatus::Running) {
            m_items[i].status = GenerationStatus::Cancelled;
            m_items[i].error = "Cancelled by user";
            m_result.cancelled++;
            emit itemCompleted(m_items[i]);
        }
    }
    emit progressChanged(progress());
}

// ============================================================
//  完成批次
// ============================================================

void BatchProcessor::finishBatch()
{
    m_running = false;
    m_requestInFlight = false;
    m_result.items = m_items;

    // 断开 LLMClient 信号连接
    disconnect(&LLMClient::instance(), &LLMClient::generationFinished,
               this, &BatchProcessor::onGenerationFinished);

    qDebug() << "[BatchProcessor] Batch completed -"
             << "total:" << m_result.total
             << "success:" << m_result.success
             << "failed:" << m_result.failed
             << "cancelled:" << m_result.cancelled;

    emit progressChanged(100);
    emit batchCompleted(m_result);
}

// ============================================================
//  请求构建
// ============================================================

GenerationRequest BatchProcessor::buildRequest(const Prompt& p, const BatchItem& item)
{
    // 保存当前提示词上下文，供结果记录使用
    m_currentPrompt = p;
    m_currentRenderedContent = TemplateEngine::render(p.content, item.variables);
    m_currentSystemPrompt = resolveSystemPrompt(p);
    m_currentModelId = resolveModelId(p);

    // 构建消息列表
    QList<ChatMessage> messages;

    if (!m_currentSystemPrompt.isEmpty()) {
        ChatMessage sysMsg;
        sysMsg.role = "system";
        sysMsg.content = m_currentSystemPrompt;
        messages.append(sysMsg);
    }

    ChatMessage userMsg;
    userMsg.role = "user";
    if (item.userInput.isEmpty()) {
        userMsg.content = m_currentRenderedContent;
    } else {
        userMsg.content = m_currentRenderedContent + "\n\n---\n\n" + item.userInput;
    }
    messages.append(userMsg);

    // 构建生成请求
    GenerationRequest req;
    req.model = m_currentModelId;
    req.messages = messages;
    req.temperature = p.temperature;
    req.maxTokens = p.maxTokens;
    req.stream = false;

    return req;
}

QString BatchProcessor::resolveModelId(const Prompt& p)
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

QString BatchProcessor::resolveSystemPrompt(const Prompt& p)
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

// ============================================================
//  生成结果记录
// ============================================================

void BatchProcessor::recordGeneration(const BatchItem& item, const GenerationResult& result)
{
    if (m_currentPrompt.id.isEmpty())
        return;

    GenerationRecord record;
    record.id = record.generateId();
    record.promptId = m_currentPrompt.id;
    record.modelId = m_currentModelId;
    record.systemPrompt = m_currentSystemPrompt;
    record.userInput = item.userInput.isEmpty() ? m_currentRenderedContent : item.userInput;
    record.output = result.output;
    record.temperature = m_currentPrompt.temperature;
    record.maxTokens = m_currentPrompt.maxTokens;
    record.inputTokens = result.inputTokens;
    record.outputTokens = result.outputTokens;
    record.durationMs = result.durationMs;
    record.cost = CostCalculator::instance().calculate(m_currentModelId, result.inputTokens, result.outputTokens);
    record.status = result.success ? GenerationStatus::Success : GenerationStatus::Failed;
    record.errorMessage = result.errorMessage;
    record.createdAt = QDateTime::currentDateTime();

    DatabaseManager::instance().insertGenerationRecord(record);

    // 增加使用计数
    DatabaseManager::instance().incrementUsage(m_currentPrompt.id);
}
