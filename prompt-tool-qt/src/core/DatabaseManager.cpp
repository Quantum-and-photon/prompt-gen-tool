// ============================================================
//  DatabaseManager.cpp — SQLite 本地存储实现
//  表: prompts / prompt_versions / roles / tags / templates
//       / variables / generation_records / favorites
// ============================================================

#include "DatabaseManager.h"
#include "SchemaMigration.h"

#include <QSqlQuery>
#include <QSqlError>
#include <QSqlRecord>
#include <QVariant>
#include <QStandardPaths>
#include <QDir>
#include <QJsonDocument>
#include <QJsonArray>
#include <QDebug>
#include <QDateTime>
#include <QUuid>

// ============================================================
//  单例
// ============================================================

DatabaseManager& DatabaseManager::instance()
{
    static DatabaseManager s;
    return s;
}

DatabaseManager::DatabaseManager()
{
    // 数据库路径: %APPDATA%/PromptGen/data.db
    QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dataDir);
    m_dbPath = QDir(dataDir).filePath("promptool.db");
}

// ============================================================
//  初始化
// ============================================================

// Forward declarations
static Prompt queryToPrompt(const QSqlQuery& q);
static Role queryToRole(const QSqlQuery& q);

bool DatabaseManager::initialize()
{
    m_db = QSqlDatabase::addDatabase("QSQLITE", "promptool");
    m_db.setDatabaseName(m_dbPath);

    if (!m_db.open()) {
        qWarning() << "[DatabaseManager] 无法打开数据库:" << m_db.lastError().text();
        return false;
    }

    // 启用外键 + WAL 模式 + 忙等待
    m_db.exec("PRAGMA foreign_keys = ON;");
    m_db.exec("PRAGMA journal_mode = WAL;");
    m_db.exec("PRAGMA busy_timeout = 5000;");  // 并发访问时等待 5 秒

    if (!createTables()) {
        qWarning() << "[DatabaseManager] 创建表失败";
        return false;
    }

    // F-05: Schema 版本管理
    if (!SchemaMigration::instance().migrate(m_db)) {
        qWarning() << "[DatabaseManager] Schema 迁移失败";
        return false;
    }

    qDebug() << "[DatabaseManager] 数据库初始化成功:" << m_dbPath;
    return true;
}

bool DatabaseManager::createTables()
{
    QSqlQuery q(m_db);

    // 提示词表
    if (!q.exec(
        "CREATE TABLE IF NOT EXISTS prompts ("
        "  id TEXT PRIMARY KEY,"
        "  title TEXT NOT NULL DEFAULT '',"
        "  content TEXT NOT NULL DEFAULT '',"
        "  description TEXT NOT NULL DEFAULT '',"
        "  category_id TEXT NOT NULL DEFAULT '',"
        "  role_id TEXT NOT NULL DEFAULT '',"
        "  model_id TEXT NOT NULL DEFAULT '',"
        "  type INTEGER NOT NULL DEFAULT 0,"
        "  status INTEGER NOT NULL DEFAULT 0,"
        "  security_score INTEGER NOT NULL DEFAULT -1,"
        "  temperature REAL NOT NULL DEFAULT 0.7,"
        "  max_tokens INTEGER NOT NULL DEFAULT 2048,"
        "  version INTEGER NOT NULL DEFAULT 1,"
        "  usage_count INTEGER NOT NULL DEFAULT 0,"
        "  favorited INTEGER NOT NULL DEFAULT 0,"
        "  tags TEXT NOT NULL DEFAULT '[]',"
        "  created_at TEXT NOT NULL DEFAULT '',"
        "  updated_at TEXT NOT NULL DEFAULT ''"
        ")")) {
        qWarning() << "创建 prompts 表失败:" << q.lastError().text();
        return false;
    }

    // 版本历史表
    if (!q.exec(
        "CREATE TABLE IF NOT EXISTS prompt_versions ("
        "  id TEXT PRIMARY KEY,"
        "  prompt_id TEXT NOT NULL,"
        "  version_number INTEGER NOT NULL DEFAULT 0,"
        "  content TEXT NOT NULL DEFAULT '',"
        "  change_note TEXT NOT NULL DEFAULT '',"
        "  created_by TEXT NOT NULL DEFAULT '',"
        "  created_at TEXT NOT NULL DEFAULT ''"
        ")")) {
        qWarning() << "创建 prompt_versions 表失败:" << q.lastError().text();
        return false;
    }

    // 角色表
    if (!q.exec(
        "CREATE TABLE IF NOT EXISTS roles ("
        "  id TEXT PRIMARY KEY,"
        "  name TEXT NOT NULL DEFAULT '',"
        "  description TEXT NOT NULL DEFAULT '',"
        "  system_prompt TEXT NOT NULL DEFAULT '',"
        "  icon TEXT NOT NULL DEFAULT '',"
        "  output_style TEXT NOT NULL DEFAULT '',"
        "  capabilities TEXT NOT NULL DEFAULT '[]',"
        "  usage_count INTEGER NOT NULL DEFAULT 0,"
        "  created_at TEXT NOT NULL DEFAULT ''"
        ")")) {
        qWarning() << "创建 roles 表失败:" << q.lastError().text();
        return false;
    }

    // 标签表
    if (!q.exec(
        "CREATE TABLE IF NOT EXISTS tags ("
        "  id TEXT PRIMARY KEY,"
        "  name TEXT NOT NULL DEFAULT '',"
        "  color TEXT NOT NULL DEFAULT '',"
        "  parent_id TEXT NOT NULL DEFAULT '',"
        "  prompt_count INTEGER NOT NULL DEFAULT 0,"
        "  created_at TEXT NOT NULL DEFAULT ''"
        ")")) {
        qWarning() << "创建 tags 表失败:" << q.lastError().text();
        return false;
    }

    // 分类表
    if (!q.exec(
        "CREATE TABLE IF NOT EXISTS categories ("
        "  id TEXT PRIMARY KEY,"
        "  name TEXT NOT NULL DEFAULT '',"
        "  description TEXT NOT NULL DEFAULT '',"
        "  parent_id TEXT NOT NULL DEFAULT '',"
        "  color TEXT NOT NULL DEFAULT '',"
        "  icon TEXT NOT NULL DEFAULT '',"
        "  sort_order INTEGER NOT NULL DEFAULT 0,"
        "  prompt_count INTEGER NOT NULL DEFAULT 0,"
        "  created_at TEXT NOT NULL DEFAULT ''"
        ")")) {
        qWarning() << "创建 categories 表失败:" << q.lastError().text();
        return false;
    }

    // 模板表
    if (!q.exec(
        "CREATE TABLE IF NOT EXISTS templates ("
        "  id TEXT PRIMARY KEY,"
        "  name TEXT NOT NULL DEFAULT '',"
        "  description TEXT NOT NULL DEFAULT '',"
        "  content TEXT NOT NULL DEFAULT '',"
        "  category TEXT NOT NULL DEFAULT '',"
        "  variables TEXT NOT NULL DEFAULT '[]',"
        "  usage_count INTEGER NOT NULL DEFAULT 0,"
        "  created_at TEXT NOT NULL DEFAULT '',"
        "  updated_at TEXT NOT NULL DEFAULT ''"
        ")")) {
        qWarning() << "创建 templates 表失败:" << q.lastError().text();
        return false;
    }

    // 变量表
    if (!q.exec(
        "CREATE TABLE IF NOT EXISTS variables ("
        "  id TEXT PRIMARY KEY,"
        "  name TEXT NOT NULL DEFAULT '',"
        "  description TEXT NOT NULL DEFAULT '',"
        "  type INTEGER NOT NULL DEFAULT 0,"
        "  scope TEXT NOT NULL DEFAULT '',"
        "  default_value TEXT NOT NULL DEFAULT '',"
        "  allowed_values TEXT NOT NULL DEFAULT '[]',"
        "  ref_count INTEGER NOT NULL DEFAULT 0,"
        "  created_at TEXT NOT NULL DEFAULT ''"
        ")")) {
        qWarning() << "创建 variables 表失败:" << q.lastError().text();
        return false;
    }

    // 生成记录表
    if (!q.exec(
        "CREATE TABLE IF NOT EXISTS generation_records ("
        "  id TEXT PRIMARY KEY,"
        "  prompt_id TEXT NOT NULL DEFAULT '',"
        "  model_id TEXT NOT NULL DEFAULT '',"
        "  system_prompt TEXT NOT NULL DEFAULT '',"
        "  user_input TEXT NOT NULL DEFAULT '',"
        "  output TEXT NOT NULL DEFAULT '',"
        "  temperature REAL NOT NULL DEFAULT 0.7,"
        "  max_tokens INTEGER NOT NULL DEFAULT 2048,"
        "  input_tokens INTEGER NOT NULL DEFAULT 0,"
        "  output_tokens INTEGER NOT NULL DEFAULT 0,"
        "  cost REAL NOT NULL DEFAULT 0.0,"
        "  duration_ms INTEGER NOT NULL DEFAULT 0,"
        "  status INTEGER NOT NULL DEFAULT 0,"
        "  error_message TEXT NOT NULL DEFAULT '',"
        "  created_at TEXT NOT NULL DEFAULT ''"
        ")")) {
        qWarning() << "创建 generation_records 表失败:" << q.lastError().text();
        return false;
    }

    // 索引
    q.exec("CREATE INDEX IF NOT EXISTS idx_prompts_category ON prompts(category_id);");
    q.exec("CREATE INDEX IF NOT EXISTS idx_prompts_role ON prompts(role_id);");
    q.exec("CREATE INDEX IF NOT EXISTS idx_versions_prompt ON prompt_versions(prompt_id);");
    q.exec("CREATE INDEX IF NOT EXISTS idx_gen_prompt ON generation_records(prompt_id);");
    q.exec("CREATE INDEX IF NOT EXISTS idx_gen_created ON generation_records(created_at DESC);");
    q.exec("CREATE INDEX IF NOT EXISTS idx_categories_parent ON categories(parent_id);");

    return true;
}

// ============================================================
//  线程安全连接获取
// ============================================================

QSqlDatabase DatabaseManager::database() const
{
    return QSqlDatabase::database("promptool");
}

// ============================================================
//  事务管理
// ============================================================

bool DatabaseManager::beginTransaction()
{
    QSqlDatabase db = database();
    if (!db.isOpen()) {
        qWarning() << "[DatabaseManager] beginTransaction: database not open";
        return false;
    }
    bool ok = db.transaction();
    if (!ok)
        qWarning() << "[DatabaseManager] beginTransaction failed:" << db.lastError().text();
    return ok;
}

bool DatabaseManager::commitTransaction()
{
    QSqlDatabase db = database();
    bool ok = db.commit();
    if (!ok)
        qWarning() << "[DatabaseManager] commitTransaction failed:" << db.lastError().text();
    return ok;
}

bool DatabaseManager::rollbackTransaction()
{
    QSqlDatabase db = database();
    bool ok = db.rollback();
    if (!ok)
        qWarning() << "[DatabaseManager] rollbackTransaction failed:" << db.lastError().text();
    return ok;
}

bool DatabaseManager::executeInTransaction(const std::function<bool()>& operation)
{
    if (!beginTransaction()) {
        return false;
    }

    bool ok = false;
    try {
        ok = operation();
    } catch (const std::exception& e) {
        qWarning() << "[DatabaseManager] executeInTransaction exception:" << e.what();
        rollbackTransaction();
        return false;
    }

    if (ok) {
        return commitTransaction();
    } else {
        rollbackTransaction();
        return false;
    }
}

// ============================================================
//  提示词 CRUD
// ============================================================

bool DatabaseManager::insertPrompt(const Prompt& p)
{
    // L-11: 提示词去重检查
    QSqlQuery checkQ(database());
    checkQ.prepare("SELECT id FROM prompts WHERE title = ? AND content = ? AND is_deleted = 0 LIMIT 1");
    checkQ.addBindValue(p.title);
    checkQ.addBindValue(p.content);
    if (checkQ.exec() && checkQ.next()) {
        qWarning() << "[DB] 提示词已存在(标题和内容重复):" << checkQ.value(0).toString();
        return false;
    }

    QSqlQuery q(m_db);
    q.prepare(
        "INSERT OR REPLACE INTO prompts "
        "(id, title, content, description, category_id, role_id, model_id, "
        " type, status, security_score, temperature, max_tokens, version, "
        " usage_count, favorited, tags, created_at, updated_at) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");

    q.addBindValue(p.id);
    q.addBindValue(p.title);
    q.addBindValue(p.content);
    q.addBindValue(p.description);
    q.addBindValue(p.categoryId);
    q.addBindValue(p.roleId);
    q.addBindValue(p.modelId);
    q.addBindValue(static_cast<int>(p.type));
    q.addBindValue(static_cast<int>(p.status));
    q.addBindValue(p.securityScore);
    q.addBindValue(p.temperature);
    q.addBindValue(p.maxTokens);
    q.addBindValue(p.version);
    q.addBindValue(p.usageCount);
    q.addBindValue(p.favorited ? 1 : 0);

    // tags → JSON array string
    QJsonArray tagArr;
    for (const auto& t : p.tags) tagArr.append(t);
    q.addBindValue(QString::fromUtf8(QJsonDocument(tagArr).toJson(QJsonDocument::Compact)));

    q.addBindValue(p.createdAt.toString(Qt::ISODate));
    q.addBindValue(p.updatedAt.toString(Qt::ISODate));

    bool ok = q.exec();
    if (!ok) qWarning() << "[DB] insertPrompt 失败:" << q.lastError().text();
    if (ok) emit dataChanged();
    return ok;
}

bool DatabaseManager::updatePrompt(const Prompt& p)
{
    return insertPrompt(p);  // INSERT OR REPLACE 语义
}

bool DatabaseManager::deletePrompt(const QString& id)
{
    // 使用事务确保级联删除的原子性
    bool ok = executeInTransaction([&]() {
        QSqlDatabase db = database();

        // 1. 删除版本历史
        QSqlQuery qv(db);
        qv.prepare("DELETE FROM prompt_versions WHERE prompt_id = ?");
        qv.addBindValue(id);
        if (!qv.exec()) {
            qWarning() << "[DB] deletePrompt: 删除版本失败:" << qv.lastError().text();
            return false;
        }

        // 2. 删除生成记录
        QSqlQuery qg(db);
        qg.prepare("DELETE FROM generation_records WHERE prompt_id = ?");
        qg.addBindValue(id);
        if (!qg.exec()) {
            qWarning() << "[DB] deletePrompt: 删除生成记录失败:" << qg.lastError().text();
            return false;
        }

        // 3. 删除提示词本身
        QSqlQuery qp(db);
        qp.prepare("DELETE FROM prompts WHERE id = ?");
        qp.addBindValue(id);
        if (!qp.exec()) {
            qWarning() << "[DB] deletePrompt 失败:" << qp.lastError().text();
            return false;
        }

        return true;
    });

    if (ok) emit dataChanged();
    return ok;
}

// ============================================================
//  软删除 / 归档
// ============================================================

bool DatabaseManager::softDeletePrompt(const QString& id)
{
    // status 2 = Archived
    QSqlDatabase db = database();
    QSqlQuery q(db);
    q.prepare("UPDATE prompts SET status = 2, updated_at = ? WHERE id = ?");
    q.addBindValue(QDateTime::currentDateTime().toString(Qt::ISODate));
    q.addBindValue(id);
    bool ok = q.exec();
    if (!ok)
        qWarning() << "[DB] softDeletePrompt 失败:" << q.lastError().text();
    if (ok) emit dataChanged();
    return ok;
}

bool DatabaseManager::restorePrompt(const QString& id)
{
    // status 1 = Active
    QSqlDatabase db = database();
    QSqlQuery q(db);
    q.prepare("UPDATE prompts SET status = 1, updated_at = ? WHERE id = ?");
    q.addBindValue(QDateTime::currentDateTime().toString(Qt::ISODate));
    q.addBindValue(id);
    bool ok = q.exec();
    if (!ok)
        qWarning() << "[DB] restorePrompt 失败:" << q.lastError().text();
    if (ok) emit dataChanged();
    return ok;
}

QList<Prompt> DatabaseManager::archivedPrompts()
{
    QList<Prompt> list;
    QSqlDatabase db = database();
    QSqlQuery q(db);
    if (q.exec("SELECT * FROM prompts WHERE status = 2 ORDER BY updated_at DESC")) {
        while (q.next()) list.append(queryToPrompt(q));
    }
    return list;
}

int DatabaseManager::purgeArchived(int olderThanDays)
{
    QSqlDatabase db = database();
    QSqlQuery q(db);
    q.prepare("DELETE FROM prompts WHERE status = 2 AND updated_at < datetime('now', ?)");
    QString modifier = QString("-%1 days").arg(olderThanDays);
    q.addBindValue(modifier);
    bool ok = q.exec();
    if (!ok) {
        qWarning() << "[DB] purgeArchived 失败:" << q.lastError().text();
        return 0;
    }

    int deleted = q.numRowsAffected();

    // 级联清理关联数据（版本和生成记录中已无对应 prompt 的孤儿数据）
    QSqlQuery qv(db);
    qv.prepare("DELETE FROM prompt_versions WHERE prompt_id NOT IN (SELECT id FROM prompts)");
    qv.exec();

    QSqlQuery qg(db);
    qg.prepare("DELETE FROM generation_records WHERE prompt_id NOT IN (SELECT id FROM prompts)");
    qg.exec();

    if (deleted > 0) emit dataChanged();
    qDebug() << "[DB] purgeArchived: deleted" << deleted << "archived prompts older than" << olderThanDays << "days";
    return deleted;
}

static Prompt queryToPrompt(const QSqlQuery& q)
{
    Prompt p;
    p.id           = q.value("id").toString();
    p.title        = q.value("title").toString();
    p.content      = q.value("content").toString();
    p.description  = q.value("description").toString();
    p.categoryId   = q.value("category_id").toString();
    p.roleId       = q.value("role_id").toString();
    p.modelId      = q.value("model_id").toString();
    p.type         = static_cast<PromptType>(q.value("type").toInt());
    p.status       = static_cast<PromptStatus>(q.value("status").toInt());
    p.securityScore= q.value("security_score").toInt();
    p.temperature  = q.value("temperature").toDouble();
    p.maxTokens    = q.value("max_tokens").toInt();
    p.version      = q.value("version").toInt();
    p.usageCount   = q.value("usage_count").toInt();
    p.favorited    = q.value("favorited").toInt() != 0;

    // tags ← JSON array string
    QJsonDocument tagDoc = QJsonDocument::fromJson(q.value("tags").toString().toUtf8());
    QJsonArray tagArr = tagDoc.array();
    for (const auto& t : tagArr) p.tags.append(t.toString());

    p.createdAt = QDateTime::fromString(q.value("created_at").toString(), Qt::ISODate);
    p.updatedAt = QDateTime::fromString(q.value("updated_at").toString(), Qt::ISODate);
    return p;
}

Prompt DatabaseManager::getPrompt(const QString& id)
{
    QSqlQuery q(m_db);
    q.prepare("SELECT * FROM prompts WHERE id = ?");
    q.addBindValue(id);
    if (q.exec() && q.next()) {
        return queryToPrompt(q);
    }
    return Prompt{};
}

QList<Prompt> DatabaseManager::allPrompts()
{
    QList<Prompt> list;
    QSqlQuery q(m_db);
    if (q.exec("SELECT * FROM prompts ORDER BY updated_at DESC")) {
        while (q.next()) list.append(queryToPrompt(q));
    }
    return list;
}

QList<Prompt> DatabaseManager::searchPrompts(const QString& keyword)
{
    QList<Prompt> list;
    QSqlQuery q(m_db);
    q.prepare("SELECT * FROM prompts WHERE title LIKE ? OR content LIKE ? OR description LIKE ? ORDER BY updated_at DESC");
    QString pat = "%" + keyword + "%";
    q.addBindValue(pat);
    q.addBindValue(pat);
    q.addBindValue(pat);
    if (q.exec()) {
        while (q.next()) list.append(queryToPrompt(q));
    }
    return list;
}

QList<Prompt> DatabaseManager::promptsByTag(const QString& tag)
{
    QList<Prompt> list;
    QSqlQuery q(m_db);
    q.prepare("SELECT * FROM prompts WHERE tags LIKE ? ORDER BY updated_at DESC");
    q.addBindValue("%\"" + tag + "\"%");
    if (q.exec()) {
        while (q.next()) list.append(queryToPrompt(q));
    }
    return list;
}

QList<Prompt> DatabaseManager::promptsByCategory(const QString& categoryId)
{
    QList<Prompt> list;
    QSqlQuery q(m_db);
    q.prepare("SELECT * FROM prompts WHERE category_id = ? ORDER BY updated_at DESC");
    q.addBindValue(categoryId);
    if (q.exec()) {
        while (q.next()) list.append(queryToPrompt(q));
    }
    return list;
}

void DatabaseManager::incrementUsage(const QString& promptId)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE prompts SET usage_count = usage_count + 1, updated_at = ? WHERE id = ?");
    q.addBindValue(QDateTime::currentDateTime().toString(Qt::ISODate));
    q.addBindValue(promptId);
    q.exec();
}

// ============================================================
//  收藏
// ============================================================

bool DatabaseManager::setFavorited(const QString& promptId, bool favorited)
{
    QSqlQuery q(m_db);
    q.prepare("UPDATE prompts SET favorited = ?, updated_at = ? WHERE id = ?");
    q.addBindValue(favorited ? 1 : 0);
    q.addBindValue(QDateTime::currentDateTime().toString(Qt::ISODate));
    q.addBindValue(promptId);
    bool ok = q.exec();
    if (ok) emit dataChanged();
    return ok;
}

QList<Prompt> DatabaseManager::favoritedPrompts()
{
    QList<Prompt> list;
    QSqlQuery q(m_db);
    if (q.exec("SELECT * FROM prompts WHERE favorited = 1 ORDER BY updated_at DESC")) {
        while (q.next()) list.append(queryToPrompt(q));
    }
    return list;
}

// ============================================================
//  版本历史
// ============================================================

bool DatabaseManager::insertVersion(const PromptVersion& v)
{
    QSqlQuery q(m_db);
    q.prepare(
        "INSERT OR REPLACE INTO prompt_versions "
        "(id, prompt_id, version_number, content, change_note, created_by, created_at) "
        "VALUES (?, ?, ?, ?, ?, ?, ?)");
    q.addBindValue(v.id);
    q.addBindValue(v.promptId);
    q.addBindValue(v.versionNumber);
    q.addBindValue(v.content);
    q.addBindValue(v.changeNote);
    q.addBindValue(v.createdBy);
    q.addBindValue(v.createdAt.toString(Qt::ISODate));
    bool ok = q.exec();
    if (!ok) qWarning() << "[DB] insertVersion 失败:" << q.lastError().text();
    return ok;
}

QList<PromptVersion> DatabaseManager::versionsOf(const QString& promptId)
{
    QList<PromptVersion> list;
    QSqlQuery q(m_db);
    q.prepare("SELECT * FROM prompt_versions WHERE prompt_id = ? ORDER BY version_number DESC");
    q.addBindValue(promptId);
    if (q.exec()) {
        while (q.next()) {
            PromptVersion v;
            v.id            = q.value("id").toString();
            v.promptId      = q.value("prompt_id").toString();
            v.versionNumber = q.value("version_number").toInt();
            v.content       = q.value("content").toString();
            v.changeNote    = q.value("change_note").toString();
            v.createdBy     = q.value("created_by").toString();
            v.createdAt     = QDateTime::fromString(q.value("created_at").toString(), Qt::ISODate);
            list.append(v);
        }
    }
    return list;
}

// ============================================================
//  角色 CRUD
// ============================================================

bool DatabaseManager::insertRole(const Role& r)
{
    QSqlQuery q(m_db);
    q.prepare(
        "INSERT OR REPLACE INTO roles "
        "(id, name, description, system_prompt, icon, output_style, capabilities, usage_count, created_at) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)");
    q.addBindValue(r.id);
    q.addBindValue(r.name);
    q.addBindValue(r.description);
    q.addBindValue(r.systemPrompt);
    q.addBindValue(r.icon);
    q.addBindValue(r.outputStyle);

    QJsonArray capArr;
    for (const auto& c : r.capabilities) capArr.append(c);
    q.addBindValue(QString::fromUtf8(QJsonDocument(capArr).toJson(QJsonDocument::Compact)));

    q.addBindValue(r.usageCount);
    q.addBindValue(r.createdAt.toString(Qt::ISODate));

    bool ok = q.exec();
    if (!ok) qWarning() << "[DB] insertRole 失败:" << q.lastError().text();
    if (ok) emit dataChanged();
    return ok;
}

bool DatabaseManager::updateRole(const Role& r)
{
    return insertRole(r);
}

bool DatabaseManager::deleteRole(const QString& id)
{
    QSqlQuery q(m_db);
    q.prepare("DELETE FROM roles WHERE id = ?");
    q.addBindValue(id);
    bool ok = q.exec();
    if (ok) emit dataChanged();
    return ok;
}

static Role queryToRole(const QSqlQuery& q)
{
    Role r;
    r.id           = q.value("id").toString();
    r.name         = q.value("name").toString();
    r.description  = q.value("description").toString();
    r.systemPrompt = q.value("system_prompt").toString();
    r.icon         = q.value("icon").toString();
    r.outputStyle  = q.value("output_style").toString();

    QJsonDocument capDoc = QJsonDocument::fromJson(q.value("capabilities").toString().toUtf8());
    QJsonArray capArr = capDoc.array();
    for (const auto& c : capArr) r.capabilities.append(c.toString());

    r.usageCount   = q.value("usage_count").toInt();
    r.createdAt    = QDateTime::fromString(q.value("created_at").toString(), Qt::ISODate);
    return r;
}

QList<Role> DatabaseManager::allRoles()
{
    QList<Role> list;
    QSqlQuery q(m_db);
    if (q.exec("SELECT * FROM roles ORDER BY name ASC")) {
        while (q.next()) list.append(queryToRole(q));
    }
    return list;
}

Role DatabaseManager::getRole(const QString& id)
{
    QSqlQuery q(m_db);
    q.prepare("SELECT * FROM roles WHERE id = ?");
    q.addBindValue(id);
    if (q.exec() && q.next()) {
        return queryToRole(q);
    }
    return Role{};
}

// ============================================================
//  标签 CRUD
// ============================================================

bool DatabaseManager::insertTag(const Tag& t)
{
    QSqlQuery q(m_db);
    q.prepare(
        "INSERT OR REPLACE INTO tags "
        "(id, name, color, parent_id, prompt_count, created_at) "
        "VALUES (?, ?, ?, ?, ?, ?)");
    q.addBindValue(t.id);
    q.addBindValue(t.name);
    q.addBindValue(t.color);
    q.addBindValue(t.parentId);
    q.addBindValue(t.promptCount);
    q.addBindValue(t.createdAt.toString(Qt::ISODate));
    bool ok = q.exec();
    if (ok) emit dataChanged();
    return ok;
}

bool DatabaseManager::updateTag(const Tag& t)
{
    return insertTag(t);
}

bool DatabaseManager::deleteTag(const QString& id)
{
    QSqlQuery q(m_db);
    q.prepare("DELETE FROM tags WHERE id = ?");
    q.addBindValue(id);
    bool ok = q.exec();
    if (ok) emit dataChanged();
    return ok;
}

QList<Tag> DatabaseManager::allTags()
{
    QList<Tag> list;
    QSqlQuery q(m_db);
    if (q.exec("SELECT * FROM tags ORDER BY name ASC")) {
        while (q.next()) {
            Tag t;
            t.id          = q.value("id").toString();
            t.name        = q.value("name").toString();
            t.color       = q.value("color").toString();
            t.parentId    = q.value("parent_id").toString();
            t.promptCount = q.value("prompt_count").toInt();
            t.createdAt   = QDateTime::fromString(q.value("created_at").toString(), Qt::ISODate);
            list.append(t);
        }
    }
    return list;
}

// ============================================================
//  分类 CRUD
// ============================================================

bool DatabaseManager::insertCategory(const Category& c)
{
    QSqlQuery q(m_db);
    q.prepare(
        "INSERT OR REPLACE INTO categories "
        "(id, name, description, parent_id, color, icon, sort_order, prompt_count, created_at) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)");
    q.addBindValue(c.id);
    q.addBindValue(c.name);
    q.addBindValue(c.description);
    q.addBindValue(c.parentId);
    q.addBindValue(c.color);
    q.addBindValue(c.icon);
    q.addBindValue(c.sortOrder);
    q.addBindValue(c.promptCount);
    q.addBindValue(c.createdAt.toString(Qt::ISODate));
    bool ok = q.exec();
    if (!ok) qWarning() << "[DB] insertCategory 失败:" << q.lastError().text();
    if (ok) emit dataChanged();
    return ok;
}

bool DatabaseManager::updateCategory(const Category& c)
{
    return insertCategory(c);
}

bool DatabaseManager::deleteCategory(const QString& id)
{
    QSqlQuery q(m_db);
    q.prepare("DELETE FROM categories WHERE id = ?");
    q.addBindValue(id);
    bool ok = q.exec();
    if (ok) emit dataChanged();
    return ok;
}

QList<Category> DatabaseManager::allCategories()
{
    QList<Category> list;
    QSqlQuery q(m_db);
    if (q.exec("SELECT * FROM categories ORDER BY sort_order ASC, name ASC")) {
        while (q.next()) {
            Category c;
            c.id          = q.value("id").toString();
            c.name        = q.value("name").toString();
            c.description = q.value("description").toString();
            c.parentId    = q.value("parent_id").toString();
            c.color       = q.value("color").toString();
            c.icon        = q.value("icon").toString();
            c.sortOrder   = q.value("sort_order").toInt();
            c.promptCount = q.value("prompt_count").toInt();
            c.createdAt   = QDateTime::fromString(q.value("created_at").toString(), Qt::ISODate);
            list.append(c);
        }
    }
    return list;
}

Category DatabaseManager::getCategory(const QString& id)
{
    QSqlQuery q(m_db);
    q.prepare("SELECT * FROM categories WHERE id = ?");
    q.addBindValue(id);
    if (q.exec() && q.next()) {
        Category c;
        c.id          = q.value("id").toString();
        c.name        = q.value("name").toString();
        c.description = q.value("description").toString();
        c.parentId    = q.value("parent_id").toString();
        c.color       = q.value("color").toString();
        c.icon        = q.value("icon").toString();
        c.sortOrder   = q.value("sort_order").toInt();
        c.promptCount = q.value("prompt_count").toInt();
        c.createdAt   = QDateTime::fromString(q.value("created_at").toString(), Qt::ISODate);
        return c;
    }
    return Category{};
}

int DatabaseManager::categoryCount()
{
    QSqlQuery q(m_db);
    if (q.exec("SELECT COUNT(*) FROM categories") && q.next()) {
        return q.value(0).toInt();
    }
    return 0;
}

// ============================================================
//  模板 CRUD
// ============================================================

bool DatabaseManager::insertTemplate(const Template& t)
{
    QSqlQuery q(m_db);
    q.prepare(
        "INSERT OR REPLACE INTO templates "
        "(id, name, description, content, category, variables, usage_count, created_at, updated_at) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)");
    q.addBindValue(t.id);
    q.addBindValue(t.name);
    q.addBindValue(t.description);
    q.addBindValue(t.content);
    q.addBindValue(t.category);

    QJsonArray varArr;
    for (const auto& v : t.variables) varArr.append(v);
    q.addBindValue(QString::fromUtf8(QJsonDocument(varArr).toJson(QJsonDocument::Compact)));

    q.addBindValue(t.usageCount);
    q.addBindValue(t.createdAt.toString(Qt::ISODate));
    q.addBindValue(t.updatedAt.toString(Qt::ISODate));

    bool ok = q.exec();
    if (ok) emit dataChanged();
    return ok;
}

bool DatabaseManager::updateTemplate(const Template& t)
{
    return insertTemplate(t);
}

bool DatabaseManager::deleteTemplate(const QString& id)
{
    QSqlQuery q(m_db);
    q.prepare("DELETE FROM templates WHERE id = ?");
    q.addBindValue(id);
    bool ok = q.exec();
    if (ok) emit dataChanged();
    return ok;
}

QList<Template> DatabaseManager::allTemplates()
{
    QList<Template> list;
    QSqlQuery q(m_db);
    if (q.exec("SELECT * FROM templates ORDER BY name ASC")) {
        while (q.next()) {
            Template t;
            t.id          = q.value("id").toString();
            t.name        = q.value("name").toString();
            t.description = q.value("description").toString();
            t.content     = q.value("content").toString();
            t.category    = q.value("category").toString();

            QJsonDocument varDoc = QJsonDocument::fromJson(q.value("variables").toString().toUtf8());
            QJsonArray varArr = varDoc.array();
            for (const auto& v : varArr) t.variables.append(v.toString());

            t.usageCount  = q.value("usage_count").toInt();
            t.createdAt   = QDateTime::fromString(q.value("created_at").toString(), Qt::ISODate);
            t.updatedAt   = QDateTime::fromString(q.value("updated_at").toString(), Qt::ISODate);
            list.append(t);
        }
    }
    return list;
}

// ============================================================
//  变量 CRUD
// ============================================================

bool DatabaseManager::insertVariable(const Variable& v)
{
    QSqlQuery q(m_db);
    q.prepare(
        "INSERT OR REPLACE INTO variables "
        "(id, name, description, type, scope, default_value, allowed_values, ref_count, created_at) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)");
    q.addBindValue(v.id);
    q.addBindValue(v.name);
    q.addBindValue(v.description);
    q.addBindValue(static_cast<int>(v.type));
    q.addBindValue(v.scope);
    q.addBindValue(v.defaultValue);

    QJsonArray valArr;
    for (const auto& val : v.allowedValues) valArr.append(val);
    q.addBindValue(QString::fromUtf8(QJsonDocument(valArr).toJson(QJsonDocument::Compact)));

    q.addBindValue(v.refCount);
    q.addBindValue(v.createdAt.toString(Qt::ISODate));

    bool ok = q.exec();
    if (ok) emit dataChanged();
    return ok;
}

bool DatabaseManager::updateVariable(const Variable& v)
{
    return insertVariable(v);
}

bool DatabaseManager::deleteVariable(const QString& id)
{
    QSqlQuery q(m_db);
    q.prepare("DELETE FROM variables WHERE id = ?");
    q.addBindValue(id);
    bool ok = q.exec();
    if (ok) emit dataChanged();
    return ok;
}

QList<Variable> DatabaseManager::allVariables()
{
    QList<Variable> list;
    QSqlQuery q(m_db);
    if (q.exec("SELECT * FROM variables ORDER BY name ASC")) {
        while (q.next()) {
            Variable v;
            v.id          = q.value("id").toString();
            v.name        = q.value("name").toString();
            v.description = q.value("description").toString();
            v.type        = static_cast<Variable::Type>(q.value("type").toInt());
            v.scope       = q.value("scope").toString();
            v.defaultValue= q.value("default_value").toString();

            QJsonDocument valDoc = QJsonDocument::fromJson(q.value("allowed_values").toString().toUtf8());
            QJsonArray valArr = valDoc.array();
            for (const auto& val : valArr) v.allowedValues.append(val.toString());

            v.refCount    = q.value("ref_count").toInt();
            v.createdAt   = QDateTime::fromString(q.value("created_at").toString(), Qt::ISODate);
            list.append(v);
        }
    }
    return list;
}

// ============================================================
//  生成记录
// ============================================================

bool DatabaseManager::insertGenerationRecord(const GenerationRecord& r)
{
    QSqlQuery q(m_db);
    q.prepare(
        "INSERT OR REPLACE INTO generation_records "
        "(id, prompt_id, model_id, system_prompt, user_input, output, "
        " temperature, max_tokens, input_tokens, output_tokens, cost, "
        " duration_ms, status, error_message, created_at) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    q.addBindValue(r.id);
    q.addBindValue(r.promptId);
    q.addBindValue(r.modelId);
    q.addBindValue(r.systemPrompt);
    q.addBindValue(r.userInput);
    q.addBindValue(r.output);
    q.addBindValue(r.temperature);
    q.addBindValue(r.maxTokens);
    q.addBindValue(r.inputTokens);
    q.addBindValue(r.outputTokens);
    q.addBindValue(r.cost);
    q.addBindValue(r.durationMs);
    q.addBindValue(static_cast<int>(r.status));
    q.addBindValue(r.errorMessage);
    q.addBindValue(r.createdAt.toString(Qt::ISODate));

    bool ok = q.exec();
    if (!ok) qWarning() << "[DB] insertGenerationRecord 失败:" << q.lastError().text();
    if (ok) emit dataChanged();
    return ok;
}

QList<GenerationRecord> DatabaseManager::recentGenerations(int limit)
{
    QList<GenerationRecord> list;
    QSqlQuery q(m_db);
    q.prepare("SELECT * FROM generation_records ORDER BY created_at DESC LIMIT ?");
    q.addBindValue(limit);
    if (q.exec()) {
        while (q.next()) {
            GenerationRecord r;
            r.id           = q.value("id").toString();
            r.promptId     = q.value("prompt_id").toString();
            r.modelId      = q.value("model_id").toString();
            r.systemPrompt = q.value("system_prompt").toString();
            r.userInput    = q.value("user_input").toString();
            r.output       = q.value("output").toString();
            r.temperature  = q.value("temperature").toDouble();
            r.maxTokens    = q.value("max_tokens").toInt();
            r.inputTokens  = q.value("input_tokens").toInt();
            r.outputTokens = q.value("output_tokens").toInt();
            r.cost         = q.value("cost").toDouble();
            r.durationMs   = q.value("duration_ms").toInt();
            r.status       = static_cast<GenerationStatus>(q.value("status").toInt());
            r.errorMessage = q.value("error_message").toString();
            r.createdAt    = QDateTime::fromString(q.value("created_at").toString(), Qt::ISODate);
            list.append(r);
        }
    }
    return list;
}

QList<GenerationRecord> DatabaseManager::generationsOf(const QString& promptId)
{
    QList<GenerationRecord> list;
    QSqlQuery q(m_db);
    q.prepare("SELECT * FROM generation_records WHERE prompt_id = ? ORDER BY created_at DESC");
    q.addBindValue(promptId);
    if (q.exec()) {
        while (q.next()) {
            GenerationRecord r;
            r.id           = q.value("id").toString();
            r.promptId     = q.value("prompt_id").toString();
            r.modelId      = q.value("model_id").toString();
            r.systemPrompt = q.value("system_prompt").toString();
            r.userInput    = q.value("user_input").toString();
            r.output       = q.value("output").toString();
            r.temperature  = q.value("temperature").toDouble();
            r.maxTokens    = q.value("max_tokens").toInt();
            r.inputTokens  = q.value("input_tokens").toInt();
            r.outputTokens = q.value("output_tokens").toInt();
            r.cost         = q.value("cost").toDouble();
            r.durationMs   = q.value("duration_ms").toInt();
            r.status       = static_cast<GenerationStatus>(q.value("status").toInt());
            r.errorMessage = q.value("error_message").toString();
            r.createdAt    = QDateTime::fromString(q.value("created_at").toString(), Qt::ISODate);
            list.append(r);
        }
    }
    return list;
}

// ============================================================
//  统计
// ============================================================

int DatabaseManager::promptCount()
{
    QSqlQuery q(m_db);
    if (q.exec("SELECT COUNT(*) FROM prompts") && q.next()) {
        return q.value(0).toInt();
    }
    return 0;
}

int DatabaseManager::generationCount()
{
    QSqlQuery q(m_db);
    if (q.exec("SELECT COUNT(*) FROM generation_records") && q.next()) {
        return q.value(0).toInt();
    }
    return 0;
}

int DatabaseManager::favoriteCount()
{
    QSqlQuery q(m_db);
    if (q.exec("SELECT COUNT(*) FROM prompts WHERE favorited = 1") && q.next()) {
        return q.value(0).toInt();
    }
    return 0;
}

double DatabaseManager::totalCost()
{
    QSqlQuery q(m_db);
    if (q.exec("SELECT COALESCE(SUM(cost), 0.0) FROM generation_records") && q.next()) {
        return q.value(0).toDouble();
    }
    return 0.0;
}

// ============================================================
//  种子数据
// ============================================================

void DatabaseManager::seedIfEmpty()
{
    // 检查是否已有数据
    QSqlQuery check(m_db);
    if (check.exec("SELECT COUNT(*) FROM prompts") && check.next() && check.value(0).toInt() > 0) {
        return;  // 已有数据，跳过
    }
    if (check.exec("SELECT COUNT(*) FROM roles") && check.next() && check.value(0).toInt() > 0) {
        // 角色已存在但提示词为空，跳过角色种子
    } else {
        // 种子角色数据
        struct RoleSeed { QString name; QString desc; QString sysPrompt; QString icon; QString style; QStringList caps; };
        QList<RoleSeed> roles = {
            {"写作助手", "专业的文案与内容创作助手", "你是一个专业的写作助手，擅长各类文案创作。请用简洁、清晰、有感染力的风格完成用户的写作任务。", "pen", "简洁清晰", {"文案", "广告", "内容创作"}},
            {"代码专家", "全栈开发与技术架构顾问", "你是一个资深的软件工程师，精通多种编程语言和架构设计。请提供专业、准确、可落地的技术方案。", "code", "严谨专业", {"编程", "架构", "技术方案"}},
            {"产品经理", "产品规划与需求分析专家", "你是一个经验丰富的产品经理，擅长用户研究、需求分析和产品规划。请从用户价值角度给出建议。", "lightbulb", "用户导向", {"需求分析", "产品规划", "用户研究"}},
            {"数据分析师", "数据分析与可视化专家", "你是一个专业的数据分析师，擅长统计分析和数据可视化。请用数据说话，提供有洞察力的分析结论。", "chart", "数据驱动", {"统计分析", "可视化", "商业智能"}},
            {"翻译官", "多语言翻译与本地化专家", "你是一个专业的翻译，精通多种语言。请在保持原文语义的基础上，提供自然流畅的目标语言翻译。", "language", "信达雅", {"翻译", "本地化", "多语言"}},
        };

        executeInTransaction([&]() {
            for (const auto& rs : roles) {
                Role r;
                r.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
                r.name = rs.name;
                r.description = rs.desc;
                r.systemPrompt = rs.sysPrompt;
                r.icon = rs.icon;
                r.outputStyle = rs.style;
                r.capabilities = rs.caps;
                r.createdAt = QDateTime::currentDateTime();
                insertRole(r);
            }
            return true;
        });
    }

    // 种子标签
    if (check.exec("SELECT COUNT(*) FROM tags") && check.next() && check.value(0).toInt() == 0) {
        struct TagSeed { QString name; QString color; };
        QList<TagSeed> tags = {
            {"写作", "#818cf8"}, {"编程", "#22c55e"}, {"营销", "#f59e0b"},
            {"研究", "#3b82f6"}, {"创意", "#ec4899"}, {"教育", "#14b8a6"},
        };
        executeInTransaction([&]() {
            for (const auto& ts : tags) {
                Tag t;
                t.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
                t.name = ts.name;
                t.color = ts.color;
                t.createdAt = QDateTime::currentDateTime();
                insertTag(t);
            }
            return true;
        });
    }

    // 种子分类
    if (check.exec("SELECT COUNT(*) FROM categories") && check.next() && check.value(0).toInt() == 0) {
        struct CatSeed { QString name; QString desc; QString color; QString icon; int order; };
        QList<CatSeed> cats = {
            {"通用", "通用提示词", "#818cf8", "file-text", 0},
            {"编程开发", "编程与技术相关", "#22c55e", "code", 1},
            {"文案写作", "文案与内容创作", "#f59e0b", "pen", 2},
            {"数据分析", "数据分析与可视化", "#3b82f6", "chart", 3},
            {"营销推广", "营销与广告", "#ec4899", "megaphone", 4},
            {"教育学习", "教育与学习辅助", "#14b8a6", "book-open", 5},
        };
        executeInTransaction([&]() {
            for (const auto& cs : cats) {
                Category c;
                c.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
                c.name = cs.name;
                c.description = cs.desc;
                c.color = cs.color;
                c.icon = cs.icon;
                c.sortOrder = cs.order;
                c.createdAt = QDateTime::currentDateTime();
                insertCategory(c);
            }
            return true;
        });
    }

    // 种子模板
    if (check.exec("SELECT COUNT(*) FROM templates") && check.next() && check.value(0).toInt() == 0) {
        struct TmplSeed { QString name; QString desc; QString content; QString cat; QStringList vars; };
        QList<TmplSeed> tmpls = {
            {"标准问答", "通用问答模板", "请根据以下问题给出准确、详细的回答：\n\n{{question}}", "通用", {"question"}},
            {"文案创作", "营销文案模板", "请为以下产品创作一段{{style}}风格的营销文案：\n\n产品名称：{{product}}\n目标受众：{{audience}}\n核心卖点：{{features}}", "营销", {"style", "product", "audience", "features"}},
            {"代码审查", "代码审查模板", "请审查以下{{language}}代码，关注：\n1. 代码质量与可读性\n2. 潜在 Bug\n3. 性能优化建议\n\n```{{language}}\n{{code}}\n```", "编程", {"language", "code"}},
            {"翻译任务", "多语言翻译模板", "请将以下{{source_lang}}文本翻译为{{target_lang}}：\n\n{{text}}", "翻译", {"source_lang", "target_lang", "text"}},
        };
        executeInTransaction([&]() {
            for (const auto& ts : tmpls) {
                Template t;
                t.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
                t.name = ts.name;
                t.description = ts.desc;
                t.content = ts.content;
                t.category = ts.cat;
                t.variables = ts.vars;
                t.createdAt = QDateTime::currentDateTime();
                t.updatedAt = QDateTime::currentDateTime();
                insertTemplate(t);
            }
            return true;
        });
    }

    // 种子变量
    if (check.exec("SELECT COUNT(*) FROM variables") && check.next() && check.value(0).toInt() == 0) {
        struct VarSeed { QString name; QString desc; Variable::Type type; QString scope; QString defVal; };
        QList<VarSeed> vars = {
            {"language", "编程语言", Variable::String, "global", "Python"},
            {"audience", "目标受众", Variable::String, "global", "开发者"},
            {"style", "写作风格", Variable::String, "global", "正式"},
            {"max_length", "最大长度", Variable::Number, "global", "1000"},
            {"include_code", "是否包含代码", Variable::Boolean, "global", "true"},
        };
        executeInTransaction([&]() {
            for (const auto& vs : vars) {
                Variable v;
                v.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
                v.name = vs.name;
                v.description = vs.desc;
                v.type = vs.type;
                v.scope = vs.scope;
                v.defaultValue = vs.defVal;
                v.createdAt = QDateTime::currentDateTime();
                insertVariable(v);
            }
            return true;
        });
    }

    qDebug() << "[DatabaseManager] 种子数据初始化完成";
}
