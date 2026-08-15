// ============================================================
//  AboutPage.cpp — P-06 关于页面实现
// ============================================================

#include "AboutPage.h"

#include <QSettings>
#include <QSignalBlocker>

AboutPage::AboutPage(QWidget* parent)
    : BasePage(QStringLiteral("关于"), parent)
{
    buildUI();
}

void AboutPage::buildUI()
{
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
    m_versionLabel = new QLabel(QStringLiteral("v2.0.0 (Qt 6.12.0)"));
    m_versionLabel->setStyleSheet(
        QStringLiteral("color: %1; font-size: 13px;").arg(Brand::PrimaryLight));
    auto* descLbl = new QLabel(QStringLiteral("专业的提示词生成与管理工具"));
    descLbl->setStyleSheet(
        QStringLiteral("color: %1; font-size: 13px;").arg(Brand::MutedForeground));
    auto* buildLbl = new QLabel(QStringLiteral("Built with MinGW 13.1.0, Qt 6.12.0"));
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
        QStringLiteral("Qt 6.12.0 (Widgets / Sql / Network / Svg / PrintSupport)")));
    techCardLayout->addWidget(createInfoRow("database", QStringLiteral("数据库"),
        QStringLiteral("SQLite 3.x (WAL mode)")));
    techCardLayout->addWidget(createInfoRow("code", QStringLiteral("工具链"),
        QStringLiteral("MinGW 13.1.0 / C++17")));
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
        QStringLiteral("github.com/promptgen/prompt-tool")));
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
    updCardLayout->addWidget(createInfoRow("refresh-cw", QStringLiteral("当前版本"), QStringLiteral("v2.0.0")));

    auto* updActionRow = new QHBoxLayout;
    updActionRow->setSpacing(12);
    auto* checkBtn = createPrimaryButton(QStringLiteral("检查更新"), "refresh-cw");
    m_updateStatusLabel = new QLabel(QStringLiteral("点击检查是否有新版本"));
    m_updateStatusLabel->setStyleSheet(
        QStringLiteral("color: %1; font-size: 12px;").arg(Brand::MutedForeground));
    updActionRow->addWidget(checkBtn);
    updActionRow->addWidget(m_updateStatusLabel, 1);
    updCardLayout->addLayout(updActionRow);

    m_autoUpdateCheck = new QCheckBox(QStringLiteral("启动时自动检查更新"));
    m_autoUpdateCheck->setStyleSheet(
        QStringLiteral("color: %1; font-size: 13px;").arg(Brand::Foreground));
    updCardLayout->addWidget(m_autoUpdateCheck);
    contentLayout()->addWidget(updCard);

    contentLayout()->addStretch();

    connect(checkBtn, &QPushButton::clicked, this, &AboutPage::onCheckUpdate);
    connect(m_autoUpdateCheck, &QCheckBox::toggled, this, &AboutPage::onAutoUpdateToggled);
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
    // 模拟更新检查（无真实网络请求）
    m_updateStatusLabel->setText(QStringLiteral("已是最新版本，暂无更新"));
    m_updateStatusLabel->setStyleSheet(
        QStringLiteral("color: %1; font-size: 12px;").arg(Brand::Success.name()));
}

void AboutPage::onAutoUpdateToggled(bool checked)
{
    QSettings s(QSettings::IniFormat, QSettings::UserScope,
                QStringLiteral("PromptGen"), QStringLiteral("PromptGenTool"));
    s.setValue(QStringLiteral("update/autoCheck"), checked);
}

void AboutPage::refreshData()
{
    // 静态内容为主，仅恢复自动更新偏好
    if (!m_autoUpdateCheck)
        return;
    QSettings s(QSettings::IniFormat, QSettings::UserScope,
                QStringLiteral("PromptGen"), QStringLiteral("PromptGenTool"));
    const bool autoCheck = s.value(QStringLiteral("update/autoCheck"), false).toBool();
    QSignalBlocker b(m_autoUpdateCheck);
    m_autoUpdateCheck->setChecked(autoCheck);
}