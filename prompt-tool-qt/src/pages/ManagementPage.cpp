// ManagementPage.cpp — 提示词管理页面实现

#include "ManagementPage.h"
#include "widgets/StatCard.h"
#include "core/IconLoader.h"
#include "core/BrandTokens.h"
#include "core/NavigationManager.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"

#include <QHeaderView>
#include <QHBoxLayout>
#include <QSplitter>
#include <QFrame>
#include <QTreeWidgetItem>
#include <QTableWidgetItem>
#include <QPushButton>
#include <QSpacerItem>
#include <QMap>
#include <QMenu>
#include <QAction>
#include <QMessageBox>
#include <QFileDialog>
#include <QClipboard>
#include <QApplication>
#include <QJsonDocument>
#include <QFile>
#include "core/PromptService.h"

// ============================================================
//  Helper functions
// ============================================================

namespace {
    QString typeToString(PromptType type)
    {
        switch (type) {
        case PromptType::Text:     return "文本";
        case PromptType::Image:    return "图片";
        case PromptType::Video:    return "视频";
        case PromptType::Audio:    return "音频";
        case PromptType::Software: return "软件";
        }
        return "文本";
    }

    QString statusToString(PromptStatus status)
    {
        switch (status) {
        case PromptStatus::Draft:   return "草稿";
        case PromptStatus::Active:  return "已发布";
        case PromptStatus::Archived:return "已归档";
        case PromptStatus::Pending: return "待检查";
        }
        return "草稿";
    }
}

// ============================================================
//  ManagementPage
// ============================================================

ManagementPage::ManagementPage(QWidget* parent)
    : BasePage("提示词管理", parent)
{
    buildUI();
    refreshData();

    // Refresh when prompts change
    connect(&AppContext::instance(), &AppContext::promptsChanged, this, [this]() { refreshData(); });
}

void ManagementPage::buildUI()
{
    // 标题行
    auto* header = createHeaderRow("集中管理所有提示词资产，支持分类、检索与安全检查");
    auto* newBtn = createPrimaryButton("新建提示词", "plus");
    auto* importBtn = createSecondaryButton("导入", "upload");
    header->addWidget(newBtn);
    header->addWidget(importBtn);
    contentLayout()->addLayout(header);

    // 顶部统计条
    buildStatsBar();

    // 操作栏
    buildActionBar();

    // 三栏主区
    buildMainArea();

    contentLayout()->addStretch();

    connect(newBtn, &QPushButton::clicked, this, &ManagementPage::onNewPrompt);
    connect(importBtn, &QPushButton::clicked, this, &ManagementPage::onImport);
}

void ManagementPage::buildStatsBar()
{
    auto* statsLayout = new QHBoxLayout;
    statsLayout->setSpacing(16);

    m_cardTotal = new StatCard("library", "提示词总数", "—", "", true);
    m_cardFavorited = new StatCard("star", "已收藏", "—", "", true);
    m_cardPending = new StatCard("alert-triangle", "待检查", "—", "", false);

    statsLayout->addWidget(m_cardTotal);
    statsLayout->addWidget(m_cardFavorited);
    statsLayout->addWidget(m_cardPending);

    contentLayout()->addLayout(statsLayout);
}

void ManagementPage::buildActionBar()
{
    auto* barLayout = new QHBoxLayout;
    barLayout->setSpacing(12);

    // 搜索框
    m_searchEdit = new QLineEdit;
    m_searchEdit->setObjectName("SearchInput");
    m_searchEdit->setPlaceholderText("搜索提示词名称、标签或内容...");
    m_searchEdit->addAction(IconLoader::load("search", 14, Brand::MutedForeground), QLineEdit::LeadingPosition);
    m_searchEdit->setMinimumHeight(36);
    m_searchEdit->setClearButtonEnabled(true);
    barLayout->addWidget(m_searchEdit, 1);

    // 类型筛选下拉
    m_typeFilter = new QComboBox;
    m_typeFilter->setObjectName("TypeFilter");
    m_typeFilter->setMinimumHeight(36);
    m_typeFilter->setMinimumWidth(160);
    m_typeFilter->addItem(IconLoader::load("filter", 14, Brand::MutedForeground), "全部类型");
    m_typeFilter->addItem("文本");
    m_typeFilter->addItem("图片");
    m_typeFilter->addItem("视频");
    m_typeFilter->addItem("音频");
    m_typeFilter->addItem("软件");
    barLayout->addWidget(m_typeFilter);

    contentLayout()->addLayout(barLayout);

    connect(m_searchEdit, &QLineEdit::textChanged, this, &ManagementPage::onSearchChanged);
}

void ManagementPage::buildMainArea()
{
    auto* splitter = new QSplitter(Qt::Horizontal);
    splitter->setHandleWidth(12);
    splitter->setChildrenCollapsible(false);
    splitter->setMinimumHeight(520);

    // 左侧分类树
    buildCategoryTree();
    splitter->addWidget(m_categoryTree);

    // 中间提示词列表
    buildPromptTable();
    splitter->addWidget(m_promptTable);

    // 右侧详情预览
    buildDetailPanel();
    splitter->addWidget(m_detailTagsContainer);

    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setStretchFactor(2, 0);
    splitter->setSizes({220, 600, 280});

    contentLayout()->addWidget(splitter, 1);
}

void ManagementPage::buildCategoryTree()
{
    m_categoryTree = new QTreeWidget;
    m_categoryTree->setObjectName("CategoryTree");
    m_categoryTree->setHeaderHidden(true);
    m_categoryTree->setMinimumWidth(200);
    m_categoryTree->setIndentation(16);
    m_categoryTree->setAnimated(true);
    m_categoryTree->setStyleSheet(QString(
        "QTreeWidget { background-color: %1; border: 1px solid %2; border-radius: 8px; "
        "padding: 8px; color: %3; font-size: 13px; }"
        "QTreeWidget::item { padding: 6px 4px; border-radius: 4px; }"
        "QTreeWidget::item:selected { background-color: rgba(129,140,248,0.15); color: %4; }"
        "QTreeWidget::branch { background: transparent; }")
        .arg(Brand::Card, Brand::Border, Brand::MutedForeground, Brand::PrimaryLight));

    m_categoryTree->setCurrentItem(nullptr);
    connect(m_categoryTree, &QTreeWidget::itemSelectionChanged,
            this, &ManagementPage::onCategoryChanged);
}

void ManagementPage::buildPromptTable()
{
    m_promptTable = new QTableWidget(0, 8);
    m_promptTable->setObjectName("PromptTable");
    m_promptTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_promptTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_promptTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_promptTable->setAlternatingRowColors(true);
    m_promptTable->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_promptTable->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_promptTable->verticalHeader()->setVisible(false);
    m_promptTable->setStyleSheet(QString(
        "QTableWidget { background-color: %1; border: 1px solid %2; border-radius: 8px; "
        "gridline-color: %2; color: %3; font-size: 13px; }"
        "QTableWidget::item { padding: 8px 6px; border: none; }"
        "QTableWidget::item:selected { background-color: rgba(129,140,248,0.18); color: %4; }"
        "QHeaderView::section { background-color: %5; color: %3; padding: 8px 6px; "
        "border: none; border-bottom: 1px solid %2; font-weight: 600; }")
        .arg(Brand::Card, Brand::Border, Brand::Foreground, Brand::PrimaryLight, Brand::Popover));

    QStringList headers = {"名称", "类型", "角色", "模型", "安全评分", "修改时间", "状态", "操作"};
    m_promptTable->setHorizontalHeaderLabels(headers);
    m_promptTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_promptTable->horizontalHeader()->setSectionResizeMode(7, QHeaderView::ResizeToContents);
    m_promptTable->horizontalHeader()->setHighlightSections(false);

    connect(m_promptTable, &QTableWidget::cellClicked,
            this, &ManagementPage::onPromptSelected);

    // 双击行 → 跳转到提示词详情页
    connect(m_promptTable, &QTableWidget::cellDoubleClicked, this, [](int, int) {
        NavigationManager::instance().navigateTo("page-prompt-detail");
    });

    // 右键上下文菜单
    m_promptTable->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_promptTable, &QTableWidget::customContextMenuRequested,
            this, &ManagementPage::onContextMenu);
}

void ManagementPage::populatePromptTable()
{
    auto& db = DatabaseManager::instance();

    // Fetch prompts (with search filter if applicable)
    QList<Prompt> prompts;
    if (m_searchText.isEmpty()) {
        prompts = db.allPrompts();
    } else {
        prompts = db.searchPrompts(m_searchText);
    }

    // Fetch roles for lookup
    QList<Role> roles = db.allRoles();
    QMap<QString, QString> roleMap;
    for (const auto& r : roles)
        roleMap[r.id] = r.name;

    m_promptTable->setRowCount(0);

    for (int i = 0; i < prompts.size(); ++i) {
        const auto& p = prompts[i];
        m_promptTable->insertRow(i);

        // Store prompt ID in the first column's user role
        auto* nameItem = new QTableWidgetItem(p.title.isEmpty() ? "未命名" : p.title);
        nameItem->setData(Qt::UserRole, p.id);
        m_promptTable->setItem(i, 0, nameItem);

        m_promptTable->setItem(i, 1, new QTableWidgetItem(typeToString(p.type)));

        QString roleName = roleMap.value(p.roleId, "—");
        m_promptTable->setItem(i, 2, new QTableWidgetItem(roleName));

        m_promptTable->setItem(i, 3, new QTableWidgetItem(p.modelId.isEmpty() ? "—" : p.modelId));

        // Security score with color
        QString scoreStr = (p.securityScore >= 0) ? QString::number(p.securityScore) : "—";
        auto* scoreItem = new QTableWidgetItem(scoreStr);
        scoreItem->setTextAlignment(Qt::AlignCenter);
        int score = p.securityScore;
        QString scoreColor = (score >= 90) ? "#22c55e" : (score >= 80) ? "#f59e0b" : "#ef4444";
        if (score >= 0)
            scoreItem->setForeground(QColor(scoreColor));
        else
            scoreItem->setForeground(QColor(Brand::MutedForeground));
        m_promptTable->setItem(i, 4, scoreItem);

        m_promptTable->setItem(i, 5, new QTableWidgetItem(
            p.updatedAt.isValid() ? p.updatedAt.toString("yyyy-MM-dd HH:mm") : "—"));

        // Status
        QString statusStr = statusToString(p.status);
        auto* statusItem = new QTableWidgetItem(statusStr);
        statusItem->setTextAlignment(Qt::AlignCenter);
        if (p.status == PromptStatus::Active) statusItem->setForeground(QColor("#22c55e"));
        else if (p.status == PromptStatus::Pending) statusItem->setForeground(QColor("#f59e0b"));
        else statusItem->setForeground(QColor("#71717a"));
        m_promptTable->setItem(i, 6, statusItem);

        // Action buttons
        m_promptTable->setCellWidget(i, 7, createRowActions(i));

        m_promptTable->setRowHeight(i, 44);
    }

    if (prompts.isEmpty()) {
        m_promptTable->insertRow(0);
        auto* emptyItem = new QTableWidgetItem("暂无提示词数据");
        emptyItem->setTextAlignment(Qt::AlignCenter);
        m_promptTable->setItem(0, 0, emptyItem);
        m_promptTable->setSpan(0, 0, 1, 8);
    }
}

QWidget* ManagementPage::createRowActions(int row)
{
    auto* widget = new QWidget;
    auto* layout = new QHBoxLayout(widget);
    layout->setContentsMargins(4, 0, 4, 0);
    layout->setSpacing(6);

    auto* editBtn = new QPushButton;
    editBtn->setObjectName("IconButton");
    editBtn->setIcon(IconLoader::load("pencil", 14, Brand::MutedForeground));
    editBtn->setFixedSize(28, 28);
    editBtn->setCursor(Qt::PointingHandCursor);
    editBtn->setToolTip("编辑");

    auto* testBtn = new QPushButton;
    testBtn->setObjectName("IconButton");
    testBtn->setIcon(IconLoader::load("play", 14, Brand::Primary));
    testBtn->setFixedSize(28, 28);
    testBtn->setCursor(Qt::PointingHandCursor);
    testBtn->setToolTip("测试");

    auto* deleteBtn = new QPushButton;
    deleteBtn->setObjectName("IconButton");
    deleteBtn->setIcon(IconLoader::load("trash-2", 14, "#ef4444"));
    deleteBtn->setFixedSize(28, 28);
    deleteBtn->setCursor(Qt::PointingHandCursor);
    deleteBtn->setToolTip("删除");

    layout->addWidget(editBtn);
    layout->addWidget(testBtn);
    layout->addWidget(deleteBtn);

    editBtn->setProperty("row", row);
    testBtn->setProperty("row", row);
    deleteBtn->setProperty("row", row);

    return widget;
}

void ManagementPage::buildDetailPanel()
{
    // 详情预览容器 (固定宽 280px)
    m_detailTagsContainer = new QWidget;
    m_detailTagsContainer->setFixedWidth(280);
    m_detailTagsContainer->setObjectName("DetailPanel");

    auto* outer = new QVBoxLayout(m_detailTagsContainer);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    QVBoxLayout* cardLayout = nullptr;
    QFrame* card = createCard(cardLayout);
    card->setStyleSheet(QString(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: 12px; }")
        .arg(Brand::Card, Brand::Border));
    outer->addWidget(card);

    // 头部: 标题 + 图标
    auto* headerLayout = new QHBoxLayout;
    headerLayout->setSpacing(8);
    auto* iconLbl = new QLabel;
    iconLbl->setPixmap(IconLoader::load("file-text", 18, Brand::Primary).pixmap(18, 18));
    auto* sectionTitle = new QLabel("基本信息");
    sectionTitle->setObjectName("SectionHeader");
    headerLayout->addWidget(iconLbl);
    headerLayout->addWidget(sectionTitle);
    headerLayout->addStretch();
    cardLayout->addLayout(headerLayout);

    // 名称
    m_detailName = new QLabel("选择提示词查看详情");
    m_detailName->setObjectName("H1Label");
    m_detailName->setWordWrap(true);
    cardLayout->addWidget(m_detailName);

    // 描述
    m_detailDesc = new QLabel("暂无描述");
    m_detailDesc->setObjectName("MutedLabel");
    m_detailDesc->setWordWrap(true);
    cardLayout->addWidget(m_detailDesc);

    // 分隔线
    auto* sep = new QFrame;
    sep->setFrameShape(QFrame::HLine);
    sep->setStyleSheet(QString("color: %1;").arg(Brand::Border));
    cardLayout->addWidget(sep);

    // 标签 pills
    auto* tagsTitle = new QLabel("标签");
    tagsTitle->setObjectName("SectionHeader");
    cardLayout->addWidget(tagsTitle);

    m_detailTagsLayout = new QVBoxLayout;
    m_detailTagsLayout->setSpacing(6);
    cardLayout->addLayout(m_detailTagsLayout);

    // 分隔线
    auto* sep2 = new QFrame;
    sep2->setFrameShape(QFrame::HLine);
    sep2->setStyleSheet(QString("color: %1;").arg(Brand::Border));
    cardLayout->addWidget(sep2);

    // 使用次数
    auto* usageLayout = new QHBoxLayout;
    usageLayout->setSpacing(8);
    auto* usageIcon = new QLabel;
    usageIcon->setPixmap(IconLoader::load("bar-chart-3", 14, Brand::MutedForeground).pixmap(14, 14));
    auto* usageLabel = new QLabel("使用次数");
    usageLabel->setObjectName("MutedLabel");
    m_detailUsage = new QLabel("—");
    m_detailUsage->setObjectName("MonoLabel");
    usageLayout->addWidget(usageIcon);
    usageLayout->addWidget(usageLabel);
    usageLayout->addStretch();
    usageLayout->addWidget(m_detailUsage);
    cardLayout->addLayout(usageLayout);

    // 创建时间
    auto* createdLayout = new QHBoxLayout;
    createdLayout->setSpacing(8);
    auto* createdIcon = new QLabel;
    createdIcon->setPixmap(IconLoader::load("clock", 14, Brand::MutedForeground).pixmap(14, 14));
    auto* createdLabel = new QLabel("创建时间");
    createdLabel->setObjectName("MutedLabel");
    m_detailCreated = new QLabel("—");
    m_detailCreated->setObjectName("MonoLabel");
    createdLayout->addWidget(createdIcon);
    createdLayout->addWidget(createdLabel);
    createdLayout->addStretch();
    createdLayout->addWidget(m_detailCreated);
    cardLayout->addLayout(createdLayout);

    outer->addStretch();
}

void ManagementPage::updateDetailPanel(int row)
{
    if (row < 0 || row >= m_promptTable->rowCount()) return;

    // Get prompt ID from the first column's user role
    auto* nameItem = m_promptTable->item(row, 0);
    if (!nameItem) return;
    QString promptId = nameItem->data(Qt::UserRole).toString();
    if (promptId.isEmpty()) return;

    Prompt p = DatabaseManager::instance().getPrompt(promptId);

    m_detailName->setText(p.title.isEmpty() ? "未命名" : p.title);
    m_detailDesc->setText(p.description.isEmpty() ? "暂无描述" : p.description);
    m_detailUsage->setText(QString("%1 次").arg(p.usageCount));
    m_detailCreated->setText(p.createdAt.isValid() ? p.createdAt.toString("yyyy-MM-dd HH:mm") : "—");

    // Clear old tag pills and add new ones
    QLayoutItem* child;
    while ((child = m_detailTagsLayout->takeAt(0)) != nullptr) {
        delete child->widget();
        delete child;
    }

    if (p.tags.isEmpty()) {
        auto* tagsRow = new QHBoxLayout;
        tagsRow->setSpacing(6);
        auto* noTagsLbl = new QLabel("暂无标签");
        noTagsLbl->setObjectName("MutedLabel");
        tagsRow->addWidget(noTagsLbl);
        tagsRow->addStretch();
        m_detailTagsLayout->addLayout(tagsRow);
    } else {
        auto* tagsRow = new QHBoxLayout;
        tagsRow->setSpacing(6);
        for (const auto& tag : p.tags) {
            tagsRow->addWidget(createTag(tag, "info"));
        }
        if (p.favorited)
            tagsRow->addWidget(createTag("已收藏", "warning"));
        tagsRow->addStretch();
        m_detailTagsLayout->addLayout(tagsRow);
    }
}

void ManagementPage::refreshData()
{
    auto& db = DatabaseManager::instance();

    // --- Stats bar ---
    int total = db.promptCount();
    int favCount = db.favoriteCount();
    QList<Prompt> allPrompts = db.allPrompts();
    int pendingCount = 0;
    for (const auto& p : allPrompts) {
        if (p.securityScore >= 0 && p.securityScore < 80)
            ++pendingCount;
    }

    m_cardTotal->setValue(QString::number(total));
    m_cardFavorited->setValue(QString::number(favCount));
    m_cardPending->setValue(QString::number(pendingCount));

    // --- Category tree ---
    m_categoryTree->clear();

    auto* root = new QTreeWidgetItem(m_categoryTree, {QString("全部提示词 (%1)").arg(total)});
    root->setIcon(0, IconLoader::load("layers", 14, Brand::Primary));
    root->setExpanded(true);

    // By type
    auto* byType = new QTreeWidgetItem(root, {"按类型"});
    byType->setIcon(0, IconLoader::load("folder", 14, Brand::MutedForeground));
    byType->setExpanded(true);

    QMap<PromptType, int> typeCounts;
    for (const auto& p : allPrompts)
        typeCounts[p.type] += 1;
    const QList<QPair<PromptType, QString>> typeNames = {
        {PromptType::Text,     "文本"},
        {PromptType::Image,    "图片"},
        {PromptType::Video,    "视频"},
        {PromptType::Audio,    "音频"},
        {PromptType::Software, "软件"},
    };
    for (const auto& tn : typeNames) {
        new QTreeWidgetItem(byType, {QString("%1 (%2)").arg(tn.second).arg(typeCounts.value(tn.first, 0))});
    }

    // By role
    auto* byRole = new QTreeWidgetItem(root, {"按角色"});
    byRole->setIcon(0, IconLoader::load("folder", 14, Brand::MutedForeground));
    byRole->setExpanded(true);

    QList<Role> roles = db.allRoles();
    QMap<QString, int> roleCounts;
    for (const auto& p : allPrompts)
        roleCounts[p.roleId] += 1;
    for (const auto& r : roles) {
        new QTreeWidgetItem(byRole, {QString("%1 (%2)").arg(r.name).arg(roleCounts.value(r.id, 0))});
    }

    // By tag/status
    auto* byTag = new QTreeWidgetItem(root, {"按状态"});
    byTag->setIcon(0, IconLoader::load("tag", 14, Brand::MutedForeground));
    byTag->setExpanded(true);

    int activeCount = 0, draftCount = 0, archivedCount = 0, pendingStatusCount = 0;
    for (const auto& p : allPrompts) {
        switch (p.status) {
        case PromptStatus::Active:   ++activeCount; break;
        case PromptStatus::Draft:    ++draftCount; break;
        case PromptStatus::Archived: ++archivedCount; break;
        case PromptStatus::Pending:  ++pendingStatusCount; break;
        }
    }

    auto* tagFav = new QTreeWidgetItem(byTag, {QString("已收藏 (%1)").arg(favCount)});
    tagFav->setIcon(0, IconLoader::load("star", 14, "#f59e0b"));
    auto* tagPending = new QTreeWidgetItem(byTag, {QString("待检查 (%1)").arg(pendingCount)});
    tagPending->setIcon(0, IconLoader::load("alert-triangle", 14, "#ef4444"));
    new QTreeWidgetItem(byTag, {QString("已发布 (%1)").arg(activeCount)});
    new QTreeWidgetItem(byTag, {QString("草稿 (%1)").arg(draftCount)});
    new QTreeWidgetItem(byTag, {QString("已归档 (%1)").arg(archivedCount)});

    m_categoryTree->setCurrentItem(root);

    // --- Prompt table ---
    populatePromptTable();
}

void ManagementPage::onCategoryChanged()
{
    // 分类切换时高亮 (选中样式由 QSS 处理)
    auto* current = m_categoryTree->currentItem();
    if (current) {
        m_categoryTree->setCurrentItem(current);
    }
}

void ManagementPage::onPromptSelected(int row, int /*column*/)
{
    updateDetailPanel(row);
}

void ManagementPage::onSearchChanged(const QString& text)
{
    m_searchText = text.trimmed();
    populatePromptTable();
}

void ManagementPage::onNewPrompt()
{
    // 跳转到主工作台创建新提示词
    NavigationManager::instance().navigateTo("page-workspace");
}

void ManagementPage::onImport()
{
    // 跳转到导出中心（导入/导出统一入口）
    NavigationManager::instance().navigateTo("page-export-center");
}

void ManagementPage::onContextMenu(const QPoint& pos)
{
    QModelIndex index = m_promptTable->indexAt(pos);
    if (!index.isValid()) return;
    int row = index.row();
    m_promptTable->selectRow(row);

    auto* nameItem = m_promptTable->item(row, 0);
    if (!nameItem) return;
    QString promptId = nameItem->data(Qt::UserRole).toString();
    if (promptId.isEmpty()) return;

    Prompt p = DatabaseManager::instance().getPrompt(promptId);

    QMenu menu(this);
    menu.setStyleSheet(QString(
        "QMenu { background-color: %1; border: 1px solid %2; border-radius: 8px; padding: 4px; }"
        "QMenu::item { padding: 8px 24px; border-radius: 4px; color: %3; }"
        "QMenu::item:selected { background-color: rgba(129,140,248,0.15); }"
        "QMenu::separator { height: 1px; background: %2; margin: 4px 8px; }")
        .arg(Brand::Popover, Brand::Border, Brand::Foreground));

    auto* editAct = menu.addAction(IconLoader::load("pencil", 14, Brand::MutedForeground), QStringLiteral("编辑"));
    auto* dupAct  = menu.addAction(IconLoader::load("copy", 14, Brand::MutedForeground), QStringLiteral("复制"));
    menu.addSeparator();
    auto* favAct  = menu.addAction(IconLoader::load("star", 14, "#f59e0b"),
                                   p.favorited ? QStringLiteral("取消收藏") : QStringLiteral("收藏"));
    auto* testAct = menu.addAction(IconLoader::load("play", 14, Brand::Primary), QStringLiteral("测试"));
    menu.addSeparator();
    auto* exportAct = menu.addAction(IconLoader::load("download", 14, Brand::MutedForeground), QStringLiteral("导出"));
    auto* delAct  = menu.addAction(IconLoader::load("trash-2", 14, "#ef4444"), QStringLiteral("删除"));

    editAct->setData(promptId);
    dupAct->setData(promptId);
    favAct->setData(promptId);
    testAct->setData(promptId);
    exportAct->setData(promptId);
    delAct->setData(promptId);

    connect(editAct, &QAction::triggered, this, &ManagementPage::onCtxEdit);
    connect(dupAct, &QAction::triggered, this, &ManagementPage::onCtxDuplicate);
    connect(favAct, &QAction::triggered, this, &ManagementPage::onCtxToggleFavorite);
    connect(testAct, &QAction::triggered, this, &ManagementPage::onCtxTest);
    connect(exportAct, &QAction::triggered, this, &ManagementPage::onCtxExport);
    connect(delAct, &QAction::triggered, this, &ManagementPage::onCtxDelete);

    menu.exec(m_promptTable->viewport()->mapToGlobal(pos));
}

void ManagementPage::onCtxEdit()
{
    auto* act = qobject_cast<QAction*>(sender());
    if (!act) return;
    AppContext::instance().setCurrentPromptId(act->data().toString());
    NavigationManager::instance().navigateTo("page-prompt-detail");
}

void ManagementPage::onCtxDuplicate()
{
    auto* act = qobject_cast<QAction*>(sender());
    if (!act) return;
    PromptService::instance().duplicatePrompt(act->data().toString());
    refreshData();
}

void ManagementPage::onCtxDelete()
{
    auto* act = qobject_cast<QAction*>(sender());
    if (!act) return;
    auto ret = QMessageBox::question(this, QStringLiteral("确认删除"),
        QStringLiteral("确定要删除此提示词吗？\n删除后可在回收站恢复。"),
        QMessageBox::Yes | QMessageBox::No);
    if (ret == QMessageBox::Yes) {
        DatabaseManager::instance().softDeletePrompt(act->data().toString());
        refreshData();
    }
}

void ManagementPage::onCtxToggleFavorite()
{
    auto* act = qobject_cast<QAction*>(sender());
    if (!act) return;
    QString id = act->data().toString();
    Prompt p = DatabaseManager::instance().getPrompt(id);
    PromptService::instance().setFavorited(id, !p.favorited);
    refreshData();
}

void ManagementPage::onCtxExport()
{
    auto* act = qobject_cast<QAction*>(sender());
    if (!act) return;
    Prompt p = DatabaseManager::instance().getPrompt(act->data().toString());

    QString path = QFileDialog::getSaveFileName(this, QStringLiteral("导出提示词"),
        p.title + ".json", "JSON (*.json);;Markdown (*.md);;Text (*.txt)");
    if (path.isEmpty()) return;

    QString content;
    if (path.endsWith(".json")) {
        content = QString::fromUtf8(QJsonDocument(p.toJson()).toJson(QJsonDocument::Indented));
    } else if (path.endsWith(".md")) {
        content = QString("# %1\n\n%2\n").arg(p.title, p.content);
    } else {
        content = p.content;
    }

    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        f.write(content.toUtf8());
        f.close();
    }
}

void ManagementPage::onCtxTest()
{
    auto* act = qobject_cast<QAction*>(sender());
    if (!act) return;
    AppContext::instance().setCurrentPromptId(act->data().toString());
    NavigationManager::instance().navigateTo("page-playground");
}
