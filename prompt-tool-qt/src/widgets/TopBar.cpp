#include "TopBar.h"
#include "core/IconLoader.h"
#include "core/BrandTokens.h"
#include <QHBoxLayout>

TopBar::TopBar(QWidget* parent)
    : QWidget(parent)
{
    setObjectName("TopBar");
    setFixedHeight(Brand::TopBarHeight);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(24, 0, 24, 0);
    layout->setSpacing(12);

    // 返回按钮 (默认隐藏)
    m_backBtn = new QPushButton;
    m_backBtn->setObjectName("IconButton");
    m_backBtn->setIcon(IconLoader::back(16));
    m_backBtn->setFixedSize(32, 32);
    m_backBtn->setCursor(Qt::PointingHandCursor);
    m_backBtn->hide();
    connect(m_backBtn, &QPushButton::clicked, this, &TopBar::backClicked);

    // 页面标题
    m_title = new QLabel("仪表盘");
    m_title->setObjectName("PageTitle");

    layout->addWidget(m_backBtn);
    layout->addWidget(m_title);
    layout->addStretch();

    // 搜索框
    m_search = new QLineEdit;
    m_search->setObjectName("TopBarSearch");
    m_search->setPlaceholderText("搜索提示词...");
    m_search->setFixedWidth(256);
    auto* searchAction = new QAction(m_search);
    searchAction->setIcon(IconLoader::search(14));
    m_search->addAction(searchAction, QLineEdit::TrailingPosition);

    connect(m_search, &QLineEdit::returnPressed, this, [this]() {
        emit searchRequested(m_search->text());
    });

    layout->addWidget(m_search);

    // 通知按钮
    m_bellBtn = new QPushButton;
    m_bellBtn->setObjectName("IconButton");
    m_bellBtn->setIcon(IconLoader::bell(16));
    m_bellBtn->setFixedSize(32, 32);
    m_bellBtn->setCursor(Qt::PointingHandCursor);
    connect(m_bellBtn, &QPushButton::clicked, this, &TopBar::bellClicked);

    layout->addWidget(m_bellBtn);

    // 用户头像
    auto* avatar = new QLabel;
    avatar->setFixedSize(32, 32);
    avatar->setStyleSheet(
        "background-color: rgba(129,140,248,0.2); border-radius: 16px;");
    avatar->setPixmap(IconLoader::user(16).pixmap(16, 16));
    avatar->setAlignment(Qt::AlignCenter);

    layout->addWidget(avatar);
}

void TopBar::setTitle(const QString& title)
{
    m_title->setText(title);
}
