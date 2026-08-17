// ============================================================
//  AboutPage.cpp - P-06 关于页面实现
// ============================================================

#include "AboutPage.h"
#include "core/ConfigManager.h"
#include "widgets/UpdateDialog.h"

#include <QSettings>
#include <QSignalBlocker>
#include <QCoreApplication>

AboutPage::AboutPage(QWidget* parent)
    : BasePage(QStringLiteral("关于"), parent)
{
    buildUI();
}

void AboutPage::buildUI()
{
    const QString appVer = QCoreApplication::applicationVersion().isEmpty()
        ? QStringLiteral("1.0.0")
        : QCoreApplication::applicationVersion();

    // 头部行
    auto* header = createHeaderRow(QStringLiteral("版本信息与开源许可"));
    contentLayout()->addLayout(header);

    // ---- 1. 应用信息卡片 ----
    QVBoxLayout* appCardLayout = nullptr;
    auto* appCard = createCard(appCardLayout);

    auto* topRow = new QHBoxLayout;
    topRow->setSpacing(16);
    auto* iconLabel = new QLabel;
    iconLabel->setPixmap(createAppIcon(64));
    topRow->addWidget(iconLabel, 0, Qt::AlignTop);

    auto* infoBox = new QVBoxLayout;
    infoBox->setSpacing(4);
    auto* nameLbl = new QLabel(QStringLiteral("PromptGen Tool"));
    nameLbl->setStyleSheet(
        QStringLiteral("color: %1; font-size: 20px; font-weight: 700;").arg(Brand::Foreground));
    m_versionLabel = new QLabel(QStringLiteral("v%1 (Qt %2)").arg(appVer, QT_VERSION_STR));
    m_versionLabel->setStyleSheet(
        QStringLiteral("color: %1; font-size: 13px;").arg(Brand::PrimaryLight));
    auto* descLbl = new QLabel(QStringLiteral("专业的提示词生成与管理工具"));
    descLbl->setStyleSheet(
        QStringLiteral("color: %1; font-size: 13px;").arg(Brand::MutedForeground));
    auto* buildLbl = new QLabel(QStringLiteral("Built with MSVC, Qt %1").arg(QT_VERSION_STR));
    buildLbl->setStyleSheet(
        QStringLiteral("color: %1; font-size: 12px;").arg(Brand::MutedForeground));
    infoBox->addWidget(nameLbl);
    infoBox->addWidget(m_versionLabel);
    infoBox->addWidget(descLbl);
    infoBox->addWidget(buildLbl);
    topRow->addLayout(infoBox);
    topRow->addStretch();
    appCardLayout->addLayout(topRow);
    contentLayout()->addWidget(appCard);

    // ---- 2. 技术栈卡片 ----
    QVBoxLayout* techCardLayout = nullptr;
    auto* techCard = createCard(techCardLayout);
    auto* techTitle = new QLabel(QStringLiteral("技术栈"));
    techTitle->setStyleSheet(
        QStringLiteral("color: %1; font-size: 14px; font-weight: 600;").arg(Brand::Foreground));
    techCardLayout->addWidget(techTitle);
    techCardLayout->addWidget(createInfoRow("cpu", QStringLiteral("框架"),
        QStringLiteral("Qt %1 (Widgets / Sql / Network / Svg / PrintSupport)").arg(QT_VERSION_STR)));
    techCardLayout->addWidget(createInfoRow("database", QStringLiteral("数据库"),
        QStringLiteral("SQLite 3.x (WAL mode)")));
    techCardLayout->addWidget(createInfoRow("code", QStringLiteral("工具链"),
        QStringLiteral("MSVC / C++17")));
    techCardLayout->addWidget(createInfoRow("book-open", QStringLiteral("字体"),
        QStringLiteral("Inter UI + JetBrains Mono")));
    contentLayout()->addWidget(techCard);

    // ---- 3. 开源许可卡片 ----
    QVBoxLayout* licCardLayout = nullptr;
    auto* licCard = createCard(licCardLayout);
    auto* licTitle = new QLabel(QStringLiteral("开源许可"));
    licTitle->setStyleSheet(
        QStringLiteral("color: %1; font-size: 14px; font-weight: 600;").arg(Brand::Foreground));
    licCardLayout->addWidget(licTitle);
    licCardLayout->addWidget(createInfoRow("shield-check", QStringLiteral("Qt"), QStringLiteral("LGPL v3")));
    licCardLayout->addWidget(createInfoRow("file-text", QStringLiteral("本项目"), QStringLiteral("MIT License")));
    contentLayout()->addWidget(licCard);

    // ---- 4. 反馈渠道卡片 ----
    QVBoxLayout* fbCardLayout = nullptr;
    auto* fbCard = createCard(fbCardLayout);
    auto* fbTitle = new QLabel(QStringLiteral("反馈渠道"));
    fbTitle->setStyleSheet(
        QStringLiteral("color: %1; font-size: 14px; font-weight: 600;").arg(Brand::Foreground));
    fbCardLayout->addWidget(fbTitle);
    fbCardLayout->addWidget(createInfoRow("link", QStringLiteral("GitHub"),
        QStringLiteral("github.com/Quantum-and-photon/prompt-gen-tool")));
    fbCardLayout->addWidget(createInfoRow("bell", QStringLiteral("问题反馈"),
        QStringLiteral("通过 GitHub Issues 提交")));
    fbCardLayout->addWidget(createInfoRow("sparkles", QStringLiteral("功能建议"),
        QStringLiteral("欢迎提交 Feature Request")));
    contentLayout()->addWidget(fbCard);

    // ---- 5. 更新检查卡片 ----
    QVBoxLayout* updCardLayout = nullptr;
    auto* updCard = createCard(updCardLayout);
    auto* updTitle = new QLabel(QStringLiteral("更新检查"));
    updTitle->setStyleSheet(
        QStringLiteral("color: %1; font-size: 14px; font-weight: 600;").arg(Brand::Foreground));
    updCardLayout->addWidget(updTitle);
    updCardLayout->addWidget(createInfoRow("refresh-cw", QStringLiteral("当前版本"),
        QStringLiteral("v%1").arg(appVer)));

    auto* updActionRow = new QHBoxLayout;
    updActionRow->setSpacing(12);
    m_checkBtn = createPrimaryButton(QStringLiteral("检查更新"), "refresh-cw");
    m_updateStatusLabel = new QLabel(QStringLiteral("通过 GitHub Releases 检查新版本"));
    m_updateStatusLabel->setStyleSheet(
        QStringLiteral("color: %1; font-size: 12px;").arg(Brand::MutedForeground));
    updActionRow->addWidget(m_checkBtn);
    updActionRow->addWidget(m_updateStatusLabel, 1);
    updCardLayout->addLayout(updActionRow);

    m_autoUpdateCheck = new QCheckBox(QStringLiteral("启动时自动检查更新（24 小时内仅一次）"));
    m_autoUpdateCheck->setStyleSheet(
        QStringLiteral("color: %1; font-size: 13px;").arg(Brand::Foreground));
    updCardLayout->addWidget(m_autoUpdateCheck);
    contentLayout()->addWidget(updCard);

    contentLayout()->addStretch();

    connect(m_checkBtn, &QPushButton::clicked, this, &AboutPage::onCheckUpdate);
    connect(m_autoUpdateCheck, &QCheckBox::toggled, this, [this](bool checked) {
        // 与 ConfigManager 统一存储，设置页与本页同步
        ConfigManager::instance().setAutoUpdateCheckEnabled(checked);
        ConfigManager::instance().save();
    });

    // 更新服务信号联动
    auto* svc = UpdateService::instance();
    connect(svc, &UpdateService::updateAvailable, this, &AboutPage::onUpdateAvailable);
    connect(svc, &UpdateService::checkFinished, this, &AboutPage::onUpdateCheckFinished);

    // 恢复自动更新偏好（ConfigManager 为唯一数据源）
    {
        QSignalBlocker b(m_autoUpdateCheck);
        m_autoUpdateCheck->setChecked(ConfigManager::instance().autoUpdateCheckEnabled());
    }
}

QFrame* AboutPage::createInfoRow(const QString& icon, const QString& label, const QString& value)
{
    auto* row = new QFrame;
    auto* lay = new QHBoxLayout(row);
    lay->setContentsMargins(0, 4, 0, 4);
    lay->setSpacing(10);

    auto* iconLbl = new QLabel;
    iconLbl->setPixmap(IconLoader::load(icon, 16, Brand::PrimaryLight).pixmap(16, 16));

    auto* lbl = new QLabel(label);
    lbl->setMinimumWidth(80);
    lbl->setStyleSheet(
        QStringLiteral("color: %1; font-size: 13px;").arg(Brand::MutedForeground));

    auto* val = new QLabel(value);
    val->setWordWrap(true);
    val->setStyleSheet(
        QStringLiteral("color: %1; font-size: 13px;").arg(Brand::Foreground));

    lay->addWidget(iconLbl);
    lay->addWidget(lbl);
    lay->addWidget(val, 1);
    return row;
}

QPixmap AboutPage::createAppIcon(int size) const
{
    QPixmap pix(size, size);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    // indigo 圆形底
    p.setBrush(QColor(Brand::PrimaryDark));
    p.setPen(Qt::NoPen);
    p.drawEllipse(0, 0, size, size);
    // "P" 字母
    p.setPen(QColor(Brand::PrimaryFg));
    QFont f = p.font();
    f.setPointSizeF(size * 0.5);
    f.setBold(true);
    p.setFont(f);
    p.drawText(pix.rect(), Qt::AlignCenter, QStringLiteral("P"));
    return pix;
}

void AboutPage::onCheckUpdate()
{
    if (!m_checkBtn || !m_updateStatusLabel)
        return;

    m_updateFromAbout = true;
    m_checkBtn->setEnabled(false);
    m_checkBtn->setText(QStringLiteral("检查中..."));
    m_updateStatusLabel->setText(QStringLiteral("正在连接 GitHub Releases..."));
    m_updateStatusLabel->setStyleSheet(
        QStringLiteral("color: %1; font-size: 12px;").arg(Brand::MutedForeground));

    // manual=true 强制检查，不受 24 小时节流限制
    UpdateService::instance()->checkForUpdates(true);
}

void AboutPage::onUpdateAvailable(const ReleaseInfo& info)
{
    if (m_checkBtn) {
        m_checkBtn->setEnabled(true);
        m_checkBtn->setText(QStringLiteral("检查更新"));
    }

    if (m_updateFromAbout) {
        m_updateFromAbout = false;
        const QString local = QCoreApplication::applicationVersion().isEmpty()
            ? QStringLiteral("1.0.0") : QCoreApplication::applicationVersion();
        m_updateStatusLabel->setText(QStringLiteral("发现新版本 v%1 -> %2").arg(local, info.tag));
        m_updateStatusLabel->setStyleSheet(
            QStringLiteral("color: %1; font-size: 12px;").arg(Brand::PrimaryLight));

        auto* dlg = new UpdateDialog(info, this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();
    } else if (m_updateStatusLabel) {
        m_updateStatusLabel->setText(QStringLiteral("发现新版本 %1").arg(info.tag));
    }
}

void AboutPage::onUpdateCheckFinished(bool hasUpdate, const QString& message)
{
    if (hasUpdate)
        return;   // 有更新时由 onUpdateAvailable 处理

    if (m_checkBtn) {
        m_checkBtn->setEnabled(true);
        m_checkBtn->setText(QStringLiteral("检查更新"));
    }

    if (m_updateFromAbout) {
        m_updateFromAbout = false;
        m_updateStatusLabel->setText(message);
        m_updateStatusLabel->setStyleSheet(
            QStringLiteral("color: %1; font-size: 12px;").arg(Brand::Success.name()));
    }
}

void AboutPage::refreshData()
{
    // 静态内容为主，仅恢复自动更新偏好
    if (!m_autoUpdateCheck)
        return;
    QSignalBlocker b(m_autoUpdateCheck);
    m_autoUpdateCheck->setChecked(ConfigManager::instance().autoUpdateCheckEnabled());
}
