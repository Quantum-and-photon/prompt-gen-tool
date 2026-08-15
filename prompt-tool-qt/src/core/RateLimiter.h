#pragma once

// ============================================================
//  RateLimiter.h — API 速率限制器 (D-02)
//  单例：滑动窗口令牌桶，按 key 独立限流
// ============================================================

#include <QObject>
#include <QString>
#include <QHash>
#include <QDateTime>
#include <QTimer>
#include <QList>

class RateLimiter : public QObject
{
    Q_OBJECT
public:
    static RateLimiter& instance();

    // Configure rate limit (maxRequests per windowMs)
    void setLimit(const QString& key, int maxRequests, int windowMs);

    // Check if a request can be made right now
    bool canProceed(const QString& key);

    // Acquire a slot (returns true if allowed, false if rate limited)
    bool acquire(const QString& key);

    // Get milliseconds until next request is allowed
    int msUntilNextRequest(const QString& key) const;

    // Wait for permission (async - emits ready signal)
    void requestSlot(const QString& key);

    // Get current request count in window
    int currentCount(const QString& key) const;

    // Remove a key's limit
    void removeLimit(const QString& key);

    // Clear all limits
    void clearAll();

signals:
    void ready(const QString& key);
    void rateLimited(const QString& key, int msUntilNext);

private:
    RateLimiter();
    RateLimiter(const RateLimiter&) = delete;
    RateLimiter& operator=(const RateLimiter&) = delete;

    struct Limit {
        int maxRequests;
        int windowMs;
        QList<qint64> timestamps; // epoch ms of requests in current window
    };

    QHash<QString, Limit> m_limits;

    void cleanupOldTimestamps(Limit& limit, qint64 now);
};
