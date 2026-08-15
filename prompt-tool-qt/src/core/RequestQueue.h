#pragma once

// ============================================================
//  RequestQueue.h — LLM 请求串行化队列 (D-03)
//  支持优先级调度，避免并发请求冲突
// ============================================================

#include <QObject>
#include <QString>
#include <QQueue>
#include <QList>
#include <QHash>
#include <QJsonObject>
#include <functional>

#include "LLMClient.h"

class RequestQueue : public QObject
{
    Q_OBJECT
public:
    enum Priority { Low = 0, Normal = 1, High = 2, Urgent = 3 };

    static RequestQueue& instance();

    // 入队一个生成请求，返回任务 ID
    QString enqueue(const GenerationRequest& req, Priority priority = Normal);

    // 取消排队中的任务（正在执行的任务会调用 LLMClient::cancel）
    bool cancel(const QString& taskId);

    // 暂停 / 恢复队列处理
    void pause();
    void resume();

    // 待处理任务数量
    int pendingCount() const;

    // 队列是否为空
    bool isEmpty() const;

    // 清空队列
    void clear();

signals:
    // 某个任务开始执行
    void requestStarted(const QString& taskId);
    // 某个任务执行完成（成功或失败）
    void requestCompleted(const QString& taskId);
    // 队列已空（所有任务处理完毕）
    void queueEmpty();

private:
    RequestQueue();
    RequestQueue(const RequestQueue&) = delete;
    RequestQueue& operator=(const RequestQueue&) = delete;

    // 排队中的任务项
    struct QueueItem
    {
        QString taskId;
        GenerationRequest request;
        Priority priority;
        bool cancelled;
    };

    QList<QueueItem> m_queue;        // 待处理队列（按优先级排序）
    QString m_currentTaskId;        // 当前正在执行的任务 ID
    bool m_paused;                   // 是否暂停
    bool m_processing;              // 是否正在处理中

    // 取出下一个任务并执行
    void processNext();

    // 按优先级插入队列（保持 Urgent 在前）
    void insertByPriority(const QueueItem& item);

    // 生成唯一任务 ID
    QString generateTaskId() const;

    // 连接 LLMClient 信号
    void connectLLMClient();
};
