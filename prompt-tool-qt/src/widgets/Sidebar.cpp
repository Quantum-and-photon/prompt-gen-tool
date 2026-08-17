#include "Sidebar.h"
#include "core/IconLoader.h"
#include "core/BrandTokens.h"
#include <QHBoxLayout>
#include <QFrame>
#include <QSignalMapper>
#include <QStyle>
#include <QScrollArea>
#include <QCoreApplication>

Sidebar::Sidebar(QWidget* parent)
    : QWidget(parent)
{
    setObjectName("Sidebar");
    setFixedWidth(Brand::SidebarWidth);

    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(0);

    // ---- Logo 区 ----
    auto* logoFrame = new QFrame;
    logoFrame->setFixedHeight(Brand::TopBarHeight);
    auto* logoLayout = new QHBoxLayout(logoFrame);
    logoLayout->setContentsMargins(16, 0, 0, 0);
    logoLayout->setSpacing(8);

    auto* logoIcon = new QLabel;
    logoIcon->setPixmap(IconLoader::sparkles(18).pixmap(18, 18));
    auto* logoText = new QLabel("PromptGen");
    logoText->setObjectName("SidebarLogo");
    auto* versionLabel = new QLabel(QStringLiteral("v%1").arg(
        QCoreApplication::applicationVersion().isEmpty()
            ? QStringLiteral("1.0.0")
            : QCoreApplication::applicationVersion()));
    versionLabel->setStyleSheet("color: #71717a; font-size: 11px;");

    logoLayout->addWidget(logoIcon);
    logoLayout->addWidget(logoText);
    logoLayout->addWidget(versionLabel);
    logoLayout->addStretch();

    m_layout->addWidget(logoFrame);

    // ---- 可滚动导航区 ----
    m_scrollArea = new QScrollArea;
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setFrameShape(QFrame::NoFrame);
    m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto* navContainer = new QWidget;
    m_navLayout = new QVBoxLayout(navContainer);
    m_navLayout->setContentsMargins(12, 8, 12, 8);
    m_navLayout->setSpacing(2);
    m_navLayout->addStretch();  // 末尾 stretch，项目插入其前

    m_scrollArea->setWidget(navContainer);
    m_layout->addWidget(m_scrollArea, 1);

    // ---- LLM 状态区 ----
    auto* statusFrame = new QFrame;
    statusFrame->setFixedHeight(60);
    auto* statusLayout = new QVBoxLayout(statusFrame);
    statusLayout->setContentsMargins(16, 8, 16, 8);
    statusLayout->setSpacing(4);

    auto* statusLabel = new QLabel("LLM 状态");
    statusLabel->setObjectName("LLMStatusLabel");
    auto* statusValueLayout = new QHBoxLayout;
    statusValueLayout->setSpacing(6);

    auto* dotLabel = new QLabel;
    dotLabel->setFixedSize(8, 8);
    dotLabel->setStyleSheet("background-color: #22c55e; border-radius: 4px;");

    auto* modelLabel = new QLabel("GPT-4 Turbo");
    modelLabel->setObjectName("LLMStatusValue");

    auto* badgeLabel = new QLabel("已连接");
    badgeLabel->setStyleSheet(
        "background-color: rgba(34,197,94,0.14); color: #22c55e; "
        "font-size: 10px; padding: 2px 6px; border-radius: 3px;");

    statusValueLayout->addWidget(dotLabel);
    statusValueLayout->addWidget(modelLabel);
    statusValueLayout->addStretch();
    statusValueLayout->addWidget(badgeLabel);

    statusLayout->addWidget(statusLabel);
    statusLayout->addLayout(statusValueLayout);

    // 顶部边框
    auto* separator = new QFrame;
    separator->setFixedHeight(1);
    separator->setStyleSheet("background-color: #27272a;");

    m_layout->addWidget(separator);
    m_layout->addWidget(statusFrame);
}

void Sidebar::addNavItem(const QString& id, const QString& title, const QString& iconName)
{
    auto* btn = new QPushButton;
    btn->setObjectName("NavButton");
    btn->setText("  " + title);
    btn->setIcon(IconLoader::load(iconName, 16, "#71717a"));
    btn->setIconSize(QSize(16, 16));
    btn->setCursor(Qt::PointingHandCursor);
    btn->setProperty("active", false);

    connect(btn, &QPushButton::clicked, this, [this, id]() {
        emit navClicked(id);
    });

    // 插入到 stretch 之前
    int insertIndex = m_navLayout->count() - 1; // 最后一个是 stretch
    m_navLayout->insertWidget(insertIndex, btn);
    m_navButtons[id] = btn;
}

void Sidebar::setActiveNav(const QString& id)
{
    m_activeId = id;
    for (auto it = m_navButtons.begin(); it != m_navButtons.end(); ++it) {
        bool active = (it.key() == id);
        it.value()->setProperty("active", active);
        it.value()->style()->unpolish(it.value());
        it.value()->style()->polish(it.value());
    }
}

void Sidebar::addSection(const QString& title)
{
    auto* label = new QLabel(title);
    label->setStyleSheet(
        "color: #71717a; font-size: 10px; font-weight: 600; "
        "padding: 16px 4px 4px 4px; text-transform: uppercase; "
        "letter-spacing: 0.05em;");
    int insertIndex = m_navLayout->count() - 1; // stretch 之前
    m_navLayout->insertWidget(insertIndex, label);
}
