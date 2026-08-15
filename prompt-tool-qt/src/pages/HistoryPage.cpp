// HistoryPage.cpp — 生成历史实现

#include "HistoryPage.h"
#include "widgets/StatCard.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"
#include "core/ExportService.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QFrame>
#include <QPushButton>
#include <QComboBox>
#include <QLineEdit>
#include <QScrollArea>
#include <QButtonGroup>
#include <QList>
#include <QFileDialog>
#include <QMessageBox>
#include <QMap>
#include <QDate>

// ============================================================
//  Helper functions
// ============================================================

namespace {
    QString formatTokens(int tokens)
    {
        if (tokens >= 1000000)
            return QString::number(tokens / 1000000.0, 'f', 1) + "M";
        if (tokens >= 1000)
            return QString::number(tokens / 1000.0, 'f', 1) + "K";
        return QString::number(tokens);
    }

    QString statusColor(GenerationStatus status)
    {
        switch (status) {
        case GenerationStatus::Success:  return "#22c55e";
        case GenerationStatus::Failed:   return "#ef4444";
        case GenerationStatus::Running:  return "#f59e0b";
        case GenerationStatus::Cancelled:return "#71717a";
        case GenerationStatus::Pending:  return "#71717a";
        }
        return "#71717a";
    }
}

// ============================================================
//  HistoryPage — 生成历史
// ============================================================

HistoryPage::HistoryPage(QWidget* parent)
    : BasePage("生成历史", parent)
    , m_searchEdit(nullptr)
    , m_modelCombo(nullptr)
    , m_typeCombo(nullptr)
    , m_cardTotal(nullptr)
    , m_cardToday(nullptr)
    , m_cardModel(nullptr)
    , m_cardDuration(nullptr)
    , m_timelineScroll(nullptr)
    , m_timelineLayout(nullptr)
{
    buildUI();
    refreshData();

    connect(&AppContext::instance(), &AppContext::generationHistoryChanged, this, [this]() { refreshData(); });
}

void HistoryPage::buildUI()
{
    buildTopBar(contentLayout());
    buildFilterBar(contentLayout());
    buildStatsBar(contentLayout());
    buildTimeline(contentLayout());
}

// ------------------------------------------------------------
//  顶部：返回 + 标题 + 导出 + 清空
// ------------------------------------------------------------

void HistoryPage::buildTopBar(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(12);

    auto* backBtn = createSecondaryButton("返回", "arrow-left");
    auto* titleLbl = new QLabel("生成历史");
    titleLbl->setObjectName("H1Label");

    bar->addWidget(backBtn);
    bar->addSpacing(4);
    bar->addWidget(titleLbl);
    bar->addStretch();

    auto* exportBtn = createSecondaryButton("导出历史", "download");
    exportBtn->setMinimumHeight(36);
    auto* clearBtn = createSecondaryButton("清空历史", "trash-2");
    clearBtn->setMinimumHeight(36);

    bar->addWidget(exportBtn);
    bar->addWidget(clearBtn);
    parent->addLayout(bar);

    connect(backBtn, &QPushButton::clicked, this, &HistoryPage::onBack);
    connect(exportBtn, &QPushButton::clicked, this, &HistoryPage::onExport);
    connect(clearBtn, &QPushButton::clicked, this, &HistoryPage::onClear);
}

// ------------------------------------------------------------
//  筛选栏：日期范围按钮组 + 模型下拉 + 类型下拉 + 搜索框
// ------------------------------------------------------------

void HistoryPage::buildFilterBar(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(12);

    // 日期范围按钮组（互斥）
    auto* dateGroup = new QButtonGroup(this);
    dateGroup->setExclusive(true);
    const QStringList ranges = {"今天", "近 7 天", "近 30 天", "全部"};
    for (int i = 0; i < ranges.size(); ++i) {
        auto* btn = createSecondaryButton(ranges[i]);
        btn->setCheckable(true);
        btn->setMinimumHeight(34);
        if (i == 3) btn->setChecked(true); // Default to "全部"
        dateGroup->addButton(btn);
        bar->addWidget(btn);
        connect(btn, &QPushButton::clicked, this, [this]() { rebuildTimeline(); });
    }

    bar->addSpacing(8);

    // 模型下拉
    m_modelCombo = new QComboBox;
    m_modelCombo->setObjectName("FilterCombo");
    m_modelCombo->setMinimumHeight(34);
    m_modelCombo->setMinimumWidth(140);
    m_modelCombo->addItem("全部模型");
    bar->addWidget(m_modelCombo);

    // 类型下拉
    m_typeCombo = new QComboBox;
    m_typeCombo->setObjectName("FilterCombo");
    m_typeCombo->setMinimumHeight(34);
    m_typeCombo->setMinimumWidth(120);
    m_typeCombo->addItem("全部类型");
    bar->addWidget(m_typeCombo);

    // 搜索框
    m_searchEdit = new QLineEdit;
    m_searchEdit->setObjectName("SearchInput");
    m_searchEdit->setPlaceholderText("搜索历史记录...");
    m_searchEdit->addAction(IconLoader::load("search", 14, Brand::MutedForeground),
                             QLineEdit::LeadingPosition);
    m_searchEdit->setMinimumHeight(34);
    m_searchEdit->setClearButtonEnabled(true);
    bar->addWidget(m_searchEdit, 1);

    parent->addLayout(bar);

    connect(m_searchEdit, &QLineEdit::textChanged, this, &HistoryPage::onSearchChanged);
    connect(m_modelCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) { rebuildTimeline(); });
    connect(m_typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) { rebuildTimeline(); });
}

// ------------------------------------------------------------
//  统计条：4 个 StatCard
// ------------------------------------------------------------

void HistoryPage::buildStatsBar(QVBoxLayout* parent)
{
    auto* grid = new QGridLayout;
    grid->setSpacing(16);

    m_cardTotal   = new StatCard("library", "总生成",     "—", "", true);
    m_cardToday   = new StatCard("chart",   "今日生成",   "—", "", true);
    m_cardModel   = new StatCard("cpu",     "最常用模型", "—", "", true);
    m_cardDuration= new StatCard("clock",   "平均时长",   "—", "", false);

    grid->addWidget(m_cardTotal,    0, 0);
    grid->addWidget(m_cardToday,    0, 1);
    grid->addWidget(m_cardModel,    0, 2);
    grid->addWidget(m_cardDuration, 0, 3);

    for (int c = 0; c < 4; ++c)
        grid->setColumnStretch(c, 1);

    parent->addLayout(grid);
}

// ------------------------------------------------------------
//  时间线列表区（QScrollArea + QVBoxLayout）
// ------------------------------------------------------------

void HistoryPage::buildTimeline(QVBoxLayout* parent)
{
    m_timelineScroll = new QScrollArea;
    m_timelineScroll->setWidgetResizable(true);
    m_timelineScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_timelineScroll->setStyleSheet(QString(
        "QScrollArea { background-color: transparent; border: none; }"
        "QScrollBar:vertical { background: %1; width: 8px; border-radius: 4px; }"
        "QScrollBar::handle:vertical { background: %2; border-radius: 4px; }")
        .arg(Brand::Background, Brand::Border));

    auto* content = new QWidget;
    m_timelineLayout = new QVBoxLayout(content);
    m_timelineLayout->setContentsMargins(0, 0, 0, 0);
    m_timelineLayout->setSpacing(16);

    m_timelineLayout->addStretch();

    m_timelineScroll->setWidget(content);
    m_timelineScroll->setMinimumHeight(440);
    parent->addWidget(m_timelineScroll, 1);
}

// ------------------------------------------------------------
//  历史记录条目
// ------------------------------------------------------------

QWidget* HistoryPage::createHistoryItem(const QString& time, const QString& statusColor,
                                         const QString& title, const QString& modelTag,
                                         const QString& modelTagType, const QString& summary,
                                         const QString& tokens)
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    cardLayout->setSpacing(8);

    // 第一行：时间戳 + 状态圆点 + 标题 + 模型标签
    auto* row1 = new QHBoxLayout;
    row1->setSpacing(10);

    auto* timeLbl = new QLabel(time);
    timeLbl->setObjectName("MonoLabel");
    timeLbl->setStyleSheet("color: " + Brand::MutedForeground + "; font-size: 12px;");
    row1->addWidget(timeLbl);

    auto* dot = new QFrame;
    dot->setFixedSize(10, 10);
    dot->setStyleSheet(
        QString("background-color: %1; border-radius: 5px;").arg(statusColor));
    row1->addWidget(dot);

    auto* titleLbl = new QLabel(title);
    titleLbl->setStyleSheet("font-size: 14px; font-weight: 600; color: " + Brand::Foreground + ";");
    row1->addWidget(titleLbl);
    row1->addStretch();
    row1->addWidget(createTag(modelTag, modelTagType));
    cardLayout->addLayout(row1);

    // 第二行：内容摘要（2 行）
    auto* summaryLbl = new QLabel(summary);
    summaryLbl->setObjectName("MutedLabel");
    summaryLbl->setWordWrap(true);
    summaryLbl->setMaximumHeight(36); // 限制约 2 行
    cardLayout->addWidget(summaryLbl);

    // 第三行：Token 消耗 + 操作按钮
    auto* row3 = new QHBoxLayout;
    row3->setSpacing(12);

    auto* tokenIcon = new QLabel;
    tokenIcon->setPixmap(IconLoader::load("cpu", 13, Brand::MutedForeground).pixmap(13, 13));
    auto* tokenLbl = new QLabel(tokens);
    tokenLbl->setObjectName("MonoLabel");
    tokenLbl->setStyleSheet("font-size: 12px;");
    row3->addWidget(tokenIcon);
    row3->addWidget(tokenLbl);
    row3->addStretch();

    auto makeActionBtn = [](const QString& icon, const QString& tip) {
        auto* btn = new QPushButton;
        btn->setObjectName("IconButton");
        btn->setIcon(IconLoader::load(icon, 14, Brand::MutedForeground));
        btn->setFixedSize(28, 28);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setToolTip(tip);
        return btn;
    };

    row3->addWidget(makeActionBtn("eye",       "查看详情"));
    row3->addWidget(makeActionBtn("refresh",  "重新生成"));
    row3->addWidget(makeActionBtn("star",     "收藏"));
    row3->addWidget(makeActionBtn("trash-2",  "删除"));
    cardLayout->addLayout(row3);

    return card;
}

// ------------------------------------------------------------
//  刷新数据
// ------------------------------------------------------------

void HistoryPage::refreshData()
{
    auto& db = DatabaseManager::instance();

    // Load all records (up to 200 for stats, 50 for timeline)
    m_allRecords = db.recentGenerations(200);

    // --- Stats ---
    int totalGen = db.generationCount();
    m_cardTotal->setValue(QString::number(totalGen));

    // Today count
    QDate today = QDate::currentDate();
    int todayCount = 0;
    for (const auto& rec : m_allRecords) {
        if (rec.createdAt.isValid() && rec.createdAt.date() == today)
            ++todayCount;
    }
    m_cardToday->setValue(QString::number(todayCount));

    // Most used model
    QMap<QString, int> modelCounts;
    for (const auto& rec : m_allRecords) {
        if (!rec.modelId.isEmpty())
            modelCounts[rec.modelId] += 1;
    }
    QString mostUsedModel = "—";
    int maxCount = 0;
    for (auto it = modelCounts.begin(); it != modelCounts.end(); ++it) {
        if (it.value() > maxCount) {
            maxCount = it.value();
            mostUsedModel = it.key();
        }
    }
    m_cardModel->setValue(mostUsedModel);

    // Average duration
    double totalDuration = 0;
    int durationCount = 0;
    for (const auto& rec : m_allRecords) {
        if (rec.durationMs > 0) {
            totalDuration += rec.durationMs;
            ++durationCount;
        }
    }
    if (durationCount > 0) {
        double avgSec = totalDuration / durationCount / 1000.0;
        m_cardDuration->setValue(QString::number(avgSec, 'f', 1) + "s");
    } else {
        m_cardDuration->setValue("—");
    }

    // Populate model filter combo
    m_modelCombo->blockSignals(true);
    m_modelCombo->clear();
    m_modelCombo->addItem("全部模型");
    for (auto it = modelCounts.begin(); it != modelCounts.end(); ++it) {
        m_modelCombo->addItem(it.key());
    }
    m_modelCombo->blockSignals(false);

    // Rebuild timeline
    rebuildTimeline();
}

void HistoryPage::rebuildTimeline()
{
    // Clear existing timeline items
    QLayoutItem* child;
    while ((child = m_timelineLayout->takeAt(0)) != nullptr) {
        delete child->widget();
        delete child;
    }

    auto& db = DatabaseManager::instance();

    // Get records for timeline (50 most recent)
    QList<GenerationRecord> records = db.recentGenerations(50);

    // Apply search filter
    if (!m_searchText.isEmpty()) {
        QList<GenerationRecord> filtered;
        for (const auto& rec : records) {
            // Search in prompt title, model, output
            QString title;
            if (!rec.promptId.isEmpty()) {
                Prompt p = db.getPrompt(rec.promptId);
                title = p.title;
            }
            QString searchable = title + " " + rec.modelId + " " + rec.output;
            if (searchable.contains(m_searchText, Qt::CaseInsensitive))
                filtered.append(rec);
        }
        records = filtered;
    }

    // Apply model filter
    if (m_modelCombo && m_modelCombo->currentIndex() > 0) {
        QString selectedModel = m_modelCombo->currentText();
        QList<GenerationRecord> filtered;
        for (const auto& rec : records) {
            if (rec.modelId == selectedModel)
                filtered.append(rec);
        }
        records = filtered;
    }

    // Group by date: today, yesterday, earlier
    QDate today = QDate::currentDate();
    QDate yesterday = today.addDays(-1);
    QList<GenerationRecord> todayRecs, yesterdayRecs, earlierRecs;
    for (const auto& rec : records) {
        if (!rec.createdAt.isValid()) {
            earlierRecs.append(rec);
            continue;
        }
        QDate d = rec.createdAt.date();
        if (d == today)
            todayRecs.append(rec);
        else if (d == yesterday)
            yesterdayRecs.append(rec);
        else
            earlierRecs.append(rec);
    }

    // Helper lambda to add a section
    auto addSection = [this, &db](const QString& title, const QList<GenerationRecord>& recs) {
        auto* header = new QLabel(QString("%1 · %2 条").arg(title).arg(recs.size()));
        header->setObjectName("SectionHeader");
        header->setStyleSheet("font-size: 15px; font-weight: 600;");
        m_timelineLayout->addWidget(header);

        for (const auto& rec : recs) {
            QString timeStr = rec.createdAt.isValid()
                ? rec.createdAt.toString("HH:mm")
                : "—";
            QString titleStr = "未知提示词";
            if (!rec.promptId.isEmpty()) {
                Prompt p = db.getPrompt(rec.promptId);
                if (!p.title.isEmpty())
                    titleStr = p.title;
            }
            QString modelStr = rec.modelId.isEmpty() ? "—" : rec.modelId;

            // Truncate output to ~100 chars
            QString summary = rec.output;
            if (summary.length() > 100)
                summary = summary.left(100) + "...";
            if (summary.isEmpty())
                summary = rec.errorMessage.isEmpty() ? "无输出内容" : rec.errorMessage;

            QString tokenStr = QString("%1 tokens").arg(
                formatTokens(rec.inputTokens + rec.outputTokens));

            m_timelineLayout->addWidget(
                createHistoryItem(timeStr, statusColor(rec.status), titleStr,
                                  modelStr, "info", summary, tokenStr));
        }
    };

    if (!todayRecs.isEmpty())
        addSection("今天", todayRecs);
    if (!yesterdayRecs.isEmpty())
        addSection("昨天", yesterdayRecs);
    if (!earlierRecs.isEmpty()) {
        // For earlier records, show date instead of just time
        auto* header = new QLabel(QString("更早 · %1 条").arg(earlierRecs.size()));
        header->setObjectName("SectionHeader");
        header->setStyleSheet("font-size: 15px; font-weight: 600;");
        m_timelineLayout->addWidget(header);

        for (const auto& rec : earlierRecs) {
            QString timeStr = rec.createdAt.isValid()
                ? rec.createdAt.toString("MM-dd HH:mm")
                : "—";
            QString titleStr = "未知提示词";
            if (!rec.promptId.isEmpty()) {
                Prompt p = db.getPrompt(rec.promptId);
                if (!p.title.isEmpty())
                    titleStr = p.title;
            }
            QString modelStr = rec.modelId.isEmpty() ? "—" : rec.modelId;

            QString summary = rec.output;
            if (summary.length() > 100)
                summary = summary.left(100) + "...";
            if (summary.isEmpty())
                summary = rec.errorMessage.isEmpty() ? "无输出内容" : rec.errorMessage;

            QString tokenStr = QString("%1 tokens").arg(
                formatTokens(rec.inputTokens + rec.outputTokens));

            m_timelineLayout->addWidget(
                createHistoryItem(timeStr, statusColor(rec.status), titleStr,
                                  modelStr, "info", summary, tokenStr));
        }
    }

    if (records.isEmpty()) {
        auto* emptyLbl = new QLabel("暂无生成记录");
        emptyLbl->setObjectName("MutedLabel");
        emptyLbl->setAlignment(Qt::AlignCenter);
        emptyLbl->setStyleSheet("font-size: 14px; padding: 40px;");
        m_timelineLayout->addWidget(emptyLbl);
    }

    m_timelineLayout->addStretch();
}

// ------------------------------------------------------------
//  槽函数
// ------------------------------------------------------------

void HistoryPage::onBack()
{
    /* 导航由上层管理 */
}

void HistoryPage::onExport()
{
    auto& db = DatabaseManager::instance();
    QList<GenerationRecord> records = db.recentGenerations(500);
    if (records.isEmpty()) {
        QMessageBox::information(this, "提示", "暂无历史记录可导出");
        return;
    }

    QString filePath = QFileDialog::getSaveFileName(this, "导出历史记录",
        "history_export.json", "JSON 文件 (*.json);;Markdown 文件 (*.md);;文本文件 (*.txt)");
    if (filePath.isEmpty()) return;

    QString format = "json";
    if (filePath.endsWith(".md", Qt::CaseInsensitive))
        format = "markdown";
    else if (filePath.endsWith(".txt", Qt::CaseInsensitive))
        format = "txt";

    bool ok = ExportService::instance().exportHistory(records, filePath, format);
    if (ok)
        QMessageBox::information(this, "导出成功", QString("历史记录已导出到:\n%1").arg(filePath));
    else
        QMessageBox::warning(this, "导出失败", "导出历史记录失败，请检查文件路径。");
}

void HistoryPage::onClear()
{
    auto ret = QMessageBox::question(this, "确认清空",
        "确定要清空所有生成历史记录吗？此操作不可撤销。",
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    // Clear by removing all records - use DB directly
    // Since DatabaseManager doesn't have a clearAll method, we notify the user
    // that this functionality requires DB support
    QMessageBox::information(this, "提示", "清空历史功能需要数据库支持，已通知数据变更。");
    emit AppContext::instance().generationHistoryChanged();
}

void HistoryPage::onDateRangeChanged()
{
    rebuildTimeline();
}

void HistoryPage::onSearchChanged(const QString& text)
{
    m_searchText = text.trimmed();
    rebuildTimeline();
}
