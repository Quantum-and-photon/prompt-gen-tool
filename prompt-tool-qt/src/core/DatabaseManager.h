#pragma once

// ============================================================
//  DatabaseManager.h — SQLite 本地存储
//  表: prompts / prompt_versions / roles / tags / templates
//       / variables / generation_records / favorites
//
//  F-03 修复：
//    - 添加事务管理 (beginTransaction / commitTransaction / rollbackTransaction)
//    - 添加 executeInTransaction 便捷方法
//    - 添加软删除 / 归档 / 恢复 / 清理功能
//    - deletePrompt 级联删除版本和生成记录
// ============================================================

#include <QObject>
#include <QString>
#include <QStringList>
#include <QList>
#include <QSqlDatabase>
#include <functional>

#include "DataModels.h"

class DatabaseManager : public QObject
{
    Q_OBJECT
public:
    static DatabaseManager& instance();

    bool initialize();
    QString databasePath() const { return m_dbPath; }
    bool isReady() const { return m_db.isOpen(); }

    // ---- 事务管理 ----
    bool beginTransaction();
    bool commitTransaction();
    bool rollbackTransaction();

    // 便捷方法：在事务中执行 lambda 操作
    // operation 返回 true 则提交，返回 false 则回滚
    bool executeInTransaction(const std::function<bool()>& operation);

    // ---- 提示词 CRUD ----
    // L-11: 去重检查
    bool promptExists(const QString& title, const QString& content);
    bool insertPrompt(const Prompt& p);
    bool updatePrompt(const Prompt& p);
    bool deletePrompt(const QString& id);  // 物理删除，级联删除版本和生成记录
    Prompt getPrompt(const QString& id);
    QList<Prompt> allPrompts();
    QList<Prompt> searchPrompts(const QString& keyword);
    QList<Prompt> promptsByTag(const QString& tag);
    QList<Prompt> promptsByCategory(const QString& categoryId);
    void incrementUsage(const QString& promptId);

    // ---- 软删除 / 归档 ----
    bool softDeletePrompt(const QString& id);    // 归档（status = Archived）
    bool restorePrompt(const QString& id);       // 从归档恢复（status = Active）
    QList<Prompt> archivedPrompts();             // 获取已归档的提示词
    int purgeArchived(int olderThanDays = 30);   // 永久删除超过指定天数的归档提示词

    // ---- 收藏 ----
    bool setFavorited(const QString& promptId, bool favorited);
    QList<Prompt> favoritedPrompts();

    // ---- 版本历史 ----
    bool insertVersion(const PromptVersion& v);
    QList<PromptVersion> versionsOf(const QString& promptId);

    // ---- 角色 ----
    bool insertRole(const Role& r);
    bool updateRole(const Role& r);
    bool deleteRole(const QString& id);
    QList<Role> allRoles();
    Role getRole(const QString& id);

    // ---- 标签 ----
    bool insertTag(const Tag& t);
    bool updateTag(const Tag& t);
    bool deleteTag(const QString& id);
    QList<Tag> allTags();

    // ---- 分类 ----
    bool insertCategory(const Category& c);
    bool updateCategory(const Category& c);
    bool deleteCategory(const QString& id);
    QList<Category> allCategories();
    Category getCategory(const QString& id);
    int categoryCount();

    // ---- 模板 ----
    bool insertTemplate(const Template& t);
    bool updateTemplate(const Template& t);
    bool deleteTemplate(const QString& id);
    QList<Template> allTemplates();

    // ---- 变量 ----
    bool insertVariable(const Variable& v);
    bool updateVariable(const Variable& v);
    bool deleteVariable(const QString& id);
    QList<Variable> allVariables();

    // ---- 生成记录 ----
    bool insertGenerationRecord(const GenerationRecord& r);
    QList<GenerationRecord> recentGenerations(int limit = 50);
    QList<GenerationRecord> generationsOf(const QString& promptId);

    // ---- 统计 ----
    int promptCount();
    int generationCount();
    int favoriteCount();
    double totalCost();

    // ---- 种子数据 ----
    void seedIfEmpty();

signals:
    void dataChanged();

private:
    DatabaseManager();
    DatabaseManager(const DatabaseManager&) = delete;
    DatabaseManager& operator=(const DatabaseManager&) = delete;

    bool createTables();
    QString m_dbPath;
    QSqlDatabase m_db;

    // 线程安全的连接获取：始终通过命名连接获取 QSqlDatabase
    // 而非依赖缓存的 m_db 成员，确保连接状态一致
    QSqlDatabase database() const;
};
