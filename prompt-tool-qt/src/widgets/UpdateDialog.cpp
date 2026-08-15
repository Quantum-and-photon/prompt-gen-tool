// ============================================================
//  UpdateDialog.cpp — 更新对话框实现
//  展示新版本信息 + 下载进度 + 立即更新/重启即更新操作
// ============================================================

#include "UpdateDialog.h"
#include "core/BrandTokens.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QFileInfo>
#include <QCloseEvent>
#include <QDebug>

UpdateDialog::UpdateDialog(const ReleaseInfo& info, QWidget* parent)
    : QDialog(parent)
    , m_info(info)
{
    setWindowTitle(QStringLiteral("发现新版本"));
    setFixedSize(520, 420);
    setModal(true);

    buildUI();

    auto* svc = UpdateService::instance();
    connect(svc, &UpdateService::downloadProgress,
            this, &UpdateDialog::onProgress);
    connect(svc, &UpdateService::downloadFinished,
            this, &UpdateDialog::onDownloadFinished);
}

void UpdateDialog::buildUI()
{
    // ---- 整体暗色主题 ----
    QString qss = QStringLiteral(
        "QDialog { background-color: %1; }"
        "QLabel  { color: %2; font-family: %3; }"
        "QTextEdit { background-color: %4; color: %2; border: 1px solid %5;"
        "  border-radius: %6px; font-family: %3; font-size: 13px; padding: 8px; }"
        "QPushButton { font-family: %3; font-size: 13px; padding: 8px 20px;"
        "  border-radius: %6px; border: none; }"
        "QProgressBar { background-color: %4; border: 1px solid %5;"
        "  border-radius: %6px; text-align: center; color: %2; height: 24px; }"
        "QProgressBar::chunk { background-color: %7; border-radius: %6px; }"
    ).arg(Brand::Card,                          // dialog bg
          Brand::Foreground,                    // text
          Brand::FontSans,                      // font
          Brand::Muted,                         // edit/progress bg
          Brand::Border,                        // border
          QString::number(Brand::RadiusMedium), // radius
          Brand::Primary);                      // progress chunk

    setStyleSheet(qss);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(12);

    // ---- 标题 ----
    m_titleLabel = new QLabel(QStringLiteral("发现新版本"));
    QString titleQss = QStringLiteral(
        "QLabel { font-size: 20px; font-weight: 600; color: %1; }"
    ).arg(Brand::PrimaryLight);
    m_titleLabel->setStyleSheet(titleQss);
    layout->addWidget(m_titleLabel);

    // ---- 版本信息 ----
    m_versionLabel = new QLabel(
        QStringLiteral("%1  →  %2")
            .arg(UpdateService::instance()->localVersion(), m_info.tag));
    m_versionLabel->setStyleSheet(
        QStringLiteral("QLabel { font-size: 14px; color: %1; }").arg(Brand::MutedForeground));
    layout->addWidget(m_versionLabel);

    if (!m_info.publishedAt.isEmpty()) {
        QString dateStr = m_info.publishedAt;
        dateStr = dateStr.left(10);  // 取 YYYY-MM-DD
        auto* dateLabel = new QLabel(QStringLiteral("发布日期: %1").arg(dateStr));
        dateLabel->setStyleSheet(
            QStringLiteral("QLabel { font-size: 12px; color: %1; }").arg(Brand::MutedForeground));
        layout->addWidget(dateLabel);
    }

    // ---- 发布说明 ----
    m_notesEdit = new QTextEdit;
    m_notesEdit->setReadOnly(true);
    m_notesEdit->setPlainText(m_info.notes.isEmpty()
        ? QStringLiteral("（无发布说明）")
        : m_info.notes);
    layout->addWidget(m_notesEdit, 1);

    // ---- 状态/进度区 ----
    m_statusLabel = new QLabel(QStringLiteral("点击「立即更新」开始下载"));
    m_statusLabel->setStyleSheet(
        QStringLiteral("QLabel { font-size: 12px; color: %1; }").arg(Brand::MutedForeground));
    layout->addWidget(m_statusLabel);

    m_progress = new QProgressBar;
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    m_progress->setVisible(false);
    layout->addWidget(m_progress);

    // ---- 按钮区 ----
    auto* btnLayout = new QHBoxLayout;
    btnLayout->setSpacing(8);
    btnLayout->addStretch();

    m_laterBtn = new QPushButton(QStringLiteral("稍后"));
    m_laterBtn->setStyleSheet(
        QStringLiteral("QPushButton { background-color: %1; color: %2; }"
                       "QPushButton:hover { background-color: %3; }")
            .arg(Brand::Muted, Brand::Foreground, Brand::Border));

    m_updateBtn = new QPushButton(QStringLiteral("立即更新"));
    m_updateBtn->setStyleSheet(
        QStringLiteral("QPushButton { background-color: %1; color: %2; font-weight: 600; }"
                       "QPushButton:hover { background-color: %3; }"
                       "QPushButton:disabled { background-color: %4; color: %5; }")
            .arg(Brand::Primary, Brand::PrimaryFg, Brand::PrimaryDark,
                 Brand::Muted, Brand::MutedForeground));

    m_cancelBtn = new QPushButton(QStringLiteral("取消下载"));
    m_cancelBtn->setStyleSheet(
        QStringLiteral("QPushButton { background-color: %1; color: %2; }"
                       "QPushButton:hover { background-color: %3; }")
            .arg(Brand::Muted, Brand::Foreground, Brand::Border));
    m_cancelBtn->setVisible(false);

    m_restartBtn = new QPushButton(QStringLiteral("重启即更新"));
    m_restartBtn->setStyleSheet(
        QStringLiteral("QPushButton { background-color: %1; color: %2; font-weight: 600; }"
                       "QPushButton:hover { background-color: %3; }")
            .arg(Brand::Primary, Brand::PrimaryFg, Brand::PrimaryDark));
    m_restartBtn->setVisible(false);

    btnLayout->addWidget(m_cancelBtn);
    btnLayout->addWidget(m_restartBtn);
    btnLayout->addWidget(m_laterBtn);
    btnLayout->addWidget(m_updateBtn);
    layout->addLayout(btnLayout);

    // ---- 信号连接 ----
    connect(m_updateBtn,  &QPushButton::clicked, this, &UpdateDialog::onUpdateClicked);
    connect(m_cancelBtn,  &QPushButton::clicked, this, &UpdateDialog::onCancelClicked);
    connect(m_restartBtn, &QPushButton::clicked, this, &UpdateDialog::onRestartClicked);
    connect(m_laterBtn,   &QPushButton::clicked, this, &QDialog::reject);
}

void UpdateDialog::onUpdateClicked()
{
    m_updateBtn->setEnabled(false);
    m_laterBtn->setEnabled(false);
    setStateDownloading();

    UpdateService::instance()->startDownload(m_info, false /* 带进度 */);
}

void UpdateDialog::onCancelClicked()
{
    UpdateService::instance()->cancelDownload();

    m_progress->setVisible(false);
    m_cancelBtn->setVisible(false);
    m_updateBtn->setEnabled(true);
    m_updateBtn->setVisible(true);
    m_laterBtn->setEnabled(true);
    m_laterBtn->setVisible(true);
    m_statusLabel->setText(QStringLiteral("下载已取消"));
}

void UpdateDialog::onRestartClicked()
{
    // 标记重启请求，关闭对话框后由 main.cpp 在退出时应用
    UpdateService::instance()->requestRestart();
    accept();
    // 触发应用退出 → main.cpp 中 app.exec() 返回后执行原地替换 + 重启
    QCoreApplication::quit();
}

void UpdateDialog::onProgress(int percent, qint64 received, qint64 total)
{
    m_progress->setValue(percent);

    auto formatSize = [](qint64 bytes) -> QString {
        if (bytes < 1024)        return QStringLiteral("%1 B").arg(bytes);
        if (bytes < 1024 * 1024) return QStringLiteral("%1 KB").arg(bytes / 1024);
        return QStringLiteral("%1 MB").arg(bytes / (1024 * 1024));
    };

    if (total > 0) {
        m_statusLabel->setText(
            QStringLiteral("下载中... %1%  (%2 / %3)")
                .arg(percent).arg(formatSize(received)).arg(formatSize(total)));
    } else {
        m_statusLabel->setText(
            QStringLiteral("下载中... %1%").arg(percent));
    }
}

void UpdateDialog::onDownloadFinished(bool success, const QString& filePath, const QString& error)
{
    Q_UNUSED(filePath);

    if (!success) {
        m_progress->setVisible(false);
        m_cancelBtn->setVisible(false);
        m_updateBtn->setEnabled(true);
        m_updateBtn->setVisible(true);
        m_laterBtn->setEnabled(true);
        m_laterBtn->setVisible(true);
        m_statusLabel->setText(QStringLiteral("下载失败: %1").arg(error));
        return;
    }

    setStateDownloaded();
}

void UpdateDialog::setStateDownloading()
{
    m_progress->setValue(0);
    m_progress->setVisible(true);
    m_cancelBtn->setVisible(true);
    m_updateBtn->setVisible(false);
    m_laterBtn->setVisible(false);
    m_restartBtn->setVisible(false);
    m_statusLabel->setText(QStringLiteral("准备下载..."));
}

void UpdateDialog::setStateDownloaded()
{
    m_progress->setVisible(false);
    m_cancelBtn->setVisible(false);
    m_updateBtn->setVisible(false);
    m_laterBtn->setText(QStringLiteral("稍后重启"));
    m_laterBtn->setVisible(true);
    m_restartBtn->setVisible(true);
    m_statusLabel->setText(QStringLiteral("下载完成。点击「重启即更新」立即应用，或「稍后重启」在下次退出时自动应用。"));
}

void UpdateDialog::closeEvent(QCloseEvent* event)
{
    // 下载进行中时阻止关闭（防止半成品文件残留）
    if (UpdateService::instance()->isDownloading()) {
        event->ignore();
        return;
    }
    event->accept();
}
