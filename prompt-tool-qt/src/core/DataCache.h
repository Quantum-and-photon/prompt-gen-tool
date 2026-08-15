#pragma once

// ============================================================
//  DataCache.h — 数据缓存层 (D-05)
//  缓存频繁查询的数据，减少数据库访问
//  TTL 60 秒，数据变更时自动失效
// ============================================================

#include <QObject>
#include <QHash>
#include <QVariant>
#include <QDateTime>
#include <QList>

#include "DataModels.h"

class DataCache : public QObject
{
    Q_OBJECT
public:
    static DataCache& instance();

    // 清除所有缓存
    void invalidate();

    // 清除特定缓存
    void invalidatePrompts();
    void invalidateRoles();
    void invalidateTags();
    void invalidateTemplates();
    void invalidateVariables();

    // 缓存查询方法（优先返回缓存，未命中则查 DB 并缓存）
    QList<Prompt> allPrompts();
    QList<Role> allRoles();
    QList<Tag> allTags();
    QList<Template> allTemplates();
    QList<Variable> allVariables();

    // 缓存计数
    int promptCount();

signals:
    // 缓存被失效时发出
    void cacheInvalidated();

private:
    DataCache();
    DataCache(const DataCache&) = delete;
    DataCache& operator=(const DataCache&) = delete;

    // 缓存条目：值 + 时间戳
    struct CacheEntry
    {
        QVariant data;
        QDateTime timestamp;
    };

    // 缓存有效期（毫秒）
    static constexpr int kCacheTtlMs = 60000;

    QHash<QString, CacheEntry> m_cache;

    // 检查缓存是否有效（存在且未过期）
    bool isCacheValid(const QString& key) const;

    // 设置缓存值
    void setCache(const QString& key, const QVariant& data);

    // 连接 DatabaseManager 的 dataChanged 信号
    void connectDatabaseManager();

    // 缓存键名
    static constexpr const char* kKeyPrompts     = "all_prompts";
    static constexpr const char* kKeyRoles       = "all_roles";
    static constexpr const char* kKeyTags       = "all_tags";
    static constexpr const char* kKeyTemplates   = "all_templates";
    static constexpr const char* kKeyVariables   = "all_variables";
    static constexpr const char* kKeyPromptCount = "prompt_count";
};
