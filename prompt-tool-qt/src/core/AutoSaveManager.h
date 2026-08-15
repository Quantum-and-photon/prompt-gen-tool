#pragma once

// ============================================================
//  AutoSaveManager.h — 提示词草稿定时自动保存服务
//  单例：将编辑中的提示词草稿以 JSON 形式定时写入磁盘，
//  支持崩溃恢复与多草稿管理。
// ============================================================

#include <QObject>
#include <QString>
#include <QStringList>
#include <QJsonObject>
#include <QTimer>

class AutoSaveManager : public QObject
{
    Q_OBJECT
public:
    static AutoSaveManager& instance();

    // 启动定时自动保存（默认 30 秒）
    void start(int intervalSec = 30);
    // 停止定时自动保存
    void stop();

    // 保存单条草稿到磁盘
    void saveDraft(const QString& promptId, const QString& title, const QString& content);
    // 加载指定草稿
    QJsonObject loadDraft(const QString& promptId);
    // 获取所有未保存草稿 ID
    QStringList allDraftIds();
    // 清除指定草稿
    void clearDraft(const QString& promptId);
    // 清除全部草稿
    void clearAllDrafts();

    // 获取自动保存目录路径
    QString autosaveDir() const;

signals:
    void draftSaved(const QString& promptId);
    void draftRecovered(const QString& promptId, const QJsonObject& draft);

private:
    AutoSaveManager();
    AutoSaveManager(const AutoSaveManager&) = delete;
    AutoSaveManager& operator=(const AutoSaveManager&) = delete;

    QTimer m_timer;
    QString m_autosaveDir;

    void ensureDir();
    QString draftFilePath(const QString& promptId) const;
};