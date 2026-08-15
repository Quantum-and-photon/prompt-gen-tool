#pragma once

// ============================================================
//  NotificationService.h — 应用内通知管理服务
//  单例：内存存储通知列表，支持增删改查与过期清理
// ============================================================

#include <QObject>
#include <QString>
#include <QList>
#include <QDateTime>
#include <QStringList>
#include <QMutex>

struct Notification
{
    QString id;
    QString title;
    QString message;
    QString type;        // info / success / warning / error
    QDateTime createdAt;
    bool read = false;
};

class NotificationService : public QObject
{
    Q_OBJECT
public:
    static NotificationService& instance();
    void initialize();

    // 发送通知
    void notify(const QString& title, const QString& message, const QString& type = "info");
    void notifySuccess(const QString& title, const QString& msg);
    void notifyError(const QString& title, const QString& msg);
    void notifyWarning(const QString& title, const QString& msg);

    // 查询
    QList<Notification> allNotifications() const;
    QList<Notification> unreadNotifications() const;
    int unreadCount() const;

    // 标记已读
    void markRead(const QString& id);
    void markAllRead();

    // 清理
    void clearAll();
    void clearOlderThan(int days);

signals:
    void notificationAdded(const Notification& notification);
    void unreadCountChanged(int count);
    void allCleared();

private:
    NotificationService();
    NotificationService(const NotificationService&) = delete;
    NotificationService& operator=(const NotificationService&) = delete;

    QList<Notification> m_notifications;
    QString m_storagePath;
    QMutex m_mutex;

    void addNotification(const QString& title, const QString& message, const QString& type);
    void emitUnreadChanged();
    void loadFromDisk();
    void saveToDisk();
};
