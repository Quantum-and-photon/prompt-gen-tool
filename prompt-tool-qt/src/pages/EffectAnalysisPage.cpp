#include "EffectAnalysisPage.h"
#include "core/DatabaseManager.h"
#include "core/CostCalculator.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/AppContext.h"
#include "widgets/StatCard.h"

#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QLabel>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QFrame>
#include <QPushButton>
#include <QMap>
#include <QSet>
#include <QPair>
#include <QDateTime>
#include <algorithm>

namespace {

QString formatTokenCountE(int count)
{
    if (count >= 1000000)
        return QString::number(count / 1000000.0, 'f', 2) + QStringLiteral("M");
    if (count >= 1000)
        return QString::number(count / 1000.0, 'f', 1) + QStringLiteral("K");
    return QString::number(count);
}

QString formatDuration(int ms)
{
    if (ms < 1000)
        return QString::number(ms) + QStringLiteral(" ms");
    double sec = ms / 1000.0;
    if (sec < 60.0)
        return QString::number(sec, 'f', 1) + QStringLiteral(" s");
    int m = static_cast<int>(sec) / 60;
    int s = static_cast<int>(sec) % 60;
    return QString::number(m) + QStringLiteral("m ") + QString::number(s) + QStringLiteral("s");
}

QString successRateString(int total, int success)
{
    if (total <= 0)
        return QStringLiteral("—");
    return QString::number(success * 100.0 / total, 'f', 1) + QStringLiteral("%");
}

QString effectStatusString(double rate)
{
    if (rate >= 90.0) return QStringLiteral("优秀");
    if (rate >= 70.0) return QStringLiteral("良好");
    if (rate >= 50.0) return QStringLiteral("一般");
    return QStringLiteral("较差");
}

} // namespace

EffectAnalysisPage::EffectAnalysisPage(QWidget* parent)
    : BasePage(QStringLiteral("效果分析"), parent)
{
    buildUI();
}

void EffectAnalysisPage::buildUI()
{
    auto* header = createHeaderRow(QStringLiteral("追踪提示词生成效果，对比模型表现并推荐最优参数"));
    contentLayout()->addLayout(header);

    setupStatCards();
    setupEffectTable();
    setupModelCompareCard();
    setupParamRecommendCard();

    contentLayout()->addStretch();
}

void EffectAnalysisPage::setupStatCards()
{
    auto* grid = new QGridLayout;
    grid->setSpacing(16);

    m_cardTotalGen    = new StatCard("sparkles",     QStringLiteral("总生成次数"), QStringLiteral("0"));
    m_cardSuccessRate = new StatCard("circle-check", QStringLiteral("成功率"),     QStringLiteral("0%"));
    m_cardAvgDuration = new StatCard("clock",        QStringLiteral("平均耗时"),   QStringLiteral("0 ms"));
    m_cardAvgTokens   = new StatCard("cpu",          QStringLiteral("平均 Token"), QStringLiteral("0"));

    grid->addWidget(m_cardTotalGen,    0, 0);
    grid->addWidget(m_cardSuccessRate, 0, 1);
    grid->addWidget(m_cardAvgDuration, 0, 2);
    grid->addWidget(m_cardAvgTokens,   0, 3);

    for (int c = 0; c < 4; ++c)
        grid->setColumnStretch(c, 1);

    contentLayout()->addLayout(grid);
}

void EffectAnalysisPage::setupEffectTable()
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    card->setStyleSheet(QString(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: %3px; }")
        .arg(Brand::Card, Brand::Border).arg(Brand::RadiusLarge));

    auto* title = new QLabel(QStringLiteral("提示词效果指标"));
    title->setObjectName("CardTitle");
    cardLayout->addWidget(title);

    auto* desc = new QLabel(QStringLiteral("按提示词分组的调用次数、成功率与平均消耗"));
    desc->setObjectName("CardDescription");
    cardLayout->addWidget(desc);

    m_effectTable = new QTableWidget(0, 7);
    m_effectTable->setHorizontalHeaderLabels(
        {QStringLiteral("提示词名称"), QStringLiteral("调用次数"),
         QStringLiteral("成功率"), QStringLiteral("平均 Token"),
         QStringLiteral("平均耗时"), QStringLiteral("平均成本"),
         QStringLiteral("状态")});
    m_effectTable->verticalHeader()->setVisible(false);
    m_effectTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_effectTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_effectTable->horizontalHeader()->setStretchLastSection(true);
    m_effectTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_effectTable->setMinimumHeight(260);
    applyTableStyle(m_effectTable);
    cardLayout->addWidget(m_effectTable);

    contentLayout()->addWidget(card);
}

void EffectAnalysisPage::setupModelCompareCard()
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    card->setStyleSheet(QString(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: %3px; }")
        .arg(Brand::Card, Brand::Border).arg(Brand::RadiusLarge));

    auto* title = new QLabel(QStringLiteral("模型效果对比"));
    title->setObjectName("CardTitle");
    cardLayout->addWidget(title);

    auto* desc = new QLabel(QStringLiteral("不同模型的成功率、平均耗时与平均成本"));
    desc->setObjectName("CardDescription");
    cardLayout->addWidget(desc);

    m_modelTable = new QTableWidget(0, 4);
    m_modelTable->setHorizontalHeaderLabels(
        {QStringLiteral("模型"), QStringLiteral("成功率"),
         QStringLiteral("平均耗时"), QStringLiteral("平均成本")});
    m_modelTable->verticalHeader()->setVisible(false);
    m_modelTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_modelTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_modelTable->horizontalHeader()->setStretchLastSection(true);
    m_modelTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_modelTable->setMinimumHeight(200);
    applyTableStyle(m_modelTable);
    cardLayout->addWidget(m_modelTable);

    contentLayout()->addWidget(card);
}

void EffectAnalysisPage::setupParamRecommendCard()
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    card->setStyleSheet(QString(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: %3px; }")
        .arg(Brand::Card, Brand::Border).arg(Brand::RadiusLarge));

    auto* title = new QLabel(QStringLiteral("参数推荐"));
    title->setObjectName("CardTitle");
    cardLayout->addWidget(title);

    auto* desc = new QLabel(QStringLiteral("基于成功率最高的记录统计，推荐 temperature 与 maxTokens 组合"));
    desc->setObjectName("CardDescription");
    cardLayout->addWidget(desc);

    auto* row = new QHBoxLayout;
    row->setSpacing(32);

    auto* tempBox = new QVBoxLayout;
    tempBox->setSpacing(4);
    auto* tempTitle = new QLabel(QStringLiteral("推荐 Temperature"));
    tempTitle->setObjectName("MutedLabel");
    m_recommendTempLabel = new QLabel(QStringLiteral("—"));
    m_recommendTempLabel->setObjectName("StatValue");
    tempBox->addWidget(tempTitle);
    tempBox->addWidget(m_recommendTempLabel);
    row->addLayout(tempBox);

    auto* mtBox = new QVBoxLayout;
    mtBox->setSpacing(4);
    auto* mtTitle = new QLabel(QStringLiteral("推荐 Max Tokens"));
    mtTitle->setObjectName("MutedLabel");
    m_recommendMaxTokensLabel = new QLabel(QStringLiteral("—"));
    m_recommendMaxTokensLabel->setObjectName("StatValue");
    mtBox->addWidget(mtTitle);
    mtBox->addWidget(m_recommendMaxTokensLabel);
    row->addLayout(mtBox);

    row->addStretch();
    cardLayout->addLayout(row);

    m_recommendHintLabel = new QLabel(QStringLiteral("暂无足够数据生成推荐"));
    m_recommendHintLabel->setObjectName("MutedLabel");
    m_recommendHintLabel->setWordWrap(true);
    cardLayout->addWidget(m_recommendHintLabel);

    contentLayout()->addWidget(card);
}

void EffectAnalysisPage::applyTableStyle(QTableWidget* table)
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

void EffectAnalysisPage::refreshData()
{
    QList<GenerationRecord> records = DatabaseManager::instance().recentGenerations(200);

    // ---- 顶部统计卡片 ----
    int total = records.size();
    int successCount = 0;
    qint64 totalDuration = 0;
    int totalTokens = 0;
    for (const auto& r : records) {
        if (r.status == GenerationStatus::Success)
            ++successCount;
        totalDuration += r.durationMs;
        totalTokens += r.inputTokens + r.outputTokens;
    }

    m_cardTotalGen->setValue(QString::number(total));
    m_cardSuccessRate->setValue(successRateString(total, successCount));
    m_cardAvgDuration->setValue(total > 0 ? formatDuration(static_cast<int>(totalDuration / total))
                                          : QStringLiteral("—"));
    m_cardAvgTokens->setValue(total > 0 ? formatTokenCountE(totalTokens / total)
                                        : QStringLiteral("0"));

    // ---- 提示词名称映射 ----
    QList<Prompt> prompts = DatabaseManager::instance().allPrompts();
    QMap<QString, QString> promptNames;
    for (const auto& p : prompts)
        promptNames.insert(p.id, p.title);

    // ---- 按提示词分组统计 ----
    struct PromptStat {
        int total = 0;
        int success = 0;
        qint64 tokens = 0;
        qint64 duration = 0;
        double cost = 0.0;
    };
    QMap<QString, PromptStat> promptStats;

    for (const auto& r : records) {
        QString key = r.promptId.isEmpty() ? QStringLiteral("(未关联提示词)") : r.promptId;
        auto& s = promptStats[key];
        s.total++;
        if (r.status == GenerationStatus::Success)
            ++s.success;
        s.tokens += r.inputTokens + r.outputTokens;
        s.duration += r.durationMs;
        s.cost += r.cost > 0 ? r.cost
                             : CostCalculator::instance().calculate(r.modelId, r.inputTokens, r.outputTokens);
    }

    m_effectTable->setRowCount(promptStats.size());
    int row = 0;
    for (auto it = promptStats.begin(); it != promptStats.end(); ++it, ++row) {
        const auto& s = it.value();
        QString name = it.key();
        if (promptNames.contains(name))
            name = promptNames.value(name);

        double rate = s.total > 0 ? s.success * 100.0 / s.total : 0.0;
        m_effectTable->setItem(row, 0, new QTableWidgetItem(name));
        m_effectTable->setItem(row, 1, new QTableWidgetItem(QString::number(s.total)));
        m_effectTable->setItem(row, 2, new QTableWidgetItem(successRateString(s.total, s.success)));
        m_effectTable->setItem(row, 3, new QTableWidgetItem(
            s.total > 0 ? formatTokenCountE(static_cast<int>(s.tokens / s.total)) : QStringLiteral("0")));
        m_effectTable->setItem(row, 4, new QTableWidgetItem(
            s.total > 0 ? formatDuration(static_cast<int>(s.duration / s.total)) : QStringLiteral("—")));
        m_effectTable->setItem(row, 5, new QTableWidgetItem(
            CostCalculator::formatCost(s.total > 0 ? s.cost / s.total : 0.0, QStringLiteral("USD"))));
        m_effectTable->setItem(row, 6, new QTableWidgetItem(effectStatusString(rate)));
    }

    // ---- 按模型分组对比 ----
    struct ModelStat {
        int total = 0;
        int success = 0;
        qint64 duration = 0;
        double cost = 0.0;
    };
    QMap<QString, ModelStat> modelStats;

    for (const auto& r : records) {
        QString model = r.modelId.isEmpty() ? QStringLiteral("默认模型") : r.modelId;
        auto& s = modelStats[model];
        s.total++;
        if (r.status == GenerationStatus::Success)
            ++s.success;
        s.duration += r.durationMs;
        s.cost += r.cost > 0 ? r.cost
                             : CostCalculator::instance().calculate(r.modelId, r.inputTokens, r.outputTokens);
    }

    m_modelTable->setRowCount(modelStats.size());
    row = 0;
    for (auto it = modelStats.begin(); it != modelStats.end(); ++it, ++row) {
        const auto& s = it.value();
        m_modelTable->setItem(row, 0, new QTableWidgetItem(it.key()));
        m_modelTable->setItem(row, 1, new QTableWidgetItem(successRateString(s.total, s.success)));
        m_modelTable->setItem(row, 2, new QTableWidgetItem(
            s.total > 0 ? formatDuration(static_cast<int>(s.duration / s.total)) : QStringLiteral("—")));
        m_modelTable->setItem(row, 3, new QTableWidgetItem(
            CostCalculator::formatCost(s.total > 0 ? s.cost / s.total : 0.0, QStringLiteral("USD"))));
    }

    // ---- 参数推荐：按 (temperature, maxTokens) 分组找成功率最高 ----
    struct ParamStat {
        int total = 0;
        int success = 0;
    };
    QMap<QPair<double, int>, ParamStat> paramStats;
    for (const auto& r : records) {
        // 只统计有明确结果的调用（成功 / 失败）
        if (r.status != GenerationStatus::Success && r.status != GenerationStatus::Failed)
            continue;
        QPair<double, int> key(r.temperature, r.maxTokens);
        auto& s = paramStats[key];
        s.total++;
        if (r.status == GenerationStatus::Success)
            ++s.success;
    }

    double bestTemp = -1.0;
    int bestMaxTokens = -1;
    double bestRate = -1.0;
    int bestSamples = 0;
    for (auto it = paramStats.begin(); it != paramStats.end(); ++it) {
        const auto& s = it.value();
        if (s.total < 3) // 样本不足，跳过
            continue;
        double rate = s.success * 100.0 / s.total;
        if (rate > bestRate || (rate == bestRate && s.total > bestSamples)) {
            bestRate = rate;
            bestTemp = it.key().first;
            bestMaxTokens = it.key().second;
            bestSamples = s.total;
        }
    }

    if (bestRate >= 0.0 && bestSamples > 0) {
        m_recommendTempLabel->setText(QString::number(bestTemp, 'f', 2));
        m_recommendMaxTokensLabel->setText(QString::number(bestMaxTokens));
        m_recommendHintLabel->setText(QStringLiteral(
            "成功率最高的参数组合：temperature = %1，maxTokens = %2（成功率 %3%，样本 %4 次）")
            .arg(QString::number(bestTemp, 'f', 2))
            .arg(QString::number(bestMaxTokens))
            .arg(QString::number(bestRate, 'f', 1) + QStringLiteral("%"))
            .arg(QString::number(bestSamples)));
    } else {
        m_recommendTempLabel->setText(QStringLiteral("—"));
        m_recommendMaxTokensLabel->setText(QStringLiteral("—"));
        m_recommendHintLabel->setText(QStringLiteral("暂无足够数据生成推荐（每个参数组合至少需要 3 次调用）"));
    }
}