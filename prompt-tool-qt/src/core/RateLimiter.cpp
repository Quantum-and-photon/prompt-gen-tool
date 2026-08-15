// ============================================================
//  RateLimiter.cpp — API 速率限制器实现 (D-02)
//  滑动窗口算法，单线程 Qt 事件循环，无需互斥锁
// ============================================================

#include "RateLimiter.h"

#include <QDebug>

// ============================================================
//  单例
// ============================================================

RateLimiter& RateLimiter::instance()
{
    static RateLimiter s;
    return s;
}

RateLimiter::RateLimiter()
    : QObject()
{
    // 默认限流配置
    setLimit("llm_api", 60, 60000);  // 60 请求 / 60 秒
    setLimit("batch", 10, 1000);     // 10 请求 / 秒

    qDebug() << "[RateLimiter] Initialized with default limits";
}

// ============================================================
//  配置
// ============================================================

void RateLimiter::setLimit(const QString& key, int maxRequests, int windowMs)
{
    Limit l;
    l.maxRequests = maxRequests;
    l.windowMs = windowMs;
    m_limits.insert(key, l);

    qDebug() << "[RateLimiter] Set limit:" << key
             << "->" << maxRequests << "requests per" << windowMs << "ms";
}

// ============================================================
//  内部辅助
// ============================================================

void RateLimiter::cleanupOldTimestamps(Limit& limit, qint64 now)
{
    while (!limit.timestamps.isEmpty() && (now - limit.timestamps.first()) >= limit.windowMs) {
        limit.timestamps.removeFirst();
    }
}

// ============================================================
//  查询 / 获取
// ============================================================

bool RateLimiter::canProceed(const QString& key)
{
    if (!m_limits.contains(key))
        return true; // 无限制 = 不限流

    Limit& limit = m_limits[key];
    qint64 now = QDateTime::currentMSecsSinceEpoch();
    cleanupOldTimestamps(limit, now);

    return limit.timestamps.size() < limit.maxRequests;
}

bool RateLimiter::acquire(const QString& key)
{
    if (!m_limits.contains(key))
        return true; // 无限制 = 直接放行

    Limit& limit = m_limits[key];
    qint64 now = QDateTime::currentMSecsSinceEpoch();
    cleanupOldTimestamps(limit, now);

    if (limit.timestamps.size() < limit.maxRequests) {
        limit.timestamps.append(now);
        return true;
    }

    return false;
}

int RateLimiter::msUntilNextRequest(const QString& key) const
{
    if (!m_limits.contains(key))
        return 0;

    const Limit& limit = m_limits[key];
    qint64 now = QDateTime::currentMSecsSinceEpoch();

    // 如果窗口内请求数未满，立即可用
    int activeCount = 0;
    for (qint64 ts : limit.timestamps) {
        if ((now - ts) < limit.windowMs)
            activeCount++;
    }

    if (activeCount < limit.maxRequests)
        return 0;

    // 找到窗口内最早的时间戳，计算何时过期
    qint64 oldest = now;
    for (qint64 ts : limit.timestamps) {
        if ((now - ts) < limit.windowMs && ts < oldest)
            oldest = ts;
    }

    qint64 elapsed = now - oldest;
    if (elapsed >= limit.windowMs)
        return 0;

    return static_cast<int>(limit.windowMs - elapsed);
}

int RateLimiter::currentCount(const QString& key) const
{
    if (!m_limits.contains(key))
        return 0;

    const Limit& limit = m_limits[key];
    qint64 now = QDateTime::currentMSecsSinceEpoch();

    int count = 0;
    for (qint64 ts : limit.timestamps) {
        if ((now - ts) < limit.windowMs)
            count++;
    }
    return count;
}

// ============================================================
//  异步请求
// ============================================================

void RateLimiter::requestSlot(const QString& key)
{
    if (acquire(key)) {
        // 获取成功 → 立即通知
        emit ready(key);
    } else {
        // 被限流 → 计算等待时间后重试
        int ms = msUntilNextRequest(key);
        if (ms <= 0)
            ms = 1;

        emit rateLimited(key, ms);

        QTimer::singleShot(ms, this, [this, key]() {
            requestSlot(key);
        });
    }
}

// ============================================================
//  清理
// ============================================================

void RateLimiter::removeLimit(const QString& key)
{
    m_limits.remove(key);
    qDebug() << "[RateLimiter] Removed limit for key:" << key;
}

void RateLimiter::clearAll()
{
    m_limits.clear();
    qDebug() << "[RateLimiter] All limits cleared";
}
