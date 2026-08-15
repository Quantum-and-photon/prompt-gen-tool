#include "DataCache.h"
#include "DatabaseManager.h"
#include <QDebug>
#include <QVariantList>

// ============================================================
//  DataCache 实现
// ============================================================

DataCache& DataCache::instance()
{
    static DataCache s;
    return s;
}

DataCache::DataCache()
{
    connectDatabaseManager();
}

void DataCache::connectDatabaseManager()
{
    // 连接 DatabaseManager 的 dataChanged 信号，数据变更时自动失效缓存
    connect(&DatabaseManager::instance(), &DatabaseManager::dataChanged,
            this, [this]() {
        invalidate();
    });
}

bool DataCache::isCacheValid(const QString& key) const
{
    if (!m_cache.contains(key)) {
        return false;
    }

    const CacheEntry& entry = m_cache[key];
    if (!entry.timestamp.isValid()) {
        return false;
    }

    // 检查是否在 TTL 有效期内
    qint64 ageMs = entry.timestamp.msecsTo(QDateTime::currentDateTime());
    return ageMs >= 0 && ageMs < kCacheTtlMs;
}

void DataCache::setCache(const QString& key, const QVariant& data)
{
    CacheEntry entry;
    entry.data = data;
    entry.timestamp = QDateTime::currentDateTime();
    m_cache[key] = entry;
}

void DataCache::invalidate()
{
    m_cache.clear();
    emit cacheInvalidated();
    qDebug() << "数据缓存已全部清除";
}

void DataCache::invalidatePrompts()
{
    m_cache.remove(kKeyPrompts);
    m_cache.remove(kKeyPromptCount);
}

void DataCache::invalidateRoles()
{
    m_cache.remove(kKeyRoles);
}

void DataCache::invalidateTags()
{
    m_cache.remove(kKeyTags);
}

void DataCache::invalidateTemplates()
{
    m_cache.remove(kKeyTemplates);
}

void DataCache::invalidateVariables()
{
    m_cache.remove(kKeyVariables);
}

QList<Prompt> DataCache::allPrompts()
{
    if (isCacheValid(kKeyPrompts)) {
        // 从缓存反序列化
        QVariantList list = m_cache[kKeyPrompts].data.toList();
        QList<Prompt> result;
        for (const auto& v : list) {
            result.append(Prompt::fromJson(v.toJsonObject()));
        }
        return result;
    }

    // 缓存未命中，查询数据库并缓存
    QList<Prompt> prompts = DatabaseManager::instance().allPrompts();

    QVariantList list;
    for (const auto& p : prompts) {
        list.append(p.toJson());
    }
    setCache(kKeyPrompts, list);

    return prompts;
}

QList<Role> DataCache::allRoles()
{
    if (isCacheValid(kKeyRoles)) {
        QVariantList list = m_cache[kKeyRoles].data.toList();
        QList<Role> result;
        for (const auto& v : list) {
            result.append(Role::fromJson(v.toJsonObject()));
        }
        return result;
    }

    QList<Role> roles = DatabaseManager::instance().allRoles();

    QVariantList list;
    for (const auto& r : roles) {
        list.append(r.toJson());
    }
    setCache(kKeyRoles, list);

    return roles;
}

QList<Tag> DataCache::allTags()
{
    if (isCacheValid(kKeyTags)) {
        QVariantList list = m_cache[kKeyTags].data.toList();
        QList<Tag> result;
        for (const auto& v : list) {
            result.append(Tag::fromJson(v.toJsonObject()));
        }
        return result;
    }

    QList<Tag> tags = DatabaseManager::instance().allTags();

    QVariantList list;
    for (const auto& t : tags) {
        list.append(t.toJson());
    }
    setCache(kKeyTags, list);

    return tags;
}

QList<Template> DataCache::allTemplates()
{
    if (isCacheValid(kKeyTemplates)) {
        QVariantList list = m_cache[kKeyTemplates].data.toList();
        QList<Template> result;
        for (const auto& v : list) {
            result.append(Template::fromJson(v.toJsonObject()));
        }
        return result;
    }

    QList<Template> templates = DatabaseManager::instance().allTemplates();

    QVariantList list;
    for (const auto& t : templates) {
        list.append(t.toJson());
    }
    setCache(kKeyTemplates, list);

    return templates;
}

QList<Variable> DataCache::allVariables()
{
    if (isCacheValid(kKeyVariables)) {
        QVariantList list = m_cache[kKeyVariables].data.toList();
        QList<Variable> result;
        for (const auto& v : list) {
            result.append(Variable::fromJson(v.toJsonObject()));
        }
        return result;
    }

    QList<Variable> variables = DatabaseManager::instance().allVariables();

    QVariantList list;
    for (const auto& v : variables) {
        list.append(v.toJson());
    }
    setCache(kKeyVariables, list);

    return variables;
}

int DataCache::promptCount()
{
    if (isCacheValid(kKeyPromptCount)) {
        return m_cache[kKeyPromptCount].data.toInt();
    }

    int count = DatabaseManager::instance().promptCount();
    setCache(kKeyPromptCount, count);

    return count;
}