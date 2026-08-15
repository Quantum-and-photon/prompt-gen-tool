// SearchPage.cpp — 搜索页面实现

#include "SearchPage.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/AppContext.h"
#include "core/SearchService.h"
#include "core/DatabaseManager.h"
#include "core/NavigationManager.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QButtonGroup>
#include <QHeaderView>
#include <QTableWidgetItem>
#include <QListWidgetItem>
#include <QTimer>
#include <QElapsedTimer>
#include <algorithm>

namespace {
// 将顶部类型筛选芯片映射为 SearchService 的搜索范围
// (保持原有 5 个芯片 UI 不变：全部 / 提示词 / 笔记 / 模板 / 历史)
QString scopeForType(int id)
{
    switch (id) {
    case 1:  return QStringLiteral("title");
    case 2:  return QStringLiteral("content");
    case 3:  return QStringLiteral("tags");
    case 4:  return QStringLiteral("all");
    default: return QStringLiteral("all");
    }
}
} // namespace

SearchPage::SearchPage(QWidget* parent)
    : BasePage("搜索", parent)
{
    buildUI();
}

void SearchPage::setSearchText(const QString& text)
{
    if (text.trimmed().isEmpty())
        return;
    m_searchEdit->setText(text);
    m_keyword = text.trimmed();
    populateResults();
}

void SearchPage::buildUI()
{
    buildSearchBar(contentLayout());
    buildFilterBar(contentLayout());
    buildMainArea(contentLayout());
    contentLayout()->addStretch();
}

void SearchPage::buildSearchBar(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(12);
    bar->addStretch(1);

    m_searchEdit = new QLineEdit;
    m_searchEdit->setObjectName("SearchInput");
    m_searchEdit->setPlaceholderText("搜索提示词、笔记、模板...");
    m_searchEdit->addAction(IconLoader::load("search", 16, Brand::MutedForeground),
                            QLineEdit::LeadingPosition);
    m_searchEdit->setMinimumHeight(44);
    m_searchEdit->setMinimumWidth(520);
    m_searchEdit->setClearButtonEnabled(true);
    bar->addWidget(m_searchEdit, 4);

    m_searchBtn = createPrimaryButton("搜索", "search");
    m_searchBtn->setMinimumHeight(44);
    bar->addWidget(m_searchBtn, 0);

    bar->addStretch(1);
    parent->addLayout(bar);

    connect(m_searchBtn, &QPushButton::clicked, this, &SearchPage::onSearch);

    // 输入防抖：文本变化后延迟触发搜索
    auto* debounce = new QTimer(this);
    debounce->setSingleShot(true);
    debounce->setInterval(300);
    connect(debounce, &QTimer::timeout, this, &SearchPage::onSearch);
    connect(m_searchEdit, &QLineEdit::textChanged, this, [debounce]() { debounce->start(); });
    connect(m_searchEdit, &QLineEdit::returnPressed, this, &SearchPage::onSearch);
}

void SearchPage::buildFilterBar(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(12);

    // 类型筛选按钮组 (5 个)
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

    m_typeGroup = new QButtonGroup(this);
    m_typeGroup->setExclusive(true);
    const QStringList types = {"全部", "提示词", "笔记", "模板", "历史"};
    for (int i = 0; i < types.size(); ++i) {
        auto* btn = new QPushButton(types[i]);
        btn->setObjectName("FilterChip");
        btn->setCheckable(true);
        btn->setCursor(Qt::PointingHandCursor);
        if (i == 0) btn->setChecked(true);
        m_typeGroup->addButton(btn, i);
        chipLayout->addWidget(btn);
    }
    bar->addWidget(chipWrap);

    bar->addStretch();

    // 时间范围下拉
    m_timeCombo = new QComboBox;
    m_timeCombo->setObjectName("TypeFilter");
    m_timeCombo->setMinimumHeight(32);
    m_timeCombo->addItem(IconLoader::load("clock", 14, Brand::MutedForeground), "全部时间");
    m_timeCombo->addItem("今天");
    m_timeCombo->addItem("最近一周");
    m_timeCombo->addItem("最近一月");
    m_timeCombo->addItem("最近一年");
    bar->addWidget(m_timeCombo);

    // 模型筛选下拉
    m_modelCombo = new QComboBox;
    m_modelCombo->setObjectName("TypeFilter");
    m_modelCombo->setMinimumHeight(32);
    m_modelCombo->addItem(IconLoader::load("cpu", 14, Brand::MutedForeground), "全部模型");
    m_modelCombo->addItem("GPT-4");
    m_modelCombo->addItem("Claude-3");
    m_modelCombo->addItem("GLM-4");
    m_modelCombo->addItem("Qwen");
    bar->addWidget(m_modelCombo);

    parent->addLayout(bar);

    connect(m_typeGroup, &QButtonGroup::idClicked, this, &SearchPage::onTypeFilterClicked);
}

void SearchPage::buildMainArea(QVBoxLayout* parent)
{
    auto* mainLayout = new QHBoxLayout;
    mainLayout->setSpacing(16);

    // 左侧: 结果表格 + 统计
    auto* leftLayout = new QVBoxLayout;
    leftLayout->setSpacing(12);
    buildResultTable(leftLayout);
    buildStatsBar(leftLayout);
    mainLayout->addLayout(leftLayout, 1);

    // 右侧: 热门搜索卡片
    buildHotSearchCard(mainLayout);

    parent->addLayout(mainLayout, 1);
}

void SearchPage::buildResultTable(QVBoxLayout* parent)
{
    auto* titleRow = new QHBoxLayout;
    titleRow->setSpacing(8);
    auto* titleIcon = new QLabel;
    titleIcon->setPixmap(IconLoader::load("list", 16, Brand::Primary).pixmap(16, 16));
    auto* title = new QLabel("搜索结果");
    title->setObjectName("SectionHeader");
    titleRow->addWidget(titleIcon);
    titleRow->addWidget(title);
    titleRow->addStretch();
    parent->addLayout(titleRow);

    m_resultTable = new QTableWidget(0, 5);
    m_resultTable->setObjectName("ResultTable");
    m_resultTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_resultTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_resultTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_resultTable->setAlternatingRowColors(true);
    m_resultTable->verticalHeader()->setVisible(false);
    m_resultTable->setStyleSheet(QStringLiteral(
        "QTableWidget { background-color: %1; border: 1px solid %2; border-radius: 8px; "
        "gridline-color: %2; color: %3; font-size: 13px; }"
        "QTableWidget::item { padding: 8px 6px; border: none; }"
        "QTableWidget::item:selected { background-color: rgba(129,140,248,0.18); color: %4; }"
        "QHeaderView::section { background-color: %5; color: %3; padding: 8px 6px; "
        "border: none; border-bottom: 1px solid %2; font-weight: 600; }")
        .arg(Brand::Card, Brand::Border, Brand::Foreground, Brand::PrimaryLight, Brand::Popover));

    const QStringList headers = {"名称", "类型", "匹配片段", "相关度", "修改时间"};
    m_resultTable->setHorizontalHeaderLabels(headers);
    m_resultTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_resultTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_resultTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_resultTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_resultTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_resultTable->horizontalHeader()->setHighlightSections(false);

    parent->addWidget(m_resultTable, 1);

    connect(m_resultTable, &QTableWidget::cellClicked, this, &SearchPage::onResultSelected);

    // 初始占位提示
    if (m_statsLabel)
        m_statsLabel->setText("请输入关键词开始搜索");
}

void SearchPage::populateResults()
{
    // 清空旧内容
    m_resultTable->setRowCount(0);
    m_resultTable->clearContents();

    const QString query = m_searchEdit ? m_searchEdit->text().trimmed() : QString();
    m_keyword = query;

    // 当前搜索范围
    int typeId = m_typeGroup ? m_typeGroup->checkedId() : 0;
    const QString scope = scopeForType(typeId);

    QElapsedTimer timer;
    timer.start();

    QList<SearchResult> results;
    if (!query.isEmpty())
        results = SearchService::instance().search(query, scope);

    const double elapsedSec = timer.elapsed() / 1000.0;

    // 计算归一化相关度 (0-100)
    int maxScore = 1;
    for (const auto& r : results)
        maxScore = std::max(maxScore, r.score);

    for (int i = 0; i < results.size(); ++i) {
        const auto& r = results[i];
        m_resultTable->insertRow(i);

        // 名称 — 同时保存 promptId 到 UserRole
        auto* nameItem = new QTableWidgetItem(r.title.isEmpty() ? QStringLiteral("(未命名)") : r.title);
        nameItem->setData(Qt::UserRole, r.promptId);
        m_resultTable->setItem(i, 0, nameItem);

        // 类型 (搜索结果均为提示词)
        auto* typeItem = new QTableWidgetItem(QStringLiteral("提示词"));
        typeItem->setTextAlignment(Qt::AlignCenter);
        m_resultTable->setItem(i, 1, typeItem);

        // 匹配片段 — 关键词高亮
        m_resultTable->setCellWidget(i, 2, createSnippetLabel(r.snippet, m_keyword));

        // 相关度 (归一化为百分比并着色)
        int pct = qBound(1, qRound(r.score * 100.0 / maxScore), 100);
        auto* relItem = new QTableWidgetItem(QStringLiteral("%1%").arg(pct));
        relItem->setTextAlignment(Qt::AlignCenter);
        QString relColor = pct >= 90 ? "#22c55e" : (pct >= 80 ? "#f59e0b" : "#ef4444");
        relItem->setForeground(QColor(relColor));
        m_resultTable->setItem(i, 3, relItem);

        // 修改时间 — 从数据库取提示词更新时间
        QString timeText = QStringLiteral("—");
        Prompt p = DatabaseManager::instance().getPrompt(r.promptId);
        if (!p.id.isEmpty() && p.updatedAt.isValid())
            timeText = p.updatedAt.toString("yyyy-MM-dd HH:mm");
        auto* timeItem = new QTableWidgetItem(timeText);
        timeItem->setTextAlignment(Qt::AlignCenter);
        m_resultTable->setItem(i, 4, timeItem);

        m_resultTable->setRowHeight(i, 48);
    }

    // 统计栏
    if (m_statsLabel) {
        if (query.isEmpty()) {
            m_statsLabel->setText("请输入关键词开始搜索");
        } else if (results.isEmpty()) {
            m_statsLabel->setText("暂无数据");
        } else {
            m_statsLabel->setText(QStringLiteral("找到 %1 条结果，耗时 %2s")
                                      .arg(results.size())
                                      .arg(elapsedSec, 0, 'f', 2));
        }
    }
}

QLabel* SearchPage::createSnippetLabel(const QString& snippet, const QString& keyword)
{
    QString text = snippet.isEmpty() ? QStringLiteral("暂无数据") : snippet;
    QString escaped = text.toHtmlEscaped();
    QString kw = keyword.toHtmlEscaped();
    QString html = escaped;
    if (!kw.isEmpty()) {
        const QString highlighted = QStringLiteral(
            "<span style=\"background-color: rgba(129,140,248,0.35);"
            " color:#a5b4fc; border-radius:2px; padding:0 2px;\">%1</span>").arg(kw);
        html.replace(kw, highlighted, Qt::CaseInsensitive);
    }
    auto* label = new QLabel(html);
    label->setObjectName("SnippetLabel");
    label->setWordWrap(true);
    label->setTextFormat(Qt::RichText);
    return label;
}

void SearchPage::buildHotSearchCard(QHBoxLayout* root)
{
    QVBoxLayout* cardLayout = nullptr;
    QFrame* card = createCard(cardLayout);
    card->setFixedWidth(240);
    card->setStyleSheet(QStringLiteral(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: 12px; }")
        .arg(Brand::Card, Brand::Border));

    auto* header = new QHBoxLayout;
    header->setSpacing(8);
    auto* iconLbl = new QLabel;
    iconLbl->setPixmap(IconLoader::load("trending-up", 16, "#f59e0b").pixmap(16, 16));
    auto* title = new QLabel("热门搜索");
    title->setObjectName("SectionHeader");
    header->addWidget(iconLbl);
    header->addWidget(title);
    header->addStretch();
    cardLayout->addLayout(header);

    m_hotList = new QListWidget;
    m_hotList->setObjectName("HotList");
    m_hotList->setStyleSheet(QStringLiteral(
        "QListWidget { background-color: transparent; border: none; color: %1; font-size: 13px; }"
        "QListWidget::item { padding: 8px 6px; border-bottom: 1px solid %2; }"
        "QListWidget::item:hover { background-color: rgba(129,140,248,0.10); }"
        "QListWidget::item:selected { background-color: rgba(129,140,248,0.18); color: %3; }")
        .arg(Brand::Foreground, Brand::Border, Brand::PrimaryLight));

    // 热门搜索词来自真实标签（按引用次数排序）
    QList<Tag> tags = DatabaseManager::instance().allTags();
    std::sort(tags.begin(), tags.end(),
              [](const Tag& a, const Tag& b) { return a.promptCount > b.promptCount; });

    const int hotCount = qMin(tags.size(), 10);
    if (hotCount == 0) {
        auto* item = new QListWidgetItem(QStringLiteral("暂无数据"));
        m_hotList->addItem(item);
    } else {
        for (int i = 0; i < hotCount; ++i) {
            auto* item = new QListWidgetItem(QStringLiteral("%1.  %2").arg(i + 1).arg(tags[i].name));
            item->setData(Qt::UserRole, tags[i].name);
            if (i < 3) {
                QFont f = item->font();
                f.setBold(true);
                item->setFont(f);
                item->setForeground(QColor("#f59e0b"));
            }
            m_hotList->addItem(item);
        }
    }
    cardLayout->addWidget(m_hotList, 1);

    auto* hint = new QLabel("点击热门词快速搜索");
    hint->setObjectName("MutedLabel");
    cardLayout->addWidget(hint);

    root->addWidget(card);

    // 点击热门词 → 填入搜索框并触发搜索
    connect(m_hotList, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        QString term = item->data(Qt::UserRole).toString();
        if (term.isEmpty())
            return;
        if (m_searchEdit) {
            m_searchEdit->setText(term);
            onSearch();
        }
    });
}

void SearchPage::buildStatsBar(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(8);
    auto* icon = new QLabel;
    icon->setPixmap(IconLoader::load("search", 14, Brand::MutedForeground).pixmap(14, 14));
    m_statsLabel = new QLabel("请输入关键词开始搜索");
    m_statsLabel->setObjectName("MutedLabel");
    bar->addWidget(icon);
    bar->addWidget(m_statsLabel);
    bar->addStretch();
    parent->addLayout(bar);
}

void SearchPage::onSearch()
{
    populateResults();
}

void SearchPage::onTypeFilterClicked(int id)
{
    Q_UNUSED(id);
    // 范围变化后重新搜索
    populateResults();
}

void SearchPage::onResultSelected(int row, int column)
{
    Q_UNUSED(column);
    if (row < 0 || row >= m_resultTable->rowCount())
        return;

    QTableWidgetItem* nameItem = m_resultTable->item(row, 0);
    if (!nameItem)
        return;

    const QString promptId = nameItem->data(Qt::UserRole).toString();
    if (promptId.isEmpty())
        return;

    // 记录当前提示词并跳转到详情
    AppContext::instance().setCurrentPromptId(promptId);
    navigateTo("page-prompt-detail");
}
