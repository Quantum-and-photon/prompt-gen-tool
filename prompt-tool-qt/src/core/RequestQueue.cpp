#include "RequestQueue.h"
#include <QDebug>
#include <QDateTime>
#include <QRandomGenerator>

// ============================================================
//  RequestQueue 实现
// ============================================================

RequestQueue& RequestQueue::instance()
{
    static RequestQueue s;
    return s;
}

RequestQueue::RequestQueue()
    : QObject(nullptr)
    , m_paused(false)
    , m_processing(false)
{
    connectLLMClient();
}

void RequestQueue::connectLLMClient()
{
    // 连接 LLMClient 的完成/失败信号，处理下一个任务
    connect(&LLMClient::instance(), &LLMClient::generationFinished,
            this, [this](const GenerationResult&) {
        m_processing = false;
        if (!m_currentTaskId.isEmpty()) {
            emit requestCompleted(m_currentTaskId);
            m_currentTaskId.clear();
        }
        processNext();
    });

    connect(&LLMClient::instance(), &LLMClient::generationFailed,
            this, [this](const QString&) {
        m_processing = false;
        if (!m_currentTaskId.isEmpty()) {
            emit requestCompleted(m_currentTaskId);
            m_currentTaskId.clear();
        }
        processNext();
    });
}

QString RequestQueue::generateTaskId() const
{
    return QStringLiteral("task-") +
           QString::number(QDateTime::currentMSecsSinceEpoch()) +
           QStringLiteral("-") +
           QString::number(QRandomGenerator::global()->bounded(10000, 99999));
}

void RequestQueue::insertByPriority(const QueueItem& item)
{
    // 按优先级降序插入（Urgent 在前）
    int insertPos = m_queue.size();
    for (int i = 0; i < m_queue.size(); ++i) {
        if (item.priority > m_queue[i].priority) {
            insertPos = i;
            break;
        }
    }
    m_queue.insert(insertPos, item);
}

QString RequestQueue::enqueue(const GenerationRequest& req, Priority priority)
{
    QueueItem item;
    item.taskId = generateTaskId();
    item.request = req;
    item.priority = priority;
    item.cancelled = false;

    insertByPriority(item);

    qDebug() << "请求入队:" << item.taskId
             << "优先级:" << priority
             << "队列大小:" << m_queue.size();

    // 如果没有正在处理的任务且未暂停，立即处理
    if (!m_processing && !m_paused) {
        processNext();
    }

    return item.taskId;
}

bool RequestQueue::cancel(const QString& taskId)
{
    // 在排队队列中查找并移除
    for (int i = 0; i < m_queue.size(); ++i) {
        if (m_queue[i].taskId == taskId) {
            m_queue.removeAt(i);
            qDebug() << "任务已取消（排队中）:" << taskId;
            return true;
        }
    }

    // 如果是当前正在执行的任务，调用 LLMClient 取消
    if (m_currentTaskId == taskId) {
        LLMClient::instance().cancel();
        qDebug() << "任务已取消（执行中）:" << taskId;
        return true;
    }

    return false;
}

void RequestQueue::pause()
{
    m_paused = true;
    qDebug() << "请求队列已暂停";
}

void RequestQueue::resume()
{
    m_paused = false;
    qDebug() << "请求队列已恢复";
    if (!m_processing && !m_queue.isEmpty()) {
        processNext();
    }
}

int RequestQueue::pendingCount() const
{
    return m_queue.size();
}

bool RequestQueue::isEmpty() const
{
    return m_queue.isEmpty() && m_currentTaskId.isEmpty();
}

void RequestQueue::clear()
{
    m_queue.clear();
    qDebug() << "请求队列已清空";
    emit queueEmpty();
}

void RequestQueue::processNext()
{
    // 已暂停或正在处理中，不处理新任务
    if (m_paused || m_processing) {
        if (m_queue.isEmpty() && m_currentTaskId.isEmpty()) {
            emit queueEmpty();
        }
        return;
    }

    // 跳过已取消的任务
    while (!m_queue.isEmpty() && m_queue.first().cancelled) {
        m_queue.removeFirst();
    }

    if (m_queue.isEmpty()) {
        emit queueEmpty();
        return;
    }

    // 取出最高优先级的任务
    QueueItem item = m_queue.takeFirst();
    m_currentTaskId = item.taskId;
    m_processing = true;

    qDebug() << "开始处理任务:" << item.taskId
             << "剩余队列:" << m_queue.size();

    emit requestStarted(item.taskId);

    // 发起 LLM 请求
    LLMClient::instance().generateAsync(item.request);
}