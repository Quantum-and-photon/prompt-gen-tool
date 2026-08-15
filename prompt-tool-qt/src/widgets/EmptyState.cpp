#include "widgets/EmptyState.h"
#include "core/IconLoader.h"
#include "core/BrandTokens.h"

#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

EmptyState::EmptyState(const QString& icon,
                       const QString& title,
                       const QString& description,
                       QWidget* parent)
    : QWidget(parent)
    , m_iconLabel(new QLabel(this))
    , m_titleLabel(new QLabel(this))
    , m_descLabel(new QLabel(this))
    , m_actionButton(new QPushButton(this))
    , m_mainLayout(new QVBoxLayout(this))
    , m_iconName(icon)
{
    setupUi();
    setTitle(title);
    setDescription(description);
    setIcon(icon);
    applyStyle();
}

void EmptyState::setupUi()
{
    // 图标 48x48
    m_iconLabel->setFixedSize(48, 48);
    m_iconLabel->setAlignment(Qt::AlignCenter);
    m_iconLabel->setScaledContents(false);

    // 标题：16px 粗体
    m_titleLabel->setAlignment(Qt::AlignCenter);
    QFont titleFont = font();
    titleFont.setPixelSize(16);
    titleFont.setBold(true);
    m_titleLabel->setFont(titleFont);

    // 描述：13px
    m_descLabel->setAlignment(Qt::AlignCenter);
    m_descLabel->setWordWrap(true);
    QFont descFont = font();
    descFont.setPixelSize(13);
    m_descLabel->setFont(descFont);

    // 行动按钮（默认隐藏）
    m_actionButton->setCursor(Qt::PointingHandCursor);
    m_actionButton->hide();

    // 内容容器（图标 → 标题 → 描述 → 按钮）
    auto* content = new QVBoxLayout();
    content->setSpacing(0);
    content->addWidget(m_iconLabel, 0, Qt::AlignCenter);
    content->addSpacing(16);
    content->addWidget(m_titleLabel, 0, Qt::AlignCenter);
    content->addSpacing(8);
    content->addWidget(m_descLabel, 0, Qt::AlignCenter);
    content->addSpacing(16);
    content->addWidget(m_actionButton, 0, Qt::AlignCenter);

    // 主布局：上下 stretch 实现垂直居中
    m_mainLayout->setAlignment(Qt::AlignCenter);
    m_mainLayout->setContentsMargins(24, 24, 24, 24);
    m_mainLayout->addStretch(1);
    m_mainLayout->addLayout(content);
    m_mainLayout->addStretch(1);
}

void EmptyState::applyStyle()
{
    // 整体背景透明
    setStyleSheet(QStringLiteral("EmptyState{background:transparent;}"));

    // 标题：Foreground
    m_titleLabel->setStyleSheet(
        QStringLiteral("QLabel{color:%1;background:transparent;}")
            .arg(Brand::Foreground));

    // 描述：MutedForeground
    m_descLabel->setStyleSheet(
        QStringLiteral("QLabel{color:%1;background:transparent;}")
            .arg(Brand::MutedForeground));

    m_iconLabel->setStyleSheet(QStringLiteral("QLabel{background:transparent;}"));

    // 行动按钮：主色填充
    m_actionButton->setStyleSheet(
        QStringLiteral(
            "QPushButton{background:%1;color:%2;border:1px solid %3;"
            "border-radius:%4px;padding:8px 20px;font-size:13px;}"
            "QPushButton:hover{background:%5;}"
            "QPushButton:pressed{background:%6;}")
            .arg(Brand::Primary, Brand::PrimaryFg, Brand::Border)
            .arg(Brand::RadiusSmall)
            .arg(Brand::PrimaryDark, Brand::PrimaryLight));
}

void EmptyState::setIcon(const QString& icon)
{
    m_iconName = icon;
    if (icon.isEmpty()) {
        m_iconLabel->clear();
        return;
    }
    // 用 IconLoader 加载，颜色为 MutedForeground
    const QIcon qi = IconLoader::load(icon, 48, Brand::MutedForeground);
    m_iconLabel->setPixmap(qi.pixmap(48, 48));
}

void EmptyState::setTitle(const QString& title)
{
    m_titleLabel->setText(title);
}

void EmptyState::setDescription(const QString& desc)
{
    m_descLabel->setText(desc);
}

void EmptyState::setActionText(const QString& text)
{
    if (text.isEmpty()) {
        m_actionButton->hide();
        m_actionButton->setText(QString());
    } else {
        m_actionButton->setText(text);
        m_actionButton->show();
    }
}