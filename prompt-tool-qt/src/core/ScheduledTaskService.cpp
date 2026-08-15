#include "ScheduledTaskService.h"
#include <QMutexLocker>
#include <QJsonArray>
#include <QRegularExpression>
#include <QTime>

// ===== ScheduledTask =====

QJsonObject ScheduledTask::toJson() const
{
    QJsonObject obj;
    obj["id"] = id;
    obj["name"] = name;
    obj["promptId"] = promptId;
    obj["userInput"] = userInput;
    obj["modelId"] = modelId;
    obj["temperature"] = temperature;
    obj["maxTokens"] = maxTokens;
    obj["cronExpression"] = cronExpression;
    obj["enabled"] = enabled;
    obj["lastRun"] = lastRun.toString(Qt::ISODate);
    obj["nextRun"] = nextRun.toString(Qt::ISODate);
    obj["runCount"] = runCount;
    return obj;
}

ScheduledTask ScheduledTask::fromJson(const QJsonObject& json)
{
    ScheduledTask task;
    task.id = json.value("id").toString();
    task.name = json.value("name").toString();
    task.promptId = json.value("promptId").toString();
    task.userInput = json.value("userInput").toString();
    task.modelId = json.value("modelId").toString();
    task.temperature = json.value("temperature").toDouble(0.7);
    task.maxTokens = json.value("maxTokens").toInt(2048);
    task.cronExpression = json.value("cronExpression").toString();
    task.enabled = json.value("enabled").toBool(true);
    task.lastRun = QDateTime::fromString(json.value("lastRun").toString(), Qt::ISODate);
    task.nextRun = QDateTime::fromString(json.value("nextRun").toString(), Qt::ISODate);
    task.runCount = json.value("runCount").toInt(0);
    return task;
}

// ===== ScheduledTaskService =====

ScheduledTaskService* ScheduledTaskService::instance()
{
    static ScheduledTaskService s_instance;
    return &s_instance;
}

ScheduledTaskService::ScheduledTaskService(QObject* parent)
    : QObject(parent)
{
    loadTasks();
    // 每分钟检查一次到期任务
    m_timer.setInterval(60 * 1000);
    connect(&m_timer, &QTimer::timeout, this, &ScheduledTaskService::onTimeout);
    m_timer.start();
}

ScheduledTaskService::~ScheduledTaskService()
{
    saveTasks();
}

QString ScheduledTaskService::storagePath() const
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dir.isEmpty()) {
        dir = QDir::currentPath();
    }
    QDir().mkpath(dir);
    return dir + QStringLiteral("/scheduled_tasks.json");
}

void ScheduledTaskService::loadTasks()
{
    QMutexLocker locker(&m_mutex);
    QFile file(storagePath());
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QByteArray data = file.readAll();
    file.close();

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError) return;
    if (!doc.isArray()) return;

    m_tasks.clear();
    const QJsonArray arr = doc.array();
    for (const auto& v : arr) {
        if (v.isObject()) {
            m_tasks.append(ScheduledTask::fromJson(v.toObject()));
        }
    }
}

void ScheduledTaskService::saveTasks()
{
    QMutexLocker locker(&m_mutex);
    QJsonArray arr;
    for (const auto& t : m_tasks) {
        arr.append(t.toJson());
    }
    QJsonDocument doc(arr);

    QFile file(storagePath());
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(doc.toJson(QJsonDocument::Indented));
        file.close();
    }
}

int ScheduledTaskService::indexOfTask(const QString& id) const
{
    for (int i = 0; i < m_tasks.size(); ++i) {
        if (m_tasks[i].id == id) return i;
    }
    return -1;
}

QDateTime ScheduledTaskService::computeNextRun(const QString& expression, const QDateTime& from) const
{
    // 解析简单间隔表达式：
    //   "every_30m"  -> 每 30 分钟
    //   "every_2h"   -> 每 2 小时
    //   "daily_09:00"-> 每天 09:00
    if (expression.startsWith(QStringLiteral("every_"), Qt::CaseInsensitive)) {
        const QString body = expression.mid(6); // 去掉 "every_"
        QRegularExpression re(QStringLiteral("^(\\d+)([mh])$"),
                              QRegularExpression::CaseInsensitiveOption);
        const QRegularExpressionMatch m = re.match(body);
        if (m.hasMatch()) {
            const int value = m.captured(1).toInt();
            const QString unit = m.captured(2).toLower();
            if (unit == QStringLiteral("m")) {
                return from.addSecs(value * 60);
            } else if (unit == QStringLiteral("h")) {
                return from.addSecs(value * 3600);
            }
        }
        // 无法解析时默认每 30 分钟
        return from.addSecs(30 * 60);
    } else if (expression.startsWith(QStringLiteral("daily_"), Qt::CaseInsensitive)) {
        const QString timeStr = expression.mid(6); // 如 "09:00"
        const auto parts = timeStr.split(QStringLiteral(":"));
        if (parts.size() >= 2) {
            const int hour = parts[0].toInt();
            const int minute = parts[1].toInt();
            QDateTime next = from;
            next.setTime(QTime(hour, minute, 0));
            if (next <= from) {
                next = next.addDays(1);
            }
            return next;
        }
        // 无法解析时默认明天当前时间
        return from.addDays(1);
    }
    // 未知表达式，默认 1 小时后
    return from.addSecs(3600);
}

void ScheduledTaskService::onTimeout()
{
    const QDateTime now = QDateTime::currentDateTime();
    QList<ScheduledTask> toTrigger;
    bool changed = false;
    {
        QMutexLocker locker(&m_mutex);
        for (auto& task : m_tasks) {
            if (!task.enabled) continue;
            if (!task.nextRun.isValid()) {
                task.nextRun = computeNextRun(task.cronExpression, now);
                changed = true;
                continue;
            }
            if (now >= task.nextRun) {
                // 标记待触发，更新运行记录与下次运行时间
                toTrigger.append(task);
                task.lastRun = now;
                task.runCount += 1;
                task.nextRun = computeNextRun(task.cronExpression, now);
                changed = true;
            }
        }
    }

    if (changed) {
        saveTasks();
    }

    // 在锁外发出信号，避免重入死锁；由调用方执行实际生成
    for (const auto& t : toTrigger) {
        emit taskTriggered(t);
    }
}

QString ScheduledTaskService::addTask(const ScheduledTask& task)
{
    ScheduledTask t = task;
    if (t.id.isEmpty()) {
        t.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    if (!t.nextRun.isValid()) {
        t.nextRun = computeNextRun(t.cronExpression, QDateTime::currentDateTime());
    }
    {
        QMutexLocker locker(&m_mutex);
        m_tasks.append(t);
    }
    saveTasks();
    emit taskListChanged();
    return t.id;
}

bool ScheduledTaskService::updateTask(const ScheduledTask& task)
{
    {
        QMutexLocker locker(&m_mutex);
        const int idx = indexOfTask(task.id);
        if (idx < 0) return false;
        ScheduledTask updated = task;
        if (!updated.nextRun.isValid()) {
            updated.nextRun = computeNextRun(updated.cronExpression, QDateTime::currentDateTime());
        }
        m_tasks[idx] = updated;
    }
    saveTasks();
    emit taskListChanged();
    return true;
}

bool ScheduledTaskService::removeTask(const QString& id)
{
    {
        QMutexLocker locker(&m_mutex);
        const int idx = indexOfTask(id);
        if (idx < 0) return false;
        m_tasks.removeAt(idx);
    }
    saveTasks();
    emit taskListChanged();
    return true;
}

QList<ScheduledTask> ScheduledTaskService::allTasks()
{
    QMutexLocker locker(&m_mutex);
    return m_tasks;
}

QList<ScheduledTask> ScheduledTaskService::enabledTasks()
{
    QMutexLocker locker(&m_mutex);
    QList<ScheduledTask> result;
    for (const auto& t : m_tasks) {
        if (t.enabled) result.append(t);
    }
    return result;
}

bool ScheduledTaskService::enableTask(const QString& id)
{
    {
        QMutexLocker locker(&m_mutex);
        const int idx = indexOfTask(id);
        if (idx < 0) return false;
        if (m_tasks[idx].enabled) return true;
        m_tasks[idx].enabled = true;
        if (!m_tasks[idx].nextRun.isValid()) {
            m_tasks[idx].nextRun = computeNextRun(m_tasks[idx].cronExpression,
                                                  QDateTime::currentDateTime());
        }
    }
    saveTasks();
    emit taskListChanged();
    return true;
}

bool ScheduledTaskService::disableTask(const QString& id)
{
    {
        QMutexLocker locker(&m_mutex);
        const int idx = indexOfTask(id);
        if (idx < 0) return false;
        if (!m_tasks[idx].enabled) return true;
        m_tasks[idx].enabled = false;
    }
    saveTasks();
    emit taskListChanged();
    return true;
}

void ScheduledTaskService::triggerNow(const QString& id)
{
    ScheduledTask target;
    bool found = false;
    {
        QMutexLocker locker(&m_mutex);
        const int idx = indexOfTask(id);
        if (idx < 0) return;
        const QDateTime now = QDateTime::currentDateTime();
        m_tasks[idx].lastRun = now;
        m_tasks[idx].runCount += 1;
        m_tasks[idx].nextRun = computeNextRun(m_tasks[idx].cronExpression, now);
        target = m_tasks[idx];
        found = true;
    }
    if (found) {
        saveTasks();
        emit taskListChanged();
        // 立即触发，由调用方执行实际生成
        emit taskTriggered(target);
    }
}

void ScheduledTaskService::reportCompletion(const QString& taskId, bool success)
{
    emit taskCompleted(taskId, success);
}