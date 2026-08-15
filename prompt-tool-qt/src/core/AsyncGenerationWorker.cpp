// ============================================================
//  AsyncGenerationWorker.cpp — 异步生成任务调度器实现
//
//  线程模型:
//    主线程: PromptService -> AsyncGenerationWorker (队列管理 / DB 读写 / 成本计算)
//    工作线程: GenerationTaskWorker -> LLMClient::generate() (同步阻塞调用)
//
//    DB 操作 (QSqlDatabase 有线程亲和性) 全部在主线程完成:
//      1. generateAsync() 在主线程解析 systemPrompt / 渲染模板 / 构建 request
//      2. processTask() 在工作线程仅执行 LLMClient::generate()
//      3. onTaskDone() 在主线程创建 GenerationRecord / 计算成本 / 写入 DB
// ============================================================

#include "AsyncGenerationWorker.h"

#include "DatabaseManager.h"
#include "TemplateEngine.h"
#include "AppContext.h"
#include "ConfigManager.h"
#include "CostCalculator.h"

#include <QUuid>
#include <QDebug>
#include <QMetaObject>

// ============================================================
//  GenerationTaskWorker
// ============================================================

GenerationTaskWorker::GenerationTaskWorker(QObject* parent)
    : QObject(parent)
{
}

void GenerationTaskWorker::processTask(const QString& taskId, const GenerationRequest& request)
{
    // Reset cancellation flag for this task
    m_cancelled.store(false);

    qDebug() << "[AsyncWorker] Worker thread processing task" << taskId
             << "model:" << request.model
             << "temp:" << request.temperature
             << "maxTokens:" << request.maxTokens;

    // Synchronous LLM call — blocks this worker thread, NOT the UI thread
    GenerationResult result = LLMClient::instance().generate(request);

    // Check if the task was cancelled during the LLM call
    if (m_cancelled.load()) {
        qDebug() << "[AsyncWorker] Task" << taskId << "was cancelled during generation";
        // Return a result marked as cancelled (success=false, special message)
        result.success = false;
        result.errorMessage = "Task cancelled by user";
    }

    if (result.success) {
        qDebug() << "[AsyncWorker] Task" << taskId
                 << "succeeded — output length:" << result.output.size()
                 << "inputTokens:" << result.inputTokens
                 << "outputTokens:" << result.outputTokens
                 << "duration:" << result.durationMs << "ms";
    } else {
        qDebug() << "[AsyncWorker] Task" << taskId
                 << "failed —" << result.errorMessage;
    }

    emit taskDone(taskId, result);
}

// ============================================================
//  AsyncGenerationWorker — 单例
// ============================================================

AsyncGenerationWorker& AsyncGenerationWorker::instance()
{
    static AsyncGenerationWorker s_instance;
    return s_instance;
}

AsyncGenerationWorker::AsyncGenerationWorker()
    : QObject()
{
    // Register metatype for queued signal/slot connections
    qRegisterMetaType<GenerationRequest>("GenerationRequest");

    // Create worker (no parent — it will be moved to the worker thread)
    m_worker = new GenerationTaskWorker();
    m_worker->moveToThread(&m_workerThread);

    // Clean up worker when thread finishes
    connect(&m_workerThread, &QThread::finished, m_worker, &QObject::deleteLater);

    // Receive results from worker thread (auto = queued connection)
    connect(m_worker, &GenerationTaskWorker::taskDone,
            this, &AsyncGenerationWorker::onTaskDone);

    m_workerThread.start();
    qDebug() << "[AsyncWorker] Worker thread started";
}

AsyncGenerationWorker::~AsyncGenerationWorker()
{
    cancelAll();

    m_workerThread.quit();
    m_workerThread.wait(5000);  // Wait up to 5 seconds
    qDebug() << "[AsyncWorker] Worker thread stopped";
}

// ============================================================
//  提交任务
// ============================================================

QString AsyncGenerationWorker::generateAsync(const Prompt& prompt,
                                             const QString& userInput,
                                             const QMap<QString,QString>& variables)
{
    PendingTask task;
    task.taskId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    task.prompt = prompt;
    task.userInput = userInput;
    task.variables = variables;

    qDebug() << "[AsyncWorker] Submitting task" << task.taskId
             << "for prompt:" << prompt.id << prompt.title;

    m_queue.append(task);

    // If no task is running, start processing immediately
    if (!m_processing)
        processNext();

    return task.taskId;
}

// ============================================================
//  解析提示词字段 (主线程 — DB 访问安全)
// ============================================================

void AsyncGenerationWorker::resolveTaskFields(PendingTask& task)
{
    // 渲染模板内容
    task.renderedContent = TemplateEngine::render(task.prompt.content, task.variables);

    // 解析系统提示词
    task.systemPrompt = resolveSystemPrompt(task.prompt);

    // 解析模型 ID
    task.modelId = resolveModelId(task.prompt);

    // 构建消息列表
    QList<ChatMessage> messages;

    if (!task.systemPrompt.isEmpty()) {
        ChatMessage sysMsg;
        sysMsg.role = "system";
        sysMsg.content = task.systemPrompt;
        messages.append(sysMsg);
    }

    ChatMessage userMsg;
    userMsg.role = "user";
    if (task.userInput.isEmpty()) {
        userMsg.content = task.renderedContent;
    } else {
        userMsg.content = task.renderedContent + "\n\n---\n\n" + task.userInput;
    }
    messages.append(userMsg);

    // 构建生成请求
    task.request.model = task.modelId;
    task.request.messages = messages;
    task.request.temperature = task.prompt.temperature;
    task.request.maxTokens = task.prompt.maxTokens;
    task.request.stream = false;
}

QString AsyncGenerationWorker::resolveModelId(const Prompt& p)
{
    if (!p.modelId.isEmpty())
        return p.modelId;

    QString ctxModel = AppContext::instance().currentModelId();
    if (!ctxModel.isEmpty())
        return ctxModel;

    QString cfgModel = ConfigManager::instance().providerConfig().defaultModel;
    if (!cfgModel.isEmpty())
        return cfgModel;

    return "gpt-3.5-turbo";
}

QString AsyncGenerationWorker::resolveSystemPrompt(const Prompt& p)
{
    if (!p.roleId.isEmpty()) {
        Role role = DatabaseManager::instance().getRole(p.roleId);
        if (!role.systemPrompt.isEmpty())
            return role.systemPrompt;
    }

    if (!p.description.isEmpty())
        return QString("You are a helpful assistant. Task: %1").arg(p.description);

    return QString("You are a helpful assistant.");
}

// ============================================================
//  任务调度
// ============================================================

void AsyncGenerationWorker::processNext()
{
    // No tasks to process
    if (m_queue.isEmpty()) {
        if (m_processing) {
            m_processing = false;
            qDebug() << "[AsyncWorker] All tasks completed";
            emit allTasksCompleted();
        }
        return;
    }

    // Check if there's already a task running
    if (m_processing)
        return;

    // Dequeue the next task
    m_currentTask = m_queue.takeFirst();
    m_currentTaskId = m_currentTask.taskId;
    m_processing = true;

    // Remove from cancelled set if present (stale entry)
    m_cancelledTaskIds.remove(m_currentTaskId);

    // Resolve prompt fields in the main thread (DB-safe)
    resolveTaskFields(m_currentTask);

    qDebug() << "[AsyncWorker] Dispatching task" << m_currentTaskId
             << "to worker thread, model:" << m_currentTask.modelId;

    emit taskStarted(m_currentTaskId);

    // Dispatch to worker thread via queued connection
    QMetaObject::invokeMethod(m_worker, "processTask",
        Qt::QueuedConnection,
        Q_ARG(QString, m_currentTaskId),
        Q_ARG(GenerationRequest, m_currentTask.request));
}

// ============================================================
//  任务完成处理 (主线程 — DB 访问安全)
// ============================================================

void AsyncGenerationWorker::onTaskDone(const QString& taskId, const GenerationResult& result)
{
    // Verify this is the current task
    if (taskId != m_currentTaskId) {
        qDebug() << "[AsyncWorker] Received result for stale task" << taskId
                 << "(current:" << m_currentTaskId << ") — ignoring";
        return;
    }

    const PendingTask& task = m_currentTask;

    // ---- Check if task was cancelled ----
    if (m_cancelledTaskIds.contains(taskId)) {
        m_cancelledTaskIds.remove(taskId);

        qDebug() << "[AsyncWorker] Task" << taskId << "cancelled — discarding result";

        // Record the cancelled attempt in the database
        GenerationRecord record;
        record.id = record.generateId();
        record.promptId = task.prompt.id;
        record.modelId = task.modelId;
        record.systemPrompt = task.systemPrompt;
        record.userInput = task.userInput.isEmpty() ? task.renderedContent : task.userInput;
        record.output = result.output;
        record.temperature = task.prompt.temperature;
        record.maxTokens = task.prompt.maxTokens;
        record.inputTokens = result.inputTokens;
        record.outputTokens = result.outputTokens;
        record.durationMs = result.durationMs;
        record.cost = CostCalculator::instance().calculate(
            task.modelId, result.inputTokens, result.outputTokens);
        record.status = GenerationStatus::Cancelled;
        record.errorMessage = "Task cancelled by user";
        record.createdAt = QDateTime::currentDateTime();
        DatabaseManager::instance().insertGenerationRecord(record);

        emit taskCancelled(taskId);

        m_currentTaskId.clear();
        m_currentTask = PendingTask();
        m_processing = false;
        processNext();
        return;
    }

    // ---- Calculate cost ----
    double cost = CostCalculator::instance().calculate(
        task.modelId, result.inputTokens, result.outputTokens);

    // ---- Create generation record ----
    GenerationRecord record;
    record.id = record.generateId();
    record.promptId = task.prompt.id;
    record.modelId = task.modelId;
    record.systemPrompt = task.systemPrompt;
    record.userInput = task.userInput.isEmpty() ? task.renderedContent : task.userInput;
    record.output = result.output;
    record.temperature = task.prompt.temperature;
    record.maxTokens = task.prompt.maxTokens;
    record.inputTokens = result.inputTokens;
    record.outputTokens = result.outputTokens;
    record.durationMs = result.durationMs;
    record.cost = cost;
    record.status = result.success ? GenerationStatus::Success : GenerationStatus::Failed;
    record.errorMessage = result.errorMessage;
    record.createdAt = QDateTime::currentDateTime();

    DatabaseManager::instance().insertGenerationRecord(record);

    // Increment usage count
    if (!task.prompt.id.isEmpty())
        DatabaseManager::instance().incrementUsage(task.prompt.id);

    // ---- Emit appropriate signal ----
    if (result.success) {
        qDebug() << "[AsyncWorker] Task" << taskId
                 << "completed — cost:" << CostCalculator::formatCost(cost)
                 << "tokens in:" << result.inputTokens
                 << "out:" << result.outputTokens;
        emit taskCompleted(taskId, result, record);
    } else {
        qDebug() << "[AsyncWorker] Task" << taskId
                 << "failed —" << result.errorMessage;
        emit taskFailed(taskId, result.errorMessage);
    }

    // ---- Advance to next task ----
    m_currentTaskId.clear();
    m_currentTask = PendingTask();
    m_processing = false;
    processNext();
}

// ============================================================
//  取消
// ============================================================

void AsyncGenerationWorker::cancelTask(const QString& taskId)
{
    // Check if it's the currently running task
    if (taskId == m_currentTaskId) {
        qDebug() << "[AsyncWorker] Cancelling running task" << taskId;
        m_cancelledTaskIds.insert(taskId);
        if (m_worker)
            m_worker->cancelCurrentTask();
        // taskCancelled will be emitted in onTaskDone when the worker returns
        return;
    }

    // Search the queue
    for (int i = 0; i < m_queue.size(); ++i) {
        if (m_queue[i].taskId == taskId) {
            m_queue.removeAt(i);
            qDebug() << "[AsyncWorker] Cancelled queued task" << taskId;
            emit taskCancelled(taskId);
            return;
        }
    }

    qDebug() << "[AsyncWorker] cancelTask: task not found" << taskId;
}

void AsyncGenerationWorker::cancelAll()
{
    // Cancel all queued tasks
    QList<QString> queuedIds;
    for (const auto& task : m_queue)
        queuedIds.append(task.taskId);
    m_queue.clear();

    for (const auto& id : queuedIds) {
        qDebug() << "[AsyncWorker] Cancelled queued task" << id;
        emit taskCancelled(id);
    }

    // Cancel the running task
    if (m_processing && !m_currentTaskId.isEmpty()) {
        qDebug() << "[AsyncWorker] Cancelling running task" << m_currentTaskId;
        m_cancelledTaskIds.insert(m_currentTaskId);
        if (m_worker)
            m_worker->cancelCurrentTask();
    }
}
