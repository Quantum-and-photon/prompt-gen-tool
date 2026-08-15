#pragma once

// ============================================================
//  AsyncGenerationWorker.h — 异步生成任务调度器
//  单例：将 LLM 生成请求调度到后台工作线程，避免阻塞 UI 线程
//
//  架构:
//    - AsyncGenerationWorker (单例, 主线程) 管理任务队列
//    - GenerationTaskWorker (工作线程) 执行同步 LLM 调用
//    - 任务串行执行: 当前任务完成后自动处理下一个
//    - 支持取消: 队列中的任务直接移除; 运行中的任务标记取消
// ============================================================

#include <QObject>
#include <QThread>
#include <QList>
#include <QString>
#include <QMap>
#include <QSet>
#include <QAtomicInt>
#include <atomic>
#include "LLMClient.h"
#include "DataModels.h"

// Register metatype for cross-thread queued signal/slot connections
Q_DECLARE_METATYPE(GenerationRequest)

// ============================================================
//  GenerationTaskWorker — 工作线程中的任务执行器
//  调用 LLMClient::generate() 同步阻塞 (在工作线程中安全)
// ============================================================

class GenerationTaskWorker : public QObject
{
    Q_OBJECT
public:
    explicit GenerationTaskWorker(QObject* parent = nullptr);

    // Mark the currently executing task as cancelled.
    // Thread-safe (atomic). The worker checks this after generate() returns.
    void cancelCurrentTask() { m_cancelled.store(true); }

public slots:
    // Execute a single generation task synchronously.
    // Emits taskDone when finished (success or failure).
    void processTask(const QString& taskId, const GenerationRequest& request);

signals:
    void taskDone(const QString& taskId, const GenerationResult& result);

private:
    std::atomic<bool> m_cancelled{false};
};

// ============================================================
//  AsyncGenerationWorker — 异步生成调度单例
// ============================================================

class AsyncGenerationWorker : public QObject
{
    Q_OBJECT
public:
    static AsyncGenerationWorker& instance();

    // Submit a generation task to be executed in a worker thread.
    // Returns a task ID (UUID) that can be used to track/cancel.
    QString generateAsync(const Prompt& prompt, const QString& userInput,
                          const QMap<QString,QString>& variables);

    // Cancel a specific task by ID.
    // - Queued tasks are removed immediately and taskCancelled is emitted.
    // - Running tasks are marked for cancellation; taskCancelled is emitted
    //   when the LLM call returns.
    void cancelTask(const QString& taskId);

    // Cancel all queued and running tasks.
    void cancelAll();

    // Check if any task is currently running.
    bool isRunning() const { return m_processing; }

signals:
    void taskStarted(const QString& taskId);
    void taskChunkReceived(const QString& taskId, const QString& chunk);
    void taskCompleted(const QString& taskId, const GenerationResult& result, const GenerationRecord& record);
    void taskFailed(const QString& taskId, const QString& error);
    void taskCancelled(const QString& taskId);
    void allTasksCompleted();

private:
    AsyncGenerationWorker();
    ~AsyncGenerationWorker();
    AsyncGenerationWorker(const AsyncGenerationWorker&) = delete;
    AsyncGenerationWorker& operator=(const AsyncGenerationWorker&) = delete;

    QThread m_workerThread;
    GenerationTaskWorker* m_worker = nullptr;

    struct PendingTask {
        QString taskId;
        Prompt prompt;
        QString userInput;
        QMap<QString,QString> variables;
        // Pre-resolved fields (filled in main thread before dispatch)
        QString modelId;
        QString systemPrompt;
        QString renderedContent;
        GenerationRequest request;
    };

    QList<PendingTask> m_queue;
    PendingTask m_currentTask;
    QString m_currentTaskId;
    bool m_processing = false;
    QSet<QString> m_cancelledTaskIds;  // Tasks marked for cancellation

    // Resolve prompt fields in the main thread (safe for DB access)
    void resolveTaskFields(PendingTask& task);

    // Dequeue and dispatch the next task to the worker thread
    void processNext();

    // Called when the worker finishes a task (received via queued signal)
    void onTaskDone(const QString& taskId, const GenerationResult& result);

    // Helper: resolve model ID from prompt / context / config
    QString resolveModelId(const Prompt& p);
    // Helper: resolve system prompt from role / description
    QString resolveSystemPrompt(const Prompt& p);
};
