#pragma once

#include <QObject>
#include <QString>
#include <QList>
#include <QTimer>
#include <QJsonObject>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QDateTime>
#include <QUuid>

/**
 * @brief 定时任务结构体
 */
struct ScheduledTask {
    QString id;             // 任务ID
    QString name;           // 任务名称
    QString promptId;       // 关联提示词ID
    QString userInput;      // 用户输入
    QString modelId;        // 模型ID
    double temperature;     // 温度
    int maxTokens;          // 最大token数
    QString cronExpression; // 间隔表达式，如 "every_30m"/"every_2h"/"daily_09:00"
    bool enabled;           // 是否启用
    QDateTime lastRun;      // 上次运行时间
    QDateTime nextRun;      // 下次运行时间
    int runCount;           // 运行次数

    QJsonObject toJson() const;
    static ScheduledTask fromJson(const QJsonObject& json);
};

/**
 * @brief C-11 定时任务服务
 *
 * 定时执行生成任务。内部使用 QTimer 每分钟检查一次，
 * 解析简单间隔表达式（如 "every_30m"、"every_2h"、"daily_09:00"）。
 * 触发任务时发出 taskTriggered 信号，由调用方执行实际生成。
 * 任务持久化到 JSON 文件：AppDataLocation/scheduled_tasks.json
 */
class ScheduledTaskService : public QObject
{
    Q_OBJECT
public:
    /**
     * @brief 获取单例实例
     */
    static ScheduledTaskService* instance();

    /**
     * @brief 添加任务
     * @param task 任务数据
     * @return 生成的任务ID
     */
    QString addTask(const ScheduledTask& task);

    /**
     * @brief 更新任务
     */
    bool updateTask(const ScheduledTask& task);

    /**
     * @brief 删除任务
     */
    bool removeTask(const QString& id);

    /**
     * @brief 获取所有任务
     */
    QList<ScheduledTask> allTasks();

    /**
     * @brief 获取已启用的任务
     */
    QList<ScheduledTask> enabledTasks();

    /**
     * @brief 启用任务
     */
    bool enableTask(const QString& id);

    /**
     * @brief 禁用任务
     */
    bool disableTask(const QString& id);

    /**
     * @brief 立即触发一次指定任务
     */
    void triggerNow(const QString& id);

    /**
     * @brief 上报任务执行结果（由执行实际生成的调用方调用）
     * @param taskId 任务ID
     * @param success 是否成功
     */
    void reportCompletion(const QString& taskId, bool success);

signals:
    /**
     * @brief 任务被触发，调用方应执行实际生成
     */
    void taskTriggered(const ScheduledTask& task);
    /**
     * @brief 任务执行完成
     */
    void taskCompleted(const QString& taskId, bool success);
    /**
     * @brief 任务列表发生变化
     */
    void taskListChanged();

private slots:
    void onTimeout();

private:
    explicit ScheduledTaskService(QObject* parent = nullptr);
    ~ScheduledTaskService() override;
    ScheduledTaskService(const ScheduledTaskService&) = delete;
    ScheduledTaskService& operator=(const ScheduledTaskService&) = delete;

    void loadTasks();
    void saveTasks();
    QString storagePath() const;
    QDateTime computeNextRun(const QString& expression, const QDateTime& from) const;
    int indexOfTask(const QString& id) const;

    QTimer m_timer;
    QList<ScheduledTask> m_tasks;
    mutable QMutex m_mutex;
};