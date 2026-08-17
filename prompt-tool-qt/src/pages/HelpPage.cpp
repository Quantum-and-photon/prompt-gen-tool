// HelpPage.cpp — 帮助中心实现

#include "HelpPage.h"
#include "core/NavigationManager.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QFrame>
#include <QPushButton>
#include <QGroupBox>
#include <QHeaderView>
#include <QTableWidgetItem>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QCoreApplication>

// ============================================================
//  HelpPage — 帮助中心
// ============================================================

HelpPage::HelpPage(QWidget* parent)
    : BasePage("帮助中心", parent)
    , m_searchEdit(nullptr)
    , m_categoryList(nullptr)
    , m_shortcutsTable(nullptr)
{
    buildUI();
}

void HelpPage::buildUI()
{
    buildTopBar(contentLayout());
    buildMainArea(contentLayout());
    buildBottomBar(contentLayout());
    contentLayout()->addStretch();
}

// ------------------------------------------------------------
//  顶部：标题 + 搜索
// ------------------------------------------------------------

void HelpPage::buildTopBar(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(12);

    auto* titleLbl = new QLabel("帮助中心");
    titleLbl->setObjectName("H1Label");
    bar->addWidget(titleLbl);
    bar->addStretch();

    m_searchEdit = new QLineEdit;
    m_searchEdit->setObjectName("SearchInput");
    m_searchEdit->setPlaceholderText("搜索帮助文档...");
    m_searchEdit->addAction(IconLoader::load("search", 14, Brand::MutedForeground),
                             QLineEdit::LeadingPosition);
    m_searchEdit->setMinimumHeight(36);
    m_searchEdit->setMinimumWidth(280);
    m_searchEdit->setClearButtonEnabled(true);
    bar->addWidget(m_searchEdit);

    parent->addLayout(bar);

    connect(m_searchEdit, &QLineEdit::textChanged, this, &HelpPage::onSearchChanged);
}

// ------------------------------------------------------------
//  主区：左分类导航 + 右内容区
// ------------------------------------------------------------

void HelpPage::buildMainArea(QVBoxLayout* parent)
{
    auto* mainLayout = new QHBoxLayout;
    mainLayout->setSpacing(16);
    mainLayout->setContentsMargins(0, 0, 0, 0);

    buildCategoryNav();
    mainLayout->addWidget(m_categoryList);

    // 右侧内容容器
    auto* rightWidget = new QWidget;
    auto* rightLayout = new QVBoxLayout(rightWidget);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(16);

    buildQuickStartCard(rightLayout);
    buildGuideCard(rightLayout);
    buildFaqCard(rightLayout);
    buildShortcutsCard(rightLayout);

    // ---- 关于卡片（内联，无需额外头文件声明） ----
    {
        QVBoxLayout* cardLayout;
        auto* card = createCard(cardLayout);
        rightLayout->addWidget(card);

        auto* title = new QLabel("关于");
        title->setObjectName("SectionHeader");
        cardLayout->addWidget(title);

        auto* appName = new QLabel("PromptGenTool");
        appName->setObjectName("CardTitle");
        cardLayout->addWidget(appName);

        auto* descLabel = new QLabel(
            QStringLiteral("PromptGenTool 是一款专业的 AI 提示词管理与优化工具，"
            "支持提示词全生命周期管理、多模型测试、安全检查与数据分析。\n\n"
            "版本：%1\n"
            "技术栈：Qt 6 / C++ 17 / SQLite").arg(
                QCoreApplication::applicationVersion().isEmpty()
                    ? QStringLiteral("1.0.0")
                    : QCoreApplication::applicationVersion()));
        descLabel->setObjectName("MutedLabel");
        descLabel->setWordWrap(true);
        cardLayout->addWidget(descLabel);

        // 快捷导航链接
        auto* linksTitle = new QLabel("快速导航");
        linksTitle->setObjectName("SectionHeader");
        cardLayout->addWidget(linksTitle);

        auto* linksLabel = new QLabel(
            "<a href='page-dashboard' style='color:#818cf8; text-decoration:none;'>仪表盘</a>"
            "&nbsp;&nbsp;|&nbsp;&nbsp;"
            "<a href='page-management' style='color:#818cf8; text-decoration:none;'>提示词管理</a>"
            "&nbsp;&nbsp;|&nbsp;&nbsp;"
            "<a href='page-workspace' style='color:#818cf8; text-decoration:none;'>主工作台</a>"
            "&nbsp;&nbsp;|&nbsp;&nbsp;"
            "<a href='page-security' style='color:#818cf8; text-decoration:none;'>安全检查</a>"
            "&nbsp;&nbsp;|&nbsp;&nbsp;"
            "<a href='page-analytics' style='color:#818cf8; text-decoration:none;'>数据分析</a>"
            "&nbsp;&nbsp;|&nbsp;&nbsp;"
            "<a href='page-settings' style='color:#818cf8; text-decoration:none;'>设置</a>"
            "&nbsp;&nbsp;|&nbsp;&nbsp;"
            "<a href='page-api-logs' style='color:#818cf8; text-decoration:none;'>API 日志</a>"
            "&nbsp;&nbsp;|&nbsp;&nbsp;"
            "<a href='page-notifications' style='color:#818cf8; text-decoration:none;'>通知中心</a>");
        linksLabel->setTextInteractionFlags(Qt::TextBrowserInteraction);
        linksLabel->setObjectName("MutedLabel");
        linksLabel->setWordWrap(true);
        connect(linksLabel, &QLabel::linkActivated, [](const QString& link) {
            NavigationManager::instance().navigateTo(link);
        });
        cardLayout->addWidget(linksLabel);
    }

    mainLayout->addWidget(rightWidget, 1);
    parent->addLayout(mainLayout, 1);
}

// ------------------------------------------------------------
//  左侧分类导航（固定宽 200px）
// ------------------------------------------------------------

void HelpPage::buildCategoryNav()
{
    m_categoryList = new QListWidget;
    m_categoryList->setObjectName("CategoryList");
    m_categoryList->setFixedWidth(200);
    m_categoryList->setIconSize(QSize(16, 16));
    m_categoryList->setStyleSheet(QString(
        "QListWidget { background-color: %1; border: 1px solid %2; border-radius: 8px; "
        "padding: 8px; color: %3; font-size: 13px; }"
        "QListWidget::item { padding: 10px 8px; border-radius: 4px; }"
        "QListWidget::item:selected { background-color: rgba(129,140,248,0.15); color: %4; }")
        .arg(Brand::Card, Brand::Border, Brand::Foreground, Brand::PrimaryLight));

    struct Cat { QString name; QString icon; };
    const QList<Cat> cats = {
        {"快速入门", "rocket"},
        {"功能指南", "book-open"},
        {"常见问题", "help-circle"},
        {"快捷键",   "keyboard"},
        {"更新日志", "file-text"},
        {"关于",     "info"},
    };
    for (const auto& c : cats)
        m_categoryList->addItem(
            new QListWidgetItem(IconLoader::load(c.icon, 16, Brand::Primary), c.name));

    m_categoryList->setCurrentRow(0);

    connect(m_categoryList, &QListWidget::currentRowChanged,
            this, &HelpPage::onCategoryChanged);
}

// ------------------------------------------------------------
//  快速入门卡片：3 步引导
// ------------------------------------------------------------

void HelpPage::buildQuickStartCard(QVBoxLayout* parent)
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    parent->addWidget(card);

    auto* title = new QLabel("快速入门");
    title->setObjectName("SectionHeader");
    cardLayout->addWidget(title);

    auto* desc = new QLabel("三步即可开始使用 PromptGenTool");
    desc->setObjectName("MutedLabel");
    cardLayout->addWidget(desc);

    struct Step { QString icon; QString title; QString desc; };
    const QList<Step> steps = {
        {"download", "下载安装",
         "从官网下载 PromptGenTool 安装包，双击运行即可完成安装，无需额外依赖。"},
        {"plus",     "创建首个提示词",
         "点击「新建提示词」，填写名称、选择分类，编辑提示词内容并保存。"},
        {"play",     "测试与导出",
         "在测试场实时验证提示词效果，确认后可导出为模板复用。"},
    };

    auto* stepsLayout = new QHBoxLayout;
    stepsLayout->setSpacing(16);
    for (const auto& s : steps)
        stepsLayout->addWidget(createStepWidget(s.icon, s.title, s.desc), 1);
    cardLayout->addLayout(stepsLayout);
}

QWidget* HelpPage::createStepWidget(const QString& icon, const QString& title,
                                     const QString& desc)
{
    auto* frame = new QFrame;
    frame->setObjectName("Card");
    auto* layout = new QVBoxLayout(frame);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(10);

    auto* iconBox = new QLabel;
    iconBox->setPixmap(IconLoader::load(icon, 22, Brand::Primary).pixmap(22, 22));
    iconBox->setFixedSize(44, 44);
    iconBox->setAlignment(Qt::AlignCenter);
    iconBox->setStyleSheet(
        "background-color: rgba(129,140,248,0.12); border-radius: 10px;");
    layout->addWidget(iconBox);

    auto* titleLabel = new QLabel(title);
    titleLabel->setObjectName("SectionHeader");
    layout->addWidget(titleLabel);

    auto* descLabel = new QLabel(desc);
    descLabel->setObjectName("MutedLabel");
    descLabel->setWordWrap(true);
    layout->addWidget(descLabel, 1);

    return frame;
}

// ------------------------------------------------------------
//  功能指南卡片：带导航链接的可点击列表
// ------------------------------------------------------------

void HelpPage::buildGuideCard(QVBoxLayout* parent)
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    parent->addWidget(card);

    auto* title = new QLabel("功能指南");
    title->setObjectName("SectionHeader");
    cardLayout->addWidget(title);

    auto* list = new QListWidget;
    list->setObjectName("GuideList");
    list->setStyleSheet(QString(
        "QListWidget { background-color: transparent; border: none; color: %1; "
        "font-size: 13px; }"
        "QListWidget::item { padding: 10px 6px; border-bottom: 1px solid %2; }"
        "QListWidget::item:hover { background-color: rgba(129,140,248,0.08); }")
        .arg(Brand::Foreground, Brand::Border));

    // 每条指南关联一个导航页面 ID
    struct Guide { QString text; QString pageId; };
    const QList<Guide> guides = {
        {"提示词管理：新建、编辑、分类与检索",   "page-management"},
        {"角色配置：系统提示词与推荐参数设定",   "page-workspace"},
        {"标签系统：分类管理与关联提示词",       "page-tags"},
        {"测试场：实时调用与多模型对比",         "page-playground"},
        {"安全检查：风险扫描与安全评分",         "page-security"},
        {"数据分析：用量统计与生成趋势",         "page-analytics"},
    };

    for (const auto& g : guides) {
        auto* item = new QListWidgetItem(
            IconLoader::load("chevron-right", 14, Brand::MutedForeground), g.text);
        item->setData(Qt::UserRole, g.pageId);
        list->addItem(item);
    }

    // 点击指南项时导航到对应页面
    connect(list, &QListWidget::itemClicked, [](QListWidgetItem* item) {
        QString pageId = item->data(Qt::UserRole).toString();
        if (!pageId.isEmpty())
            NavigationManager::instance().navigateTo(pageId);
    });

    cardLayout->addWidget(list);
}

// ------------------------------------------------------------
//  常见问题卡片：QGroupBox 模拟展开/折叠
// ------------------------------------------------------------

void HelpPage::buildFaqCard(QVBoxLayout* parent)
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    parent->addWidget(card);

    auto* title = new QLabel("常见问题");
    title->setObjectName("SectionHeader");
    cardLayout->addWidget(title);

    struct Faq { QString q; QString a; };
    const QList<Faq> faqs = {
        {"如何新建提示词？",
         "在「提示词管理」页点击右上角「新建提示词」按钮，填写名称、类型与内容后保存即可。"},
        {"提示词支持哪些变量？",
         "支持 {{变量名}} 形式的占位符，可在「格式模板编辑」中定义变量类型与默认值。"},
        {"如何配置模型 API？",
         "进入「设置」→「模型配置」，填入 API Key 与接口地址，保存后即可在测试场调用。"},
        {"安全评分如何计算？",
         "系统对提示词进行注入风险、敏感信息、越狱等维度的扫描，综合得出 0-100 的安全评分。"},
        {"数据是否本地存储？",
         "默认所有提示词与历史记录均存储在本地数据库，可在设置中开启云端同步。"},
    };

    for (const auto& f : faqs) {
        auto* box = new QGroupBox(f.q);
        box->setObjectName("FaqGroup");
        box->setCheckable(true);
        box->setChecked(true);
        box->setStyleSheet(QString(
            "QGroupBox { background-color: %1; border: 1px solid %2; border-radius: 8px; "
            "margin-top: 10px; padding: 12px 12px 12px 12px; color: %3; font-weight: 600; }"
            "QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 6px; }"
            "QGroupBox::indicator { width: 14px; height: 14px; }")
            .arg(Brand::Popover, Brand::Border, Brand::Foreground));

        auto* answer = new QLabel(f.a);
        answer->setObjectName("MutedLabel");
        answer->setWordWrap(true);

        auto* boxLayout = new QVBoxLayout(box);
        boxLayout->setContentsMargins(4, 8, 4, 4);
        boxLayout->addWidget(answer);

        // 折叠/展开：取消勾选时隐藏答案
        QObject::connect(box, &QGroupBox::toggled, answer, &QWidget::setVisible);

        cardLayout->addWidget(box);
    }
}

// ------------------------------------------------------------
//  快捷键表格：8 行
// ------------------------------------------------------------

void HelpPage::buildShortcutsCard(QVBoxLayout* parent)
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    parent->addWidget(card);

    auto* title = new QLabel("快捷键");
    title->setObjectName("SectionHeader");
    cardLayout->addWidget(title);

    m_shortcutsTable = new QTableWidget(8, 2);
    m_shortcutsTable->setObjectName("ShortcutsTable");
    m_shortcutsTable->setHorizontalHeaderLabels({"快捷键", "功能"});
    m_shortcutsTable->verticalHeader()->setVisible(false);
    m_shortcutsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_shortcutsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_shortcutsTable->setAlternatingRowColors(true);
    m_shortcutsTable->setStyleSheet(QString(
        "QTableWidget { background-color: %1; border: 1px solid %2; border-radius: 8px; "
        "gridline-color: %2; color: %3; font-size: 13px; }"
        "QTableWidget::item { padding: 8px 10px; border: none; }"
        "QTableWidget::item:selected { background-color: rgba(129,140,248,0.18); }"
        "QHeaderView::section { background-color: %4; color: %3; padding: 8px 10px; "
        "border: none; border-bottom: 1px solid %2; font-weight: 600; }")
        .arg(Brand::Card, Brand::Border, Brand::Foreground, Brand::Popover));
    m_shortcutsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_shortcutsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_shortcutsTable->horizontalHeader()->setHighlightSections(false);

    struct Shortcut { QString key; QString func; };
    const QList<Shortcut> rows = {
        {"Ctrl + N",      "新建提示词"},
        {"Ctrl + S",      "保存当前内容"},
        {"Ctrl + F",      "搜索提示词"},
        {"Ctrl + E",      "编辑选中项"},
        {"Ctrl + D",      "删除选中项"},
        {"Ctrl + Enter",  "运行测试"},
        {"F5",            "刷新数据"},
        {"Ctrl + /",      "显示快捷键面板"},
    };

    for (int i = 0; i < rows.size(); ++i) {
        auto* keyItem = new QTableWidgetItem(rows[i].key);
        keyItem->setTextAlignment(Qt::AlignCenter);
        keyItem->setForeground(QColor(Brand::PrimaryLight));
        QFont monoFont;
        monoFont.setFamilies(Brand::FontMono.split(',', Qt::SkipEmptyParts));
        monoFont.setStyleHint(QFont::Monospace);
        keyItem->setFont(monoFont);
        m_shortcutsTable->setItem(i, 0, keyItem);

        m_shortcutsTable->setItem(i, 1, new QTableWidgetItem(rows[i].func));
    }

    m_shortcutsTable->resizeColumnsToContents();
    m_shortcutsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    for (int i = 0; i < m_shortcutsTable->rowCount(); ++i)
        m_shortcutsTable->setRowHeight(i, 40);

    cardLayout->addWidget(m_shortcutsTable);
}

// ------------------------------------------------------------
//  底部：反馈 + 查看文档
// ------------------------------------------------------------

void HelpPage::buildBottomBar(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(12);

    auto* feedbackBtn = createSecondaryButton("提交反馈", "message-square");
    feedbackBtn->setMinimumHeight(38);

    auto* docsBtn = createSecondaryButton("查看完整文档", "book-open");
    docsBtn->setMinimumHeight(38);

    bar->addStretch();
    bar->addWidget(feedbackBtn);
    bar->addWidget(docsBtn);
    parent->addLayout(bar);

    connect(feedbackBtn, &QPushButton::clicked, this, &HelpPage::onFeedback);
    connect(docsBtn, &QPushButton::clicked, this, &HelpPage::onViewDocs);
}

// ------------------------------------------------------------
//  槽函数实现
// ------------------------------------------------------------

void HelpPage::onSearchChanged(const QString& text)
{
    // 搜索过滤：在 FAQ 的 QGroupBox 中匹配标题或答案文本
    auto groupBoxes = findChildren<QGroupBox*>();
    for (auto* box : groupBoxes) {
        if (text.isEmpty()) {
            box->setVisible(true);
        } else {
            bool match = box->title().contains(text, Qt::CaseInsensitive);
            if (!match) {
                // 检查答案文本
                for (auto* label : box->findChildren<QLabel*>()) {
                    if (label->text().contains(text, Qt::CaseInsensitive)) {
                        match = true;
                        break;
                    }
                }
            }
            box->setVisible(match);
        }
    }
}

void HelpPage::onCategoryChanged(int row)
{
    Q_UNUSED(row)
    // 分类导航为视觉辅助；所有内容均在一个滚动视图中展示
}

void HelpPage::onFeedback()
{
    // 导航到通知中心页面提交反馈
    NavigationManager::instance().navigateTo("page-notifications");
}

void HelpPage::onViewDocs()
{
    // 显示文档提示信息
    QMessageBox::information(this,
        QStringLiteral("完整文档"),
        QStringLiteral(
            "PromptGenTool 完整文档包含以下内容：\n\n"
            "1. 快速入门指南 — 安装与首次使用\n"
            "2. 功能指南 — 各模块详细说明\n"
            "3. 常见问题 — 使用中的疑难解答\n"
            "4. 快捷键 — 提高操作效率\n\n"
            "您也可以通过左侧导航栏或「关于」卡片中的"
            "快速导航链接访问各功能页面。"));
}
