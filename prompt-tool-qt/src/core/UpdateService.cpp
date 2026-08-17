// ============================================================
//  UpdateService.cpp - 全量文件 + 原地替换 自动更新服务实现
// ============================================================

#include "UpdateService.h"
#include "ConfigManager.h"
#include "Logger.h"

#include <QNetworkReply>
#include <QNetworkRequest>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QCoreApplication>
#include <QStandardPaths>
#include <QThread>
#include <QDebug>

// 24 小时（毫秒）
static constexpr qint64 kCheckIntervalMs = 24 * 60 * 60 * 1000;
// 清理 .old 的最大重试次数
static constexpr int kCleanupRetries = 5;

UpdateService* UpdateService::instance()
{
    static UpdateService s_instance;
    return &s_instance;
}

UpdateService::UpdateService(QObject* parent)
    : QObject(parent)
{
    m_nam = new QNetworkAccessManager(this);
}

UpdateService::~UpdateService() = default;

void UpdateService::initialize()
{
    // 清理上次更新遗留的 .old 备份（启动早期执行）
    cleanupOldBackup();

    // 仅清理残留的 .part 半成品文件（保留已完成的暂存 exe 供下次退出时应用）
    const QString dir = updateDir();
    QDir().mkpath(dir);
    QDir d(dir);
    const QStringList partFiles = d.entryList({QStringLiteral("*.part")}, QDir::Files);
    for (const QString& f : partFiles) {
        d.remove(f);
        qDebug() << "[Update] 已清理半成品文件:" << f;
    }
}

void UpdateService::setReleaseFeed(const QString& ownerRepo)
{
    m_ownerRepo = ownerRepo;
}

void UpdateService::setAssetName(const QString& name)
{
    m_assetName = name;
}

// ============================================================
//  版本比较
// ============================================================

QString UpdateService::localVersion() const
{
    const QString raw = QCoreApplication::applicationVersion();
    // 统一返回带 v 前缀的格式，与 GitHub Release tag 一致
    if (raw.startsWith(QLatin1Char('v')) || raw.startsWith(QLatin1Char('V')))
        return raw;
    return QStringLiteral("v%1").arg(raw);
}

bool UpdateService::isNewerVersion(const QString& remote, const QString& local)
{
    // 解析 "v1.2.3" / "1.2.3" -> [1,2,3]，仅取前导数字段（Version.TryParse 语义）
    auto parse = [](const QString& v) -> QList<int> {
        QString s = v.trimmed();
        if (s.startsWith(QLatin1Char('v')) || s.startsWith(QLatin1Char('V')))
            s.remove(0, 1);
        QList<int> parts;
        for (const QString& seg : s.split(QLatin1Char('.'))) {
            QString num;
            for (const QChar& ch : seg) {
                if (ch.isDigit()) num += ch;
                else break;
            }
            if (num.isEmpty()) break;   // 遇到非数字段（如 "-beta"）停止
            parts.append(num.toInt());
        }
        while (parts.size() < 3) parts.append(0);
        return parts;
    };

    const QList<int> a = parse(remote);
    const QList<int> b = parse(local);
    if (a.isEmpty() || b.isEmpty()) return false;

    const int n = qMax(a.size(), b.size());
    for (int i = 0; i < n; ++i) {
        const int x = i < a.size() ? a[i] : 0;
        const int y = i < b.size() ? b[i] : 0;
        if (x != y) return x > y;
    }
    return false;   // 完全相等（含后缀）不算更新
}

// ============================================================
//  检查更新
// ============================================================

QString UpdateService::apiUrl() const
{
    return QStringLiteral("https://api.github.com/repos/%1/releases/latest").arg(m_ownerRepo);
}

bool UpdateService::shouldAutoCheck() const
{
    if (!ConfigManager::instance().autoUpdateCheckEnabled())
        return false;
    const qint64 last = ConfigManager::instance().lastUpdateCheckMs();
    return (QDateTime::currentMSecsSinceEpoch() - last) >= kCheckIntervalMs;
}

void UpdateService::recordCheckTime()
{
    auto& cfg = ConfigManager::instance();
    cfg.setLastUpdateCheckMs(QDateTime::currentMSecsSinceEpoch());
    cfg.save();
}

void UpdateService::checkForUpdates(bool manual)
{
    if (m_checking) {
        qDebug() << "[Update] 检查正在进行中，忽略重复请求";
        return;
    }
    m_checking = true;
    m_manualCheck = manual;

    QNetworkRequest req{QUrl(apiUrl())};
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setRawHeader(QByteArrayLiteral("Accept"), QByteArrayLiteral("application/vnd.github+json"));
    req.setRawHeader(QByteArrayLiteral("User-Agent"), QByteArrayLiteral("PromptGenTool-Updater/1.0"));

    m_checkReply = m_nam->get(req);
    connect(m_checkReply, &QNetworkReply::finished,
            this, &UpdateService::onCheckReply);

    Logger::instance().info(QStringLiteral("Update"),
        QStringLiteral("开始检查更新 (manual=%1, feed=%2)").arg(manual).arg(m_ownerRepo));
}

void UpdateService::onCheckReply()
{
    m_checking = false;
    QNetworkReply* reply = m_checkReply;
    m_checkReply = nullptr;
    if (!reply) return;
    reply->deleteLater();

    recordCheckTime();

    if (reply->error() != QNetworkReply::NoError) {
        const QString err = QStringLiteral("网络错误: %1").arg(reply->errorString());
        Logger::instance().warning(QStringLiteral("Update"), QStringLiteral("检查更新失败: %1").arg(err));
        emit checkFinished(false, err);
        return;
    }

    const QByteArray data = reply->readAll();
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        emit checkFinished(false, QStringLiteral("响应解析失败"));
        return;
    }

    const QJsonObject obj = doc.object();
    ReleaseInfo info;
    info.tag         = obj.value(QStringLiteral("tag_name")).toString();
    info.name        = obj.value(QStringLiteral("name")).toString();
    info.notes       = obj.value(QStringLiteral("body")).toString();
    info.publishedAt = obj.value(QStringLiteral("published_at")).toString();

    // 在 assets 中查找目标文件
    const QJsonArray assets = obj.value(QStringLiteral("assets")).toArray();
    for (const auto& v : assets) {
        const QJsonObject a = v.toObject();
        const QString name = a.value(QStringLiteral("name")).toString();
        if (name.compare(m_assetName, Qt::CaseInsensitive) == 0) {
            info.assetName = name;
            info.assetUrl  = a.value(QStringLiteral("browser_download_url")).toString();
            info.assetSize = static_cast<qint64>(a.value(QStringLiteral("size")).toDouble());
            break;
        }
    }

    if (info.tag.isEmpty() || info.assetUrl.isEmpty()) {
        emit checkFinished(false, QStringLiteral("发布信息不完整（缺少版本或资产 %1）").arg(m_assetName));
        return;
    }

    const QString local = localVersion();
    if (!isNewerVersion(info.tag, local)) {
        Logger::instance().info(QStringLiteral("Update"),
            QStringLiteral("已是最新版本 (local=%1, remote=%2)").arg(local, info.tag));
        emit checkFinished(false, QStringLiteral("已是最新版本 (v%1)").arg(local));
        return;
    }

    m_pendingRelease = info;
    Logger::instance().info(QStringLiteral("Update"),
        QStringLiteral("发现新版本 %1 -> %2").arg(local, info.tag));
    emit updateAvailable(info);
    emit checkFinished(true, QStringLiteral("发现新版本 %1").arg(info.tag));
}

// ============================================================
//  下载
// ============================================================

void UpdateService::startDownload(const ReleaseInfo& info, bool silent)
{
    if (m_downloading) {
        qDebug() << "[Update] 下载正在进行中，忽略重复请求";
        return;
    }

    QDir().mkpath(updateDir());
    const QString finalPath = stagedPath();
    m_partPath = finalPath + QStringLiteral(".part");

    // 清理旧文件
    if (QFile::exists(m_partPath))  QFile::remove(m_partPath);
    if (QFile::exists(finalPath))   QFile::remove(finalPath);

    QFile* partFile = new QFile(m_partPath, this);
    if (!partFile->open(QIODevice::WriteOnly)) {
        partFile->deleteLater();
        emit downloadFinished(false, QString(), QStringLiteral("无法创建暂存文件"));
        return;
    }

    m_downloading = true;
    m_silentDownload = silent;
    m_received = 0;
    m_total = info.assetSize;

    QNetworkRequest req{QUrl(info.assetUrl)};
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setRawHeader(QByteArrayLiteral("User-Agent"), QByteArrayLiteral("PromptGenTool-Updater/1.0"));

    m_dlReply = m_nam->get(req);
    m_dlReply->setParent(this);

    connect(m_dlReply, &QNetworkReply::readyRead,
            this, &UpdateService::onDownloadReadyRead);
    connect(m_dlReply, &QNetworkReply::downloadProgress,
            this, &UpdateService::onDownloadProgress);
    connect(m_dlReply, &QNetworkReply::finished,
            this, &UpdateService::onDownloadFinished);

    // 文件句柄生命周期跟随下载
    connect(m_dlReply, &QNetworkReply::destroyed, partFile, &QFile::deleteLater);

    m_dlReply->setProperty("partFile", QVariant::fromValue(static_cast<QObject*>(partFile)));

    Logger::instance().info(QStringLiteral("Update"),
        QStringLiteral("开始下载 %1 (silent=%2)").arg(info.assetUrl).arg(silent));
}

void UpdateService::onDownloadReadyRead()
{
    if (!m_dlReply) return;
    auto* partFile = qobject_cast<QFile*>(
        m_dlReply->property("partFile").value<QObject*>());
    if (partFile && partFile->isOpen()) {
        partFile->write(m_dlReply->readAll());
    }
}

void UpdateService::onDownloadProgress(qint64 received, qint64 total)
{
    m_received = received;
    if (total > 0) m_total = total;

    if (!m_silentDownload) {
        const int percent = m_total > 0
            ? static_cast<int>(received * 100 / m_total) : 0;
        emit downloadProgress(percent, received, m_total);
    }
}

void UpdateService::onDownloadFinished()
{
    m_downloading = false;
    QNetworkReply* reply = m_dlReply;
    m_dlReply = nullptr;
    if (!reply) return;

    auto* partFile = qobject_cast<QFile*>(reply->property("partFile").value<QObject*>());
    const bool ok = reply->error() == QNetworkReply::NoError;

    if (partFile) {
        // 冲刷残余数据并关闭
        if (partFile->isOpen() && ok) {
            partFile->write(reply->readAll());
        }
        partFile->close();
    }
    reply->deleteLater();

    if (!ok) {
        QFile::remove(m_partPath);
        const QString err = reply->errorString();
        Logger::instance().warning(QStringLiteral("Update"),
            QStringLiteral("下载失败: %1").arg(err));
        emit downloadFinished(false, QString(), err);
        return;
    }

    // 下载完成：.part 重命名为最终文件名（防半成品）
    const QString finalPath = stagedPath();
    if (!QFile::rename(m_partPath, finalPath)) {
        QFile::remove(m_partPath);
        emit downloadFinished(false, QString(), QStringLiteral("暂存文件重命名失败"));
        return;
    }

    Logger::instance().info(QStringLiteral("Update"),
        QStringLiteral("下载完成: %1").arg(finalPath));
    emit downloadFinished(true, finalPath, QString());
}

void UpdateService::cancelDownload()
{
    if (m_dlReply) {
        m_dlReply->abort();   // 触发 finished -> onDownloadFinished 走错误分支清理 .part
    }
}

// ============================================================
//  暂存与应用（原地替换）
// ============================================================

QString UpdateService::updateDir() const
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                  + QStringLiteral("/update");
    return QDir::toNativeSeparators(dir);
}

QString UpdateService::stagedPath() const
{
    return updateDir() + QStringLiteral("/") + m_assetName;
}

bool UpdateService::hasStagedUpdate() const
{
    const QString p = stagedPath();
    return QFile::exists(p) && QFileInfo(p).size() > 0;
}

bool UpdateService::applyUpdateInPlace(QString* error)
{
    const QString staged = stagedPath();
    const QString exe    = QCoreApplication::applicationFilePath();
    const QString backup = exe + QStringLiteral(".old");

    if (!QFile::exists(staged)) {
        if (error) *error = QStringLiteral("暂存更新文件不存在: %1").arg(staged);
        return false;
    }

    // 1. 清理遗留备份（重试，应对杀毒软件占用）
    for (int i = 0; i < kCleanupRetries && QFile::exists(backup); ++i) {
        if (QFile::remove(backup)) break;
        QThread::msleep(50);
    }

    // 2. 重命名当前 exe -> exe.old（Windows 允许重命名运行中的 exe）
    if (!QFile::rename(exe, backup)) {
        if (error) *error = QStringLiteral("重命名当前程序失败（文件可能被占用）");
        Logger::instance().error(QStringLiteral("Update"),
            QStringLiteral("原地替换失败：重命名失败 %1").arg(exe));
        return false;
    }

    // 3. 复制暂存 exe -> 原始路径
    if (!QFile::copy(staged, exe)) {
        // 复制失败则回滚：恢复 .old 为原 exe
        QFile::remove(exe);
        QFile::rename(backup, exe);
        if (error) *error = QStringLiteral("复制新版本失败，已回滚");
        Logger::instance().error(QStringLiteral("Update"),
            QStringLiteral("原地替换失败：复制失败，已回滚"));
        return false;
    }

    // 4. 确保新文件可执行（Windows 无需 +x，但显式设置以防万一）
    QFile::setPermissions(exe, QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                 | QFileDevice::ReadUser | QFileDevice::WriteUser
                                 | QFileDevice::ReadGroup | QFileDevice::ReadOther);

    // 5. 删除暂存文件
    QFile::remove(staged);

    Logger::instance().info(QStringLiteral("Update"),
        QStringLiteral("原地替换完成: %1 (备份: %2)").arg(exe, backup));
    return true;
}

bool UpdateService::cleanupOldBackup()
{
    const QString backup = QCoreApplication::applicationFilePath()
                           + QStringLiteral(".old");
    if (!QFile::exists(backup))
        return true;

    for (int i = 0; i < kCleanupRetries; ++i) {
        if (QFile::remove(backup)) {
            qDebug() << "[Update] 已清理更新备份:" << backup;
            return true;
        }
        QThread::msleep(50);   // 杀毒软件可能短暂占用
    }
    qWarning() << "[Update] 清理备份失败（重试" << kCleanupRetries << "次）:" << backup;
    return false;
}
