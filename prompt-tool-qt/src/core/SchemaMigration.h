#pragma once

// ============================================================
//  SchemaMigration.h — 数据库 Schema 版本管理 (F-05)
//  管理 SQLite 数据库结构迁移，支持版本化升级
// ============================================================

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QString>
#include <QList>
#include <QPair>
#include <functional>

class SchemaMigration
{
public:
    static SchemaMigration& instance();

    // 执行所有待迁移步骤，返回是否全部成功
    bool migrate(QSqlDatabase& db);

    // 获取当前数据库的 schema 版本（PRAGMA user_version）
    int currentVersion(const QSqlDatabase& db);

    // 获取最新版本号
    int latestVersion() const { return m_latestVersion; }

private:
    SchemaMigration();
    SchemaMigration(const SchemaMigration&) = delete;
    SchemaMigration& operator=(const SchemaMigration&) = delete;

    // 设置数据库的 user_version
    bool setUserVersion(QSqlDatabase& db, int version);

    // 检查表中是否存在指定列
    bool columnExists(QSqlDatabase& db, const QString& table, const QString& column);

    // 迁移步骤类型：接收 db 引用，返回是否成功
    using MigrationStep = std::function<bool(QSqlDatabase&)>;

    // 注册所有迁移步骤
    void registerMigrations();

    int m_latestVersion;
    QList<QPair<int, MigrationStep>> m_steps;
};