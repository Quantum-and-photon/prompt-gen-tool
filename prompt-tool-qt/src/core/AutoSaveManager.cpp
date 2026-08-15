#include "AutoSaveManager.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QJsonDocument>
#include <QDateTime>
#include <QDebug>

// ============================================================
//  AutoSaveManager.cpp — 提示词草稿自动保存实现
// ============================================================

AutoSaveManager& AutoSaveManager::instance()
{
    static AutoSaveManager s_instance;
    return s_instance;
}

AutoSaveManager::AutoSaveManager()
    : QObject()
{
    // 自动保存目录位于应用数据目录下的 autosave 子目录
    const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    m_autosaveDir = appData + QStringLiteral("/autosave");
    ensureDir();
}

void AutoSaveManager::start(int intervalSec)
{
    if (intervalSec <= 0) {
        intervalSec = 30;
    }
    m_timer.setInterval(intervalSec * 1000);
    if (!m_timer.isActive()) {
        m_timer.start();
    }
    qDebug() << "[AutoSave] 定时器已启动，间隔:" << intervalSec << "秒";
}

void AutoSaveManager::stop()
{
    if (m_timer.isActive()) {
        m_timer.stop();
    }
    qDebug() << "[AutoSave] 定时器已停止";
}

void AutoSaveManager::saveDraft(const QString& promptId, const QString& title, const QString& content)
{
    if (promptId.isEmpty()) {
        return;
    }

    ensureDir();

    QJsonObject draft;
    draft["promptId"] = promptId;
    draft["title"] = title;
    draft["content"] = content;
    draft["timestamp"] = QDateTime::currentDateTime().toMSecsSinceEpoch();
    draft["savedAt"] = QDateTime::currentDateTime().toString(Qt::ISODate);

    const QString filePath = draftFilePath(promptId);
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        qWarning() << "[AutoSave] 无法写入草稿文件:" << filePath << file.errorString();
        return;
    }

    const QJsonDocument doc(draft);
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();

    qDebug() << "[AutoSave] 草稿已保存:" << promptId << "->" << filePath;
    emit draftSaved(promptId);
}

QJsonObject AutoSaveManager::loadDraft(const QString& promptId)
{
    const QString filePath = draftFilePath(promptId);
    QFile file(filePath);
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        return QJsonObject();
    }

    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();

    QJsonObject draft = doc.object();
    if (!draft.isEmpty()) {
        emit draftRecovered(promptId, draft);
    }
    return draft;
}

QStringList AutoSaveManager::allDraftIds()
{
    ensureDir();

    QStringList ids;
    QDir dir(m_autosaveDir);
    QStringList filters;
    filters << QStringLiteral("*.json");
    const QFileInfoList files = dir.entryInfoList(filters, QDir::Files);

    for (const QFileInfo& fi : files) {
        ids.append(fi.completeBaseName());
    }
    return ids;
}

void AutoSaveManager::clearDraft(const QString& promptId)
{
    const QString filePath = draftFilePath(promptId);
    QFile::remove(filePath);
    qDebug() << "[AutoSave] 草稿已清除:" << promptId;
}

void AutoSaveManager::clearAllDrafts()
{
    QDir dir(m_autosaveDir);
    QStringList filters;
    filters << QStringLiteral("*.json");
    const QFileInfoList files = dir.entryInfoList(filters, QDir::Files);

    for (const QFileInfo& fi : files) {
        QFile::remove(fi.absoluteFilePath());
    }
    qDebug() << "[AutoSave] 已清除全部草稿，共" << files.size() << "条";
}

QString AutoSaveManager::autosaveDir() const
{
    return m_autosaveDir;
}

void AutoSaveManager::ensureDir()
{
    QDir dir(m_autosaveDir);
    if (!dir.exists()) {
        dir.mkpath(m_autosaveDir);
    }
}

QString AutoSaveManager::draftFilePath(const QString& promptId) const
{
    // 清理非法文件名字符，保证跨平台安全
    QString safeId = promptId;
    safeId.replace(QStringLiteral("/"), QStringLiteral("_"));
    safeId.replace(QStringLiteral("\\"), QStringLiteral("_"));
    safeId.replace(QStringLiteral(":"), QStringLiteral("_"));
    safeId.replace(QStringLiteral("*"), QStringLiteral("_"));
    safeId.replace(QStringLiteral("?"), QStringLiteral("_"));
    safeId.replace(QStringLiteral("\""), QStringLiteral("_"));
    safeId.replace(QStringLiteral("<"), QStringLiteral("_"));
    safeId.replace(QStringLiteral(">"), QStringLiteral("_"));
    safeId.replace(QStringLiteral("|"), QStringLiteral("_"));
    return m_autosaveDir + QStringLiteral("/") + safeId + QStringLiteral(".json");
}