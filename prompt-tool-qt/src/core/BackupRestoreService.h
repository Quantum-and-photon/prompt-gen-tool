#pragma once

// ============================================================
//  BackupRestoreService.h — 数据库备份/恢复服务
//  单例：支持 SQLite 文件复制与全量 JSON 数据导入导出。
//  备份格式：JSON，含 version / timestamp / data{...}
// ============================================================

#include <QObject>
#include <QString>
#include <QJsonObject>

class BackupRestoreService : public QObject
{
    Q_OBJECT
public:
    static BackupRestoreService& instance();

    // 备份数据库到指定路径（复制 SQLite + 导出 JSON）
    bool backup(const QString& filePath);

    // 从备份恢复
    bool restore(const QString& filePath);

    // 导出所有数据为 JSON 文件
    bool exportAllData(const QString& filePath);

    // 从 JSON 文件导入数据
    bool importAllData(const QString& filePath);

    // 最近一次错误信息
    QString lastError() const;

signals:
    void backupProgress(int percent);
    void restoreProgress(int percent);
    void backupCompleted(bool success);
    void restoreCompleted(bool success);

private:
    BackupRestoreService();
    BackupRestoreService(const BackupRestoreService&) = delete;
    BackupRestoreService& operator=(const BackupRestoreService&) = delete;

    QString m_lastError;

    void setError(const QString& msg);
    bool copyDatabaseFile(const QString& destPath);
    bool writeJsonFile(const QString& filePath, const QJsonObject& root);
    QJsonObject buildDataObject(int* totalItems);
    bool applyDataObject(const QJsonObject& data);
};