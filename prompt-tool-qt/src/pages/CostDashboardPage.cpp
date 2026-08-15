#include "CostDashboardPage.h"
#include "core/DatabaseManager.h"
#include "core/CostCalculator.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/AppContext.h"
#include "widgets/StatCard.h"

#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QComboBox>
#include <QProgressBar>
#include <QSlider>
#include <QLineEdit>
#include <QLabel>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QFrame>
#include <QPushButton>
#include <QMap>
#include <QSet>
#include <QDateTime>
#include <QDate>
#include <QTime>
#include <algorithm>

namespace {

QString formatTokenCountC(int count)
{
    if (count >= 1000000)
        return QString::number(count / 1000000.0, 'f', 2) + QStringLiteral("M");
    if (count >= 1000)
        return QString::number(count / 1000.0, 'f', 1) + QStringLiteral("K");
    return QString::number(count);
}

} // namespace

CostDashboardPage::CostDashboardPage(QWidget* parent)
    : BasePage(QStringLiteral("成本仪表盘"), parent)
{
    buildUI();
}

void CostDashboardPage::buildUI()
{
    auto* header = createHeaderRow(QStringLiteral("监控 LLM 调用成本，按模型拆分并设置预算预警"));
    contentLayout()->addLayout(header);

    setupStatCards();
    setupTimeRangeRow();
    setupCostTable();
    setupBudgetCard();
    setupRecentList();

    contentLayout()->addStretch();
}

void CostDashboardPage::setupStatCards()
{
    auto* grid = new QGridLayout;
    grid->setSpacing(16);

    m_cardTotalCost   = new StatCard("trending-up",  QStringLiteral("总成本"),       QStringLiteral("$0.00"));
    m_cardMonthCost   = new StatCard("calendar",     QStringLiteral("本月成本"),     QStringLiteral("$0.00"));
    m_cardAvgCost     = new StatCard("bar-chart-3",  QStringLiteral("平均每次成本"), QStringLiteral("$0.00"));
    m_cardTotalTokens = new StatCard("cpu",          QStringLiteral("总 Token 数"),  QStringLiteral("0"));

    grid->addWidget(m_cardTotalCost,   0, 0);
    grid->addWidget(m_cardMonthCost,   0, 1);
    grid->addWidget(m_cardAvgCost,     0, 2);
    grid->addWidget(m_cardTotalTokens, 0, 3);

    for (int c = 0; c < 4; ++c)
        grid->setColumnStretch(c, 1);

    contentLayout()->addLayout(grid);
}

void CostDashboardPage::setupTimeRangeRow()
{
    auto* row = new QHBoxLayout;
    row->setSpacing(12);

    auto* rangeLabel = new QLabel(QStringLiteral("时间范围"));
    rangeLabel->setObjectName("MutedLabel");
    row->addWidget(rangeLabel);

    m_rangeCombo = new QComboBox;
    m_rangeCombo->setObjectName("FilterCombo");
    m_rangeCombo->addItems({QStringLiteral("今日"), QStringLiteral("本周"),
                            QStringLiteral("本月"), QStringLiteral("全部")});
    row->addWidget(m_rangeCombo);

    row->addStretch();

    auto* refreshBtn = createSecondaryButton(QStringLiteral("刷新"), "refresh-cw");
    row->addWidget(refreshBtn);

    contentLayout()->addLayout(row);

    connect(m_rangeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int){ reloadBreakdown(); });
    connect(refreshBtn, &QPushButton::clicked, this, [this](){ refreshData(); });
}

void CostDashboardPage::setupCostTable()
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    card->setStyleSheet(QString(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: %3px; }")
        .arg(Brand::Card, Brand::Border).arg(Brand::RadiusLarge));

    auto* title = new QLabel(QStringLiteral("成本明细（按模型拆分）"));
    title->setObjectName("CardTitle");
    cardLayout->addWidget(title);

    auto* desc = new QLabel(QStringLiteral("各模型的调用次数、Token 消耗与成本占比"));
    desc->setObjectName("CardDescription");
    cardLayout->addWidget(desc);

    m_costTable = new QTableWidget(0, 6);
    m_costTable->setHorizontalHeaderLabels(
        {QStringLiteral("模型"), QStringLiteral("调用次数"),
         QStringLiteral("输入 Token"), QStringLiteral("输出 Token"),
         QStringLiteral("成本"), QStringLiteral("占比")});
    m_costTable->verticalHeader()->setVisible(false);
    m_costTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_costTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_costTable->horizontalHeader()->setStretchLastSection(true);
    m_costTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_costTable->setMinimumHeight(240);
    applyTableStyle(m_costTable);
    cardLayout->addWidget(m_costTable);

    contentLayout()->addWidget(card);
}

void CostDashboardPage::setupBudgetCard()
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    card->setStyleSheet(QString(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: %3px; }")
        .arg(Brand::Card, Brand::Border).arg(Brand::RadiusLarge));

    auto* title = new QLabel(QStringLiteral("预算预警"));
    title->setObjectName("CardTitle");
    cardLayout->addWidget(title);

    auto* desc = new QLabel(QStringLiteral("设置月度预算上限，实时跟踪消耗进度"));
    desc->setObjectName("CardDescription");
    cardLayout->addWidget(desc);

    // 预算输入行
    auto* inputRow = new QHBoxLayout;
    inputRow->setSpacing(12);

    auto* budgetLabel = new QLabel(QStringLiteral("月度预算 (USD)"));
    budgetLabel->setObjectName("MutedLabel");
    inputRow->addWidget(budgetLabel);

    m_budgetEdit = new QLineEdit;
    m_budgetEdit->setMaximumWidth(120);
    m_budgetEdit->setText(QString::number(m_monthlyBudget, 'f', 2));
    inputRow->addWidget(m_budgetEdit);

    m_budgetSlider = new QSlider(Qt::Horizontal);
    m_budgetSlider->setRange(0, 500);
    m_budgetSlider->setValue(static_cast<int>(m_monthlyBudget));
    inputRow->addWidget(m_budgetSlider, 1);

    inputRow->addStretch();

    m_budgetPercentLabel = new QLabel(QStringLiteral("0%"));
    m_budgetPercentLabel->setObjectName("StatValue");
    inputRow->addWidget(m_budgetPercentLabel);

    cardLayout->addLayout(inputRow);

    // 进度条
    m_budgetBar = new QProgressBar;
    m_budgetBar->setRange(0, 100);
    m_budgetBar->setValue(0);
    m_budgetBar->setTextVisible(false);
    m_budgetBar->setFixedHeight(10);
    m_budgetBar->setStyleSheet(QString(
        "QProgressBar { background-color: %1; border: none; border-radius: 5px; }"
        "QProgressBar::chunk { background-color: %2; border-radius: 5px; }")
        .arg(Brand::Muted, Brand::Primary));
    cardLayout->addWidget(m_budgetBar);

    m_budgetHintLabel = new QLabel(QStringLiteral("当前消耗 0% 的月度预算"));
    m_budgetHintLabel->setObjectName("MutedLabel");
    cardLayout->addWidget(m_budgetHintLabel);

    contentLayout()->addWidget(card);

    // 同步输入框与滑块
    connect(m_budgetSlider, &QSlider::valueChanged, this, [this](int value){
        m_monthlyBudget = static_cast<double>(value);
        m_budgetEdit->setText(QString::number(m_monthlyBudget, 'f', 2));
        reloadBreakdown();
    });
    connect(m_budgetEdit, &QLineEdit::editingFinished, this, [this](){
        bool ok = false;
        double v = m_budgetEdit->text().toDouble(&ok);
        if (ok && v >= 0) {
            m_monthlyBudget = v;
            m_budgetSlider->setValue(static_cast<int>(v));
            reloadBreakdown();
        } else {
            m_budgetEdit->setText(QString::number(m_monthlyBudget, 'f', 2));
        }
    });
}

void CostDashboardPage::setupRecentList()
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    card->setStyleSheet(QString(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: %3px; }")
        .arg(Brand::Card, Brand::Border).arg(Brand::RadiusLarge));

    auto* title = new QLabel(QStringLiteral("最近生成记录"));
    title->setObjectName("CardTitle");
    cardLayout->addWidget(title);

    auto* desc = new QLabel(QStringLiteral("最近 10 条生成调用的成本与状态"));
    desc->setObjectName("CardDescription");
    cardLayout->addWidget(desc);

    m_recentTable = new QTableWidget(0, 4);
    m_recentTable->setHorizontalHeaderLabels(
        {QStringLiteral("模型"), QStringLiteral("成本"),
         QStringLiteral("时间"), QStringLiteral("状态")});
    m_recentTable->verticalHeader()->setVisible(false);
    m_recentTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_recentTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_recentTable->horizontalHeader()->setStretchLastSection(true);
    m_recentTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_recentTable->setMinimumHeight(220);
    applyTableStyle(m_recentTable);
    cardLayout->addWidget(m_recentTable);

    contentLayout()->addWidget(card);
}

void CostDashboardPage::applyTableStyle(QTableWidget* table)
{
    table->setStyleSheet(QString(
        "QTableWidget { background-color: %1; border: 1px solid %2; border-radius: %3px; "
        "gridline-color: %2; color: %4; font-size: 13px; }"
        "QTableWidget::item { padding: 8px 6px; border: none; }"
        "QTableWidget::item:selected { background-color: rgba(129,140,248,0.18); color: %5; }"
        "QHeaderView::section { background-color: %6; color: %4; padding: 8px 6px; "
        "border: none; border-bottom: 1px solid %2; font-weight: 600; }")
        .arg(Brand::Card, Brand::Border).arg(Brand::RadiusMedium)
        .arg(Brand::Foreground, Brand::PrimaryLight, Brand::Popover));
}

void CostDashboardPage::refreshData()
{
    QList<GenerationRecord> records = DatabaseManager::instance().recentGenerations(500);

    // 总成本
    double totalCost = CostCalculator::instance().totalCost();
    m_cardTotalCost->setValue(CostCalculator::formatCost(totalCost, QStringLiteral("USD")));

    // 本月成本
    QDate today = QDate::currentDate();
    QDateTime monthStart(QDate(today.year(), today.month(), 1), QTime(0, 0));
    QDateTime now = QDateTime::currentDateTime();
    double monthCost = CostCalculator::instance().costInRange(monthStart, now);
    m_cardMonthCost->setValue(CostCalculator::formatCost(monthCost, QStringLiteral("USD")));

    // 平均每次成本
    int genCount = DatabaseManager::instance().generationCount();
    double avgCost = genCount > 0 ? totalCost / genCount : 0.0;
    m_cardAvgCost->setValue(CostCalculator::formatCost(avgCost, QStringLiteral("USD")));

    // 总 Token 数
    int totalTokens = 0;
    for (const auto& r : records)
        totalTokens += r.inputTokens + r.outputTokens;
    m_cardTotalTokens->setValue(formatTokenCountC(totalTokens));

    reloadBreakdown();
    reloadRecent();
}

void CostDashboardPage::reloadBreakdown()
{
    // 计算时间范围起点
    QDate today = QDate::currentDate();
    QDateTime from;
    switch (m_rangeCombo->currentIndex()) {
    case 0: // 今日
        from = QDateTime(today, QTime(0, 0));
        break;
    case 1: { // 本周（周一为起点）
        int dow = today.dayOfWeek(); // 1=Mon ... 7=Sun
        from = QDateTime(today.addDays(-(dow - 1)), QTime(0, 0));
        break;
    }
    case 2: // 本月
        from = QDateTime(QDate(today.year(), today.month(), 1), QTime(0, 0));
        break;
    default: // 全部
        from = QDateTime();
        break;
    }

    QList<GenerationRecord> records = DatabaseManager::instance().recentGenerations(1000);

    // 按模型分组
    struct ModelStat {
        int count = 0;
        int inputTokens = 0;
        int outputTokens = 0;
        double cost = 0.0;
    };
    QMap<QString, ModelStat> stats;
    double rangeTotalCost = 0.0;

    for (const auto& r : records) {
        if (from.isValid() && r.createdAt.isValid() && r.createdAt < from)
            continue;
        QString model = r.modelId.isEmpty() ? QStringLiteral("默认模型") : r.modelId;
        auto& s = stats[model];
        s.count++;
        s.inputTokens += r.inputTokens;
        s.outputTokens += r.outputTokens;
        double c = r.cost > 0 ? r.cost
                              : CostCalculator::instance().calculate(r.modelId, r.inputTokens, r.outputTokens);
        s.cost += c;
        rangeTotalCost += c;
    }

    m_costTable->setRowCount(stats.size());
    int row = 0;
    for (auto it = stats.begin(); it != stats.end(); ++it, ++row) {
        const auto& s = it.value();
        m_costTable->setItem(row, 0, new QTableWidgetItem(it.key()));
        m_costTable->setItem(row, 1, new QTableWidgetItem(QString::number(s.count)));
        m_costTable->setItem(row, 2, new QTableWidgetItem(formatTokenCountC(s.inputTokens)));
        m_costTable->setItem(row, 3, new QTableWidgetItem(formatTokenCountC(s.outputTokens)));
        m_costTable->setItem(row, 4, new QTableWidgetItem(CostCalculator::formatCost(s.cost, QStringLiteral("USD"))));
        double pct = rangeTotalCost > 0 ? s.cost / rangeTotalCost * 100.0 : 0.0;
        m_costTable->setItem(row, 5, new QTableWidgetItem(QString::number(pct, 'f', 1) + QStringLiteral("%")));
    }

    // 预算进度条（基于本月成本）
    QDate t = QDate::currentDate();
    QDateTime mStart(QDate(t.year(), t.month(), 1), QTime(0, 0));
    QDateTime cur = QDateTime::currentDateTime();
    double mCost = CostCalculator::instance().costInRange(mStart, cur);

    int pct = 0;
    if (m_monthlyBudget > 0)
        pct = static_cast<int>(mCost / m_monthlyBudget * 100.0);
    m_budgetBar->setValue(qBound(0, pct, 100));
    m_budgetPercentLabel->setText(QString::number(pct) + QStringLiteral("%"));

    QString chunkColor = Brand::Primary;
    QString hintText;
    if (pct >= 100) {
        chunkColor = QStringLiteral("#ef4444");
        hintText = QStringLiteral("已超出月度预算！当前消耗 %1%").arg(pct);
    } else if (pct >= 80) {
        chunkColor = QStringLiteral("#f59e0b");
        hintText = QStringLiteral("接近预算上限，当前消耗 %1%").arg(pct);
    } else {
        hintText = QStringLiteral("当前消耗 %1% 的月度预算").arg(pct);
    }
    m_budgetBar->setStyleSheet(QString(
        "QProgressBar { background-color: %1; border: none; border-radius: 5px; }"
        "QProgressBar::chunk { background-color: %2; border-radius: 5px; }")
        .arg(Brand::Muted, chunkColor));
    m_budgetHintLabel->setText(hintText);
}

void CostDashboardPage::reloadRecent()
{
    QList<GenerationRecord> records = DatabaseManager::instance().recentGenerations(10);
    m_recentTable->setRowCount(records.size());

    for (int i = 0; i < records.size(); ++i) {
        const auto& r = records[i];
        QString model = r.modelId.isEmpty() ? QStringLiteral("默认模型") : r.modelId;
        m_recentTable->setItem(i, 0, new QTableWidgetItem(model));
        m_recentTable->setItem(i, 1, new QTableWidgetItem(
            CostCalculator::formatCost(r.cost, QStringLiteral("USD"))));
        m_recentTable->setItem(i, 2, new QTableWidgetItem(
            r.createdAt.isValid() ? r.createdAt.toString("yyyy-MM-dd HH:mm")
                                  : QStringLiteral("—")));
        m_recentTable->setItem(i, 3, new QTableWidgetItem(r.statusString()));
    }
}