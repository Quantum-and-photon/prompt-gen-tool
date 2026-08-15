// NotificationsPage.cpp — 通知中心实现（接入 NotificationService 真实数据）

#include "NotificationsPage.h"
#include "core/AppContext.h"
#include "core/NotificationService.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QButtonGroup>
#include <QListWidget>
#include <QListWidgetItem>

NotificationsPage::NotificationsPage(QWidget* parent)
    : BasePage("通知中心", parent)
{
    buildUI();
}

void NotificationsPage::buildUI()
{
    buildTopBar(contentLayout());
    buildFilterBar(contentLayout());
    buildListArea(contentLayout());
    buildStatsBar(contentLayout());
    contentLayout()->addStretch();

    auto& ns = NotificationService::instance();

    // 通知列表变化 → 刷新（使用排队连接，避免在点击处理过程中重建列表）
    connect(&ns, &NotificationService::notificationAdded,
            this, &NotificationsPage::refreshList, Qt::QueuedConnection);
    connect(&ns, &NotificationService::unreadCountChanged,
            this, &NotificationsPage::refreshList, Qt::QueuedConnection);
    connect(&ns, &NotificationService::allCleared,
            this, &NotificationsPage::refreshList, Qt::QueuedConnection);

    // 点击单条通知 → 标记已读
    connect(m_list, &QListWidget::itemClicked, this, [](QListWidgetItem* item) {
        if (!item) return;
        QString id = item->data(Qt::UserRole).toString();
        if (!id.isEmpty())
            NotificationService::instance().markRead(id);
    });

    refreshList();
}

void NotificationsPage::buildTopBar(QVBoxLayout* parent)
{
    auto* header = createHeaderRow("集中查看安全提醒、系统通知与生成完成消息");
    auto* markBtn = createSecondaryButton("全部已读", "check");
    auto* clearBtn = createSecondaryButton("清空", "trash-2");
    header->addWidget(markBtn);
    header->addWidget(clearBtn);
    parent->addLayout(header);

    connect(markBtn, &QPushButton::clicked, this, &NotificationsPage::onMarkAllRead);
    connect(clearBtn, &QPushButton::clicked, this, &NotificationsPage::onClearAll);
}

void NotificationsPage::buildFilterBar(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(8);

    auto* chipWrap = new QFrame;
    chipWrap->setObjectName("FilterChipBar");
    chipWrap->setStyleSheet(QStringLiteral(
        "QFrame#FilterChipBar { border: none; }"
        "QPushButton#FilterChip { background-color: %1; border: 1px solid %2; "
        "border-radius: 14px; padding: 6px 14px; color: %3; font-size: 13px; }"
        "QPushButton#FilterChip:hover { border-color: #3f3f46; }"
        "QPushButton#FilterChip:checked { background-color: %4; border-color: %4; "
        "color: %5; font-weight: 600; }")
        .arg(Brand::Card, Brand::Border, Brand::Foreground, Brand::Primary, Brand::PrimaryFg));

    auto* chipLayout = new QHBoxLayout(chipWrap);
    chipLayout->setContentsMargins(0, 0, 0, 0);
    chipLayout->setSpacing(8);

    m_filterGroup = new QButtonGroup(this);
    m_filterGroup->setExclusive(true);
    const QStringList filters = {"全部", "未读", "安全提醒", "系统通知", "生成完成"};
    for (int i = 0; i < filters.size(); ++i) {
        auto* btn = new QPushButton(filters[i]);
        btn->setObjectName("FilterChip");
        btn->setCheckable(true);
        btn->setCursor(Qt::PointingHandCursor);
        if (i == 0) btn->setChecked(true);
        m_filterGroup->addButton(btn, i);
        chipLayout->addWidget(btn);
    }
    bar->addWidget(chipWrap);
    bar->addStretch();
    parent->addLayout(bar);

    connect(m_filterGroup, &QButtonGroup::idClicked, this, &NotificationsPage::onFilterClicked);
}

void NotificationsPage::buildListArea(QVBoxLayout* parent)
{
    m_list = new QListWidget;
    m_list->setObjectName("NotificationList");
    m_list->setSpacing(8);
    m_list->setStyleSheet(QStringLiteral(
        "QListWidget { background-color: transparent; border: none; }"
        "QListWidget::item { padding: 0; border: none; }"));
    parent->addWidget(m_list, 1);
}

void NotificationsPage::buildStatsBar(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(8);
    auto* icon = new QLabel;
    icon->setPixmap(IconLoader::load("bell", 14, Brand::MutedForeground).pixmap(14, 14));
    m_statsLabel = new QLabel("共 0 条通知，0 条未读");
    m_statsLabel->setObjectName("MutedLabel");
    bar->addWidget(icon);
    bar->addWidget(m_statsLabel);
    bar->addStretch();
    parent->addLayout(bar);
}

void NotificationsPage::refreshData()
{
    refreshList();
}

void NotificationsPage::refreshList()
{
    if (!m_list) return;
    m_list->clear();

    const auto notifs = NotificationService::instance().allNotifications();
    const int total = notifs.size();
    const int unread = NotificationService::instance().unreadCount();

    int secCount = 0, sysCount = 0, genCount = 0;
    for (const auto& n : notifs) {
        if (n.type == "warning" || n.type == "error") ++secCount;
        else if (n.type == "info") ++sysCount;
        else if (n.type == "success") ++genCount;
    }

    // 更新筛选标签计数
    if (m_filterGroup) {
        if (auto* b = m_filterGroup->button(0)) b->setText(QString("全部(%1)").arg(total));
        if (auto* b = m_filterGroup->button(1)) b->setText(QString("未读(%1)").arg(unread));
        if (auto* b = m_filterGroup->button(2)) b->setText(QString("安全提醒(%1)").arg(secCount));
        if (auto* b = m_filterGroup->button(3)) b->setText(QString("系统通知(%1)").arg(sysCount));
        if (auto* b = m_filterGroup->button(4)) b->setText(QString("生成完成(%1)").arg(genCount));
    }

    int filterId = m_filterGroup ? m_filterGroup->checkedId() : 0;
    if (filterId < 0) filterId = 0;

    for (const auto& n : notifs) {
        bool isSec = (n.type == "warning" || n.type == "error");
        bool isSys = (n.type == "info");
        bool isGen = (n.type == "success");

        if (filterId == 1 && n.read) continue;       // 未读
        else if (filterId == 2 && !isSec) continue;  // 安全提醒
        else if (filterId == 3 && !isSys) continue;  // 系统通知
        else if (filterId == 4 && !isGen) continue;  // 生成完成

        auto* item = new QListWidgetItem(m_list);
        item->setSizeHint(QSize(0, 100));
        item->setData(Qt::UserRole, n.id);
        m_list->addItem(item);
        m_list->setItemWidget(item, createNotificationItem(
            n.type, n.title, n.message,
            n.createdAt.toString("MM-dd HH:mm"), !n.read));
    }

    // 空状态
    if (m_list->count() == 0) {
        auto* item = new QListWidgetItem(m_list);
        item->setSizeHint(QSize(0, 80));
        auto* empty = new QLabel(filterId == 0 ? "暂无通知" : "该分类下暂无通知");
        empty->setAlignment(Qt::AlignCenter);
        empty->setStyleSheet(QStringLiteral("QLabel { color: %1; font-size: 14px; }").arg(Brand::MutedForeground));
        m_list->addItem(item);
        m_list->setItemWidget(item, empty);
    }

    if (m_statsLabel)
        m_statsLabel->setText(QString("共 %1 条通知，%2 条未读").arg(total).arg(unread));
}

QWidget* NotificationsPage::createNotificationItem(const QString& type, const QString& title,
                                                   const QString& desc, const QString& time,
                                                   bool unread)
{
    auto* frame = new QFrame;
    frame->setObjectName("NotificationItem");
    frame->setStyleSheet(QStringLiteral(
        "QFrame#NotificationItem { background-color: %1; border: 1px solid %2; "
        "border-radius: 10px; }")
        .arg(Brand::Card, Brand::Border));

    auto* layout = new QHBoxLayout(frame);
    layout->setContentsMargins(16, 12, 16, 12);
    layout->setSpacing(14);

    // 左侧图标 — 按类型着色: warning/error=红 / info=蓝 / success=绿
    QString iconName, iconColor, badgeBg, tagText, tagType;
    if (type == "warning" || type == "error") {
        iconName = "alert-triangle"; iconColor = "#ef4444"; badgeBg = "rgba(239,68,68,0.12)";
        tagText = "安全提醒"; tagType = "error";
    } else if (type == "info") {
        iconName = "info"; iconColor = "#3b82f6"; badgeBg = "rgba(59,130,246,0.12)";
        tagText = "系统通知"; tagType = "info";
    } else { // success
        iconName = "sparkles"; iconColor = "#22c55e"; badgeBg = "rgba(34,197,94,0.12)";
        tagText = "生成完成"; tagType = "success";
    }

    auto* iconLbl = new QLabel;
    iconLbl->setPixmap(IconLoader::load(iconName, 20, iconColor).pixmap(20, 20));
    iconLbl->setFixedSize(36, 36);
    iconLbl->setAlignment(Qt::AlignCenter);
    iconLbl->setStyleSheet(QStringLiteral("QLabel { background-color: %1; border-radius: 18px; }").arg(badgeBg));
    layout->addWidget(iconLbl);

    // 中间内容: 标题 + 标签 / 描述 / 时间
    auto* center = new QVBoxLayout;
    center->setSpacing(4);

    auto* titleRow = new QHBoxLayout;
    titleRow->setSpacing(8);
    auto* titleLbl = new QLabel(title);
    titleLbl->setStyleSheet(QStringLiteral("QLabel { color: %1; font-size: 14px; font-weight: 600; }").arg(Brand::Foreground));
    titleRow->addWidget(titleLbl);
    titleRow->addWidget(createTag(tagText, tagType));
    titleRow->addStretch();
    center->addLayout(titleRow);

    auto* descLbl = new QLabel(desc);
    descLbl->setWordWrap(true);
    descLbl->setStyleSheet(QStringLiteral("QLabel { color: %1; font-size: 13px; }").arg(Brand::MutedForeground));
    center->addWidget(descLbl);

    auto* timeLbl = new QLabel(time);
    timeLbl->setStyleSheet(QStringLiteral("QLabel { color: %1; font-size: 12px; }").arg(Brand::MutedForeground));
    center->addWidget(timeLbl);

    layout->addLayout(center, 1);

    // 右侧: 未读圆点 + 操作按钮
    auto* right = new QVBoxLayout;
    right->setSpacing(10);

    auto* dot = new QLabel;
    dot->setFixedSize(10, 10);
    dot->setStyleSheet(unread
        ? QStringLiteral("QLabel { background-color: %1; border-radius: 5px; }").arg(Brand::Primary)
        : QStringLiteral("QLabel { background-color: transparent; }"));
    right->addWidget(dot, 0, Qt::AlignRight | Qt::AlignTop);

    auto* actionBtn = createSecondaryButton("查看", "chevron-right");
    actionBtn->setFixedHeight(30);
    right->addWidget(actionBtn, 0, Qt::AlignRight | Qt::AlignTop);
    right->addStretch();

    layout->addLayout(right);

    return frame;
}

void NotificationsPage::onMarkAllRead()
{
    NotificationService::instance().markAllRead();
}

void NotificationsPage::onClearAll()
{
    NotificationService::instance().clearAll();
}

void NotificationsPage::onFilterClicked(int id)
{
    Q_UNUSED(id);
    refreshList();
}
