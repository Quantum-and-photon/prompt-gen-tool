#pragma once

// ============================================================
//  UpdateService.h - 全量文件 + 原地替换 自动更新服务
//
//  更新模型（与 DeskOrganizer v2.7+ 一致）：
//    1. 检查更新：GitHub Releases latest API + 语义化版本比较
//       - 启动 5 秒后自动检查（24 小时内只查一次）
//       - 托盘菜单「检查更新」手动触发
//    2. 下载：整个 exe 下载到暂存目录 update\
//       - 先写 .part，完成后重命名（防半成品）
//       - 静默下载 / 带进度回调两种路径
//    3. 应用：原地替换，无子进程、无差分补丁
//       - 重命名当前 exe -> exe.old（Windows 允许重命名运行中的 exe）
//       - 复制暂存 exe -> 原始路径，删除暂存文件
//       - 退出时应用（重启即更新）或立即应用
//    4. 清理：启动时删除遗留 .old（重试 5 次，应对杀毒占用）
// ============================================================

#include <QObject>
#include <QString>
#include <QDateTime>
#include <QNetworkAccessManager>

class QNetworkReply;

// 发布信息（GitHub Release）
struct ReleaseInfo
{
    QString tag;            // 版本标签，如 "v1.2.0"
    QString name;           // 发布标题
    QString notes;          // 发布说明（body）
    QString publishedAt;    // 发布时间
    QString assetName;      // 资产文件名
    QString assetUrl;       // 下载地址 (browser_download_url)
    qint64  assetSize = 0;  // 资产大小（字节）

    bool isValid() const { return !tag.isEmpty() && !assetUrl.isEmpty(); }
};

class UpdateService : public QObject
{
    Q_OBJECT
public:
    static UpdateService* instance();

    // 启动时调用：清理上次更新遗留的 .old 备份
    void initialize();

    // 配置发布源（owner/repo）与资产文件名
    void setReleaseFeed(const QString& ownerRepo);
    void setAssetName(const QString& name);
    QString releaseFeed() const { return m_ownerRepo; }

    // ---- 版本 ----
    QString localVersion() const;
    // 语义化版本比较：remote 是否比 local 更新（Version.TryParse 语义）
    static bool isNewerVersion(const QString& remote, const QString& local);

    // ---- 检查更新 ----
    // manual=true 表示用户手动触发（不受 24 小时节流，且失败时提示）
    void checkForUpdates(bool manual);
    // 自动检查是否应执行（开关开启 && 距上次检查超过 24 小时）
    bool shouldAutoCheck() const;
    bool isChecking() const { return m_checking; }

    // ---- 下载 ----
    // silent=true：静默下载（自动检查路径，无进度 UI）
    // silent=false：带进度回调（手动更新，UpdateDialog 显示进度条）
    void startDownload(const ReleaseInfo& info, bool silent);
    void cancelDownload();
    bool isDownloading() const { return m_downloading; }

    // ---- 暂存与应用 ----
    QString updateDir() const;          // 暂存目录
    QString stagedPath() const;         // 暂存的完整 exe 路径
    bool hasStagedUpdate() const;       // 是否存在已下载待应用的更新

    // 原地替换：重命名当前 exe -> .old，复制暂存 -> 原路径，删除暂存
    // 调用时机：应用退出后（main 中 app.exec() 返回之后）
    bool applyUpdateInPlace(QString* error = nullptr);

    // 请求应用更新后重启新版本
    void requestRestart() { m_restartRequested = true; }
    bool restartRequested() const { return m_restartRequested; }

    // 清理遗留备份 exe.old（重试 5 次，应对杀毒软件占用）
    static bool cleanupOldBackup();

signals:
    // 检查完成（hasUpdate=false 时 message 为"已是最新版本"或错误信息）
    void checkFinished(bool hasUpdate, const QString& message);
    // 发现新版本
    void updateAvailable(const ReleaseInfo& info);
    // 下载进度（percent 0-100）
    void downloadProgress(int percent, qint64 received, qint64 total);
    // 下载完成/失败
    void downloadFinished(bool success, const QString& filePath, const QString& error);
    // 下载被取消
    void downloadCancelled();

private slots:
    void onCheckReply();
    void onDownloadReadyRead();
    void onDownloadProgress(qint64 received, qint64 total);
    void onDownloadFinished();

private:
    explicit UpdateService(QObject* parent = nullptr);
    ~UpdateService() override;
    UpdateService(const UpdateService&) = delete;
    UpdateService& operator=(const UpdateService&) = delete;

    QString apiUrl() const;
    void recordCheckTime();

    QNetworkAccessManager* m_nam = nullptr;
    QNetworkReply* m_checkReply = nullptr;
    QNetworkReply* m_dlReply = nullptr;

    QString m_ownerRepo = QStringLiteral("Quantum-and-photon/PromptGenTool");
    QString m_assetName = QStringLiteral("PromptGenTool.exe");

    ReleaseInfo m_pendingRelease;   // 检查到的新版本
    QString m_partPath;             // 下载中的 .part 文件路径
    qint64  m_received = 0;
    qint64  m_total = 0;

    bool m_checking = false;
    bool m_manualCheck = false;
    bool m_downloading = false;
    bool m_silentDownload = false;
    bool m_restartRequested = false;
};
