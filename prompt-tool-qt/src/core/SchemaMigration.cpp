#include "SchemaMigration.h"
#include <QDebug>
#include <QSqlError>
#include <QDateTime>

// ============================================================
//  SchemaMigration 实现
// ============================================================

SchemaMigration& SchemaMigration::instance()
{
    static SchemaMigration s;
    return s;
}

SchemaMigration::SchemaMigration()
    : m_latestVersion(2)
{
    registerMigrations();
}

void SchemaMigration::registerMigrations()
{
    // ----------------------------------------------------------
    // 版本 1 -> 2: 添加 is_deleted 列到 prompts 表 + 创建 schema_meta 表
    // ----------------------------------------------------------
    m_steps.append({ 2, [this](QSqlDatabase& db) -> bool {
        // 检查并添加 is_deleted 列到 prompts 表
        if (!columnExists(db, "prompts", "is_deleted")) {
            QSqlQuery q(db);
            if (!q.exec("ALTER TABLE prompts ADD COLUMN is_deleted INTEGER DEFAULT 0")) {
                qWarning() << "迁移失败: 无法添加 prompts.is_deleted 列:" << q.lastError().text();
                return false;
            }
            qDebug() << "迁移: 已添加 prompts.is_deleted 列";
        }

        // 创建 schema_meta 元信息表（记录迁移历史）
        QSqlQuery q(db);
        if (!q.exec(
            "CREATE TABLE IF NOT EXISTS schema_meta ("
            "  key TEXT PRIMARY KEY,"
            "  value TEXT NOT NULL DEFAULT '',"
            "  updated_at TEXT NOT NULL DEFAULT ''"
            ")")) {
            qWarning() << "迁移失败: 无法创建 schema_meta 表:" << q.lastError().text();
            return false;
        }

        // 写入迁移记录
        q.prepare("INSERT OR REPLACE INTO schema_meta (key, value, updated_at) VALUES (?, ?, ?)");
        q.addBindValue("migrated_to_v2");
        q.addBindValue("1");
        q.addBindValue(QDateTime::currentDateTime().toString(Qt::ISODate));
        if (!q.exec()) {
            qWarning() << "迁移失败: 无法写入 schema_meta 记录:" << q.lastError().text();
            return false;
        }

        qDebug() << "迁移: schema_meta 表已创建";
        return true;
    }});

    // ----------------------------------------------------------
    // 未来版本迁移在此追加:
    // m_steps.append({ 3, [](QSqlDatabase& db) -> bool { ... } });
    // ----------------------------------------------------------
}

int SchemaMigration::currentVersion(const QSqlDatabase& db)
{
    QSqlQuery q(db);
    if (!q.exec("PRAGMA user_version")) {
        qWarning() << "无法读取 user_version:" << q.lastError().text();
        return 0;
    }
    if (q.next()) {
        return q.value(0).toInt();
    }
    return 0;
}

bool SchemaMigration::setUserVersion(QSqlDatabase& db, int version)
{
    QSqlQuery q(db);
    QString sql = QString("PRAGMA user_version = %1").arg(version);
    if (!q.exec(sql)) {
        qWarning() << "无法设置 user_version:" << q.lastError().text();
        return false;
    }
    return true;
}

bool SchemaMigration::columnExists(QSqlDatabase& db, const QString& table, const QString& column)
{
    QSqlQuery q(db);
    QString sql = "PRAGMA table_info(" + table + ")";
    if (!q.exec(sql)) {
        return false;
    }
    while (q.next()) {
        // PRAGMA table_info 返回: cid, name, type, notnull, dflt_value, pk
        if (q.value(1).toString().compare(column, Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

bool SchemaMigration::migrate(QSqlDatabase& db)
{
    if (!db.isOpen()) {
        qWarning() << "数据库未打开，无法执行迁移";
        return false;
    }

    int current = currentVersion(db);

    // 全新数据库（version = 0）：建表由 DatabaseManager 负责，直接设置最新版本
    if (current == 0) {
        qDebug() << "全新数据库，设置 schema 版本为" << m_latestVersion;
        return setUserVersion(db, m_latestVersion);
    }

    // 已是最新版本，无需迁移
    if (current >= m_latestVersion) {
        qDebug() << "Schema 已是最新版本" << current << "无需迁移";
        return true;
    }

    qDebug() << "开始迁移: 当前版本" << current << "目标版本" << m_latestVersion;

    // 逐个执行迁移步骤
    for (const auto& step : m_steps) {
        int targetVersion = step.first;

        // 跳过已完成的迁移（当前版本已 >= 目标版本）
        if (current >= targetVersion) {
            continue;
        }

        // 开启事务
        if (!db.transaction()) {
            qWarning() << "迁移失败: 无法开启事务";
            return false;
        }

        bool ok = step.second(db);

        if (ok) {
            // 更新 user_version
            if (!setUserVersion(db, targetVersion)) {
                db.rollback();
                qWarning() << "迁移失败: 无法更新 user_version 到" << targetVersion;
                return false;
            }
            if (!db.commit()) {
                qWarning() << "迁移失败: 无法提交事务";
                db.rollback();
                return false;
            }
            qDebug() << "迁移成功: 已升级到版本" << targetVersion;
        } else {
            db.rollback();
            qWarning() << "迁移失败: 步骤失败，已回滚 (目标版本" << targetVersion << ")";
            return false;
        }
    }

    qDebug() << "所有迁移步骤已完成";
    return true;
}