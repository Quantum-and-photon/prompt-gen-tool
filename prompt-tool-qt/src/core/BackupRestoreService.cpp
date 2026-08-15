#include "BackupRestoreService.h"
#include "DatabaseManager.h"
#include "DataModels.h"

#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QDateTime>
#include <QDebug>

// ============================================================
//  BackupRestoreService.cpp — 数据库备份/恢复实现
// ============================================================

namespace {
    constexpr int kBackupVersion = 1;
}

BackupRestoreService& BackupRestoreService::instance()
{
    static BackupRestoreService s_instance;
    return s_instance;
}

BackupRestoreService::BackupRestoreService()
    : QObject()
{
}

bool BackupRestoreService::backup(const QString& filePath)
{
    emit backupProgress(0);

    if (filePath.isEmpty()) {
        setError(QStringLiteral("备份文件路径不能为空"));
        emit backupCompleted(false);
        return false;
    }

    QFileInfo fi(filePath);
    QDir().mkpath(fi.absolutePath());

    // 阶段一：复制 SQLite 数据库文件（与 JSON 同目录，.db 后缀）
    emit backupProgress(20);
    const QString dbCopyPath = fi.absolutePath() + QDir::separator()
                             + fi.completeBaseName() + QStringLiteral(".db");
    if (!copyDatabaseFile(dbCopyPath)) {
        emit backupCompleted(false);
        return false;
    }

    // 阶段二：导出全量 JSON 数据
    emit backupProgress(50);
    int totalItems = 0;
    QJsonObject root;
    root["version"] = kBackupVersion;
    root["timestamp"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    root["databaseFile"] = QFileInfo(dbCopyPath).fileName();
    root["data"] = buildDataObject(&totalItems);

    emit backupProgress(80);
    if (!writeJsonFile(filePath, root)) {
        emit backupCompleted(false);
        return false;
    }

    emit backupProgress(100);
    qDebug() << "[Backup] 备份完成，共" << totalItems << "条数据 ->" << filePath;
    emit backupCompleted(true);
    return true;
}

bool BackupRestoreService::restore(const QString& filePath)
{
    emit restoreProgress(0);

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(QStringLiteral("无法读取备份文件: ") + file.errorString());
        emit restoreCompleted(false);
        return false;
    }

    emit restoreProgress(20);
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    if (!doc.isObject()) {
        setError(QStringLiteral("备份文件格式无效"));
        emit restoreCompleted(false);
        return false;
    }

    const QJsonObject root = doc.object();
    const QJsonObject data = root.value("data").toObject();

    emit restoreProgress(50);
    if (!applyDataObject(data)) {
        emit restoreCompleted(false);
        return false;
    }

    emit restoreProgress(100);
    qDebug() << "[Backup] 恢复完成 <-" << filePath;
    emit restoreCompleted(true);
    return true;
}

bool BackupRestoreService::exportAllData(const QString& filePath)
{
    if (filePath.isEmpty()) {
        setError(QStringLiteral("导出路径不能为空"));
        return false;
    }

    QFileInfo fi(filePath);
    QDir().mkpath(fi.absolutePath());

    int totalItems = 0;
    QJsonObject root;
    root["version"] = kBackupVersion;
    root["timestamp"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    root["data"] = buildDataObject(&totalItems);

    if (!writeJsonFile(filePath, root)) {
        return false;
    }

    qDebug() << "[Backup] 导出完成，共" << totalItems << "条数据 ->" << filePath;
    return true;
}

bool BackupRestoreService::importAllData(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        setError(QStringLiteral("无法读取导入文件: ") + file.errorString());
        return false;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    if (!doc.isObject()) {
        setError(QStringLiteral("导入文件格式无效"));
        return false;
    }

    const QJsonObject root = doc.object();
    const QJsonObject data = root.value("data").toObject();

    return applyDataObject(data);
}

QString BackupRestoreService::lastError() const
{
    return m_lastError;
}

// ---- 私有方法 ----

void BackupRestoreService::setError(const QString& msg)
{
    m_lastError = msg;
    qWarning() << "[Backup]" << msg;
}

bool BackupRestoreService::copyDatabaseFile(const QString& destPath)
{
    auto& db = DatabaseManager::instance();
    const QString srcPath = db.databasePath();

    if (srcPath.isEmpty()) {
        setError(QStringLiteral("数据库路径为空，无法复制"));
        return false;
    }

    if (QFile::exists(destPath)) {
        QFile::remove(destPath);
    }

    if (!QFile::copy(srcPath, destPath)) {
        setError(QStringLiteral("复制数据库文件失败"));
        return false;
    }

    qDebug() << "[Backup] 数据库文件已复制到:" << destPath;
    return true;
}

bool BackupRestoreService::writeJsonFile(const QString& filePath, const QJsonObject& root)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setError(QStringLiteral("无法写入文件: ") + file.errorString());
        return false;
    }

    const QJsonDocument doc(root);
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();
    return true;
}

QJsonObject BackupRestoreService::buildDataObject(int* totalItems)
{
    auto& db = DatabaseManager::instance();
    if (totalItems) *totalItems = 0;

    QJsonObject data;

    // 提示词
    QJsonArray promptsArr;
    const QList<Prompt> prompts = db.allPrompts();
    for (const auto& p : prompts) {
        promptsArr.append(p.toJson());
    }
    data["prompts"] = promptsArr;

    // 角色
    QJsonArray rolesArr;
    const QList<Role> roles = db.allRoles();
    for (const auto& r : roles) {
        rolesArr.append(r.toJson());
    }
    data["roles"] = rolesArr;

    // 标签
    QJsonArray tagsArr;
    const QList<Tag> tags = db.allTags();
    for (const auto& t : tags) {
        tagsArr.append(t.toJson());
    }
    data["tags"] = tagsArr;

    // 模板
    QJsonArray templatesArr;
    const QList<Template> templates = db.allTemplates();
    for (const auto& t : templates) {
        templatesArr.append(t.toJson());
    }
    data["templates"] = templatesArr;

    // 变量
    QJsonArray variablesArr;
    const QList<Variable> variables = db.allVariables();
    for (const auto& v : variables) {
        variablesArr.append(v.toJson());
    }
    data["variables"] = variablesArr;

    // 生成记录（recentGenerations 传入大 limit 以获取全部）
    QJsonArray recordsArr;
    const QList<GenerationRecord> records = db.recentGenerations(100000);
    for (const auto& r : records) {
        recordsArr.append(r.toJson());
    }
    data["records"] = recordsArr;

    if (totalItems) {
        *totalItems = prompts.size() + roles.size() + tags.size()
                    + templates.size() + variables.size() + records.size();
    }

    return data;
}

bool BackupRestoreService::applyDataObject(const QJsonObject& data)
{
    auto& db = DatabaseManager::instance();

    // 在事务中执行导入，任一阶段失败则整体回滚
    const bool ok = db.executeInTransaction([&]() {
        // 提示词
        const QJsonArray promptsArr = data.value("prompts").toArray();
        for (const auto& v : promptsArr) {
            db.insertPrompt(Prompt::fromJson(v.toObject()));
        }

        // 角色
        const QJsonArray rolesArr = data.value("roles").toArray();
        for (const auto& v : rolesArr) {
            db.insertRole(Role::fromJson(v.toObject()));
        }

        // 标签
        const QJsonArray tagsArr = data.value("tags").toArray();
        for (const auto& v : tagsArr) {
            db.insertTag(Tag::fromJson(v.toObject()));
        }

        // 模板
        const QJsonArray templatesArr = data.value("templates").toArray();
        for (const auto& v : templatesArr) {
            db.insertTemplate(Template::fromJson(v.toObject()));
        }

        // 变量
        const QJsonArray variablesArr = data.value("variables").toArray();
        for (const auto& v : variablesArr) {
            db.insertVariable(Variable::fromJson(v.toObject()));
        }

        // 生成记录
        const QJsonArray recordsArr = data.value("records").toArray();
        for (const auto& v : recordsArr) {
            db.insertGenerationRecord(GenerationRecord::fromJson(v.toObject()));
        }

        return true;
    });

    if (!ok) {
        setError(QStringLiteral("导入数据时事务提交失败"));
        return false;
    }

    qDebug() << "[Backup] 数据导入完成";
    return true;
}