#pragma once

// ============================================================
//  PromptService.h — 提示词业务服务
//  单例：封装提示词 CRUD / 版本管理 / 模板预览 / LLM 生成
// ============================================================

#include <QObject>
#include <QString>
#include <QList>
#include <QMap>
#include "DataModels.h"
#include "LLMClient.h"

class PromptService : public QObject
{
    Q_OBJECT
public:
    static PromptService& instance();

    // ---- 提示词 CRUD ----
    QList<Prompt> allPrompts();
    QList<Prompt> searchPrompts(const QString& keyword);
    Prompt getPrompt(const QString& id);

    // 保存 (无 id 则新增，有 id 则更新)
    bool savePrompt(Prompt& p);

    bool deletePrompt(const QString& id);

    // 复制提示词 (生成新 id)
    bool duplicatePrompt(const QString& id);

    // ---- 收藏 ----
    bool setFavorited(const QString& id, bool fav);
    QList<Prompt> favoritedPrompts();

    // ---- 使用统计 ----
    bool incrementUsage(const QString& id);

    // ---- 版本管理 ----
    QList<PromptVersion> versionsOf(const QString& id);
    bool saveVersion(const PromptVersion& v);

    // 基于当前提示词内容创建版本快照
    bool createVersionFromCurrent(const Prompt& p);

    // ---- 模板预览 ----
    // 用变量值替换 {{var}} 占位符
    QString previewPrompt(const Prompt& p, const QMap<QString, QString>& variables);

    // ---- LLM 生成 ----
    // DEPRECATED: Synchronous generation — blocks the UI thread.
    // Kept for backward compatibility / worker-thread internal use.
    // Prefer generatePromptAsync() for all UI-facing callers.
    GenerationResult generatePrompt(const Prompt& p,
                                    const QString& userInput,
                                    const QMap<QString, QString>& variables);

    // Async generation — submits to a background worker thread.
    // Returns a task ID (UUID) for tracking/cancellation.
    // Results are delivered via asyncGenerateStarted / asyncGenerateCompleted /
    // asyncGenerateFailed signals.
    QString generatePromptAsync(const Prompt& p,
                                const QString& userInput,
                                const QMap<QString, QString>& variables);

signals:
    void promptSaved(const QString& id);
    void promptDeleted(const QString& id);
    void dataChanged();

    // ---- Async generation signals ----
    void asyncGenerateStarted(const QString& taskId);
    void asyncGenerateCompleted(const QString& taskId, const GenerationResult& result);
    void asyncGenerateFailed(const QString& taskId, const QString& error);

private:
    PromptService();
    PromptService(const PromptService&) = delete;
    PromptService& operator=(const PromptService&) = delete;

    QString resolveModelId(const Prompt& p);
    QString resolveSystemPrompt(const Prompt& p);
};
