#include "NotificationService.h"

#include <QUuid>
#include <QDebug>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QStandardPaths>
#include <QDir>
#include <QMutexLocker>
#include <QFileInfo>

// ============================================================
//  NotificationService.cpp — 应用内通知管理服务实现
// ============================================================

NotificationService& NotificationService::instance()
{
    static NotificationService s_instance;
    return s_instance;
}

NotificationService::NotificationService()
    : QObject()
{
    m_storagePath = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)).filePath("notifications.json");
    loadFromDisk();
}

void NotificationService::initialize()
{
    // 构造函数已完成持久化数据加载，此处预留显式初始化入口
}

void NotificationService::addNotification(const QString& title, const QString& message, const QString& type)
{
    Notification n;
    n.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    n.title = title;
    n.message = message;
    n.type = type;
    n.createdAt = QDateTime::currentDateTime();
    n.read = false;

    m_notifications.prepend(n);  // 最新的在前面

    qDebug() << "[Notification]" << type << ":" << title << "-" << message;

    emit notificationAdded(n);
    emitUnreadChanged();
    saveToDisk();
}

void NotificationService::notify(const QString& title, const QString& message, const QString& type)
{
    addNotification(title, message, type);
}

void NotificationService::notifySuccess(const QString& title, const QString& msg)
{
    addNotification(title, msg, "success");
}

void NotificationService::notifyError(const QString& title, const QString& msg)
{
    addNotification(title, msg, "error");
}

void NotificationService::notifyWarning(const QString& title, const QString& msg)
{
    addNotification(title, msg, "warning");
}

QList<Notification> NotificationService::allNotifications() const
{
    return m_notifications;
}

QList<Notification> NotificationService::unreadNotifications() const
{
    QList<Notification> result;
    for (const auto& n : m_notifications) {
        if (!n.read)
            result.append(n);
    }
    return result;
}

int NotificationService::unreadCount() const
{
    int count = 0;
    for (const auto& n : m_notifications) {
        if (!n.read)
            ++count;
    }
    return count;
}

void NotificationService::markRead(const QString& id)
{
    for (auto& n : m_notifications) {
        if (n.id == id) {
            if (!n.read) {
                n.read = true;
                emitUnreadChanged();
            }
            saveToDisk();
            return;
        }
    }
}

void NotificationService::markAllRead()
{
    bool changed = false;
    for (auto& n : m_notifications) {
        if (!n.read) {
            n.read = true;
            changed = true;
        }
    }
    if (changed)
        emitUnreadChanged();
    saveToDisk();
}

void NotificationService::clearAll()
{
    if (!m_notifications.isEmpty()) {
        m_notifications.clear();
        qDebug() << "[Notification] All notifications cleared";
        emit allCleared();
        emitUnreadChanged();
    }
    saveToDisk();
}

void NotificationService::clearOlderThan(int days)
{
    QDateTime threshold = QDateTime::currentDateTime().addDays(-days);
    int removed = 0;

    auto it = m_notifications.begin();
    while (it != m_notifications.end()) {
        if (it->createdAt < threshold) {
            it = m_notifications.erase(it);
            ++removed;
        } else {
            ++it;
        }
    }

    if (removed > 0) {
        qDebug() << "[Notification] Cleared" << removed << "notifications older than" << days << "days";
        emitUnreadChanged();
    }
    saveToDisk();
}

void NotificationService::emitUnreadChanged()
{
    emit unreadCountChanged(unreadCount());
}

void NotificationService::loadFromDisk()
{
    QMutexLocker lock(&m_mutex);
    QFile f(m_storagePath);
    if (!f.open(QIODevice::ReadOnly)) return;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    m_notifications.clear();
    QJsonArray arr = doc.object().value("notifications").toArray();
    for (const auto& val : arr) {
        QJsonObject obj = val.toObject();
        Notification n;
        n.id = obj["id"].toString();
        n.title = obj["title"].toString();
        n.message = obj["message"].toString();
        n.type = obj["type"].toString();
        n.read = obj["read"].toBool();
        n.createdAt = QDateTime::fromString(obj["createdAt"].toString(), Qt::ISODate);
        m_notifications.append(n);
    }
}

void NotificationService::saveToDisk()
{
    QMutexLocker lock(&m_mutex);
    QJsonArray arr;
    for (const auto& n : m_notifications) {
        QJsonObject obj;
        obj["id"] = n.id;
        obj["title"] = n.title;
        obj["message"] = n.message;
        obj["type"] = n.type;
        obj["read"] = n.read;
        obj["createdAt"] = n.createdAt.toString(Qt::ISODate);
        arr.append(obj);
    }
    QJsonObject root;
    root["notifications"] = arr;
    QDir().mkpath(QFileInfo(m_storagePath).absolutePath());
    QFile f(m_storagePath);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
        f.close();
    }
}
