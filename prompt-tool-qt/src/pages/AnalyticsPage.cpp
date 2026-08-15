// AnalyticsPage.cpp — 数据分析页面实现

#include "AnalyticsPage.h"
#include "widgets/StatCard.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"
#include "core/ExportService.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QFrame>
#include <QPushButton>
#include <QComboBox>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QPainter>
#include <QPainterPath>
#include <QFileDialog>
#include <QMap>
#include <QDate>
#include <algorithm>

// ============================================================
//  Helpers
// ============================================================

static QString formatTokenCount(int count)
{
    if (count >= 1000000)
        return QString::number(count / 1000000.0, 'f', 1) + "M";
    if (count >= 1000)
        return QString::number(count / 1000.0, 'f', 1) + "K";
    return QString::number(count);
}

static QString promptTypeString(PromptType type)
{
    switch (type) {
    case PromptType::Text:     return "文本";
    case PromptType::Image:    return "图片";
    case PromptType::Video:    return "视频";
    case PromptType::Audio:    return "音频";
    case PromptType::Software: return "软件";
    }
    return "未知";
}

static const QVector<QColor> kChartColors = {
    QColor("#818cf8"), QColor("#6366f1"), QColor("#a5b4fc"),
    QColor("#7c83f8"), QColor("#5b5bf0"), QColor("#9ba8fc")
};

// ============================================================
//  BarChartWidget — 生成趋势柱状图
// ============================================================

BarChartWidget::BarChartWidget(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(220);
}

void BarChartWidget::setData(const QStringList& labels, const QVector<double>& values)
{
    m_labels = labels;
    m_values = values;
    update();
}

void BarChartWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const int w = width();
    const int h = height();
    const int padL = 40;
    const int padR = 12;
    const int padT = 16;
    const int padB = 32;

    const int chartW = w - padL - padR;
    const int chartH = h - padT - padB;

    // 背景
    p.fillRect(rect(), QColor(Brand::Card));

    if (m_values.isEmpty())
        return;

    double maxVal = *std::max_element(m_values.begin(), m_values.end());
    if (maxVal <= 0) maxVal = 1.0;

    // 水平网格线 (4 条)
    p.setPen(QPen(QColor(Brand::Border), 1, Qt::DashLine));
    for (int i = 0; i <= 4; ++i) {
        int y = padT + chartH * i / 4;
        p.drawLine(padL, y, w - padR, y);
    }

    // Y 轴标签
    p.setPen(QColor(Brand::MutedForeground));
    QFont labelFont(QStringLiteral("Microsoft YaHei UI"), 8);
    p.setFont(labelFont);
    for (int i = 0; i <= 4; ++i) {
        int y = padT + chartH * i / 4;
        double val = maxVal * (4 - i) / 4.0;
        p.drawText(QRect(0, y - 8, padL - 4, 16),
                   Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(static_cast<int>(val)));
    }

    // 柱子
    const int n = m_values.size();
    const int slot = chartW / n;
    const int barW = qMax(12, slot * 2 / 3);
    const double radius = 4.0;

    for (int i = 0; i < n; ++i) {
        double ratio = m_values[i] / maxVal;
        int barH = static_cast<int>(chartH * ratio);
        int x = padL + slot * i + (slot - barW) / 2;
        int y = padT + chartH - barH;

        // 主体柱子 (Brand::Primary)
        QPainterPath barPath;
        QRectF barRect(x, y, barW, barH);
        barPath.addRoundedRect(barRect, radius, radius);
        p.fillPath(barPath, QColor(Brand::Primary));

        // X 轴日期标签
        p.setPen(QColor(Brand::MutedForeground));
        p.drawText(QRect(padL + slot * i, h - padB + 4, slot, 16),
                   Qt::AlignCenter, m_labels.value(i));
    }
}

// ============================================================
//  AnalyticsDonutWidget — 模型使用分布环形图 + 右侧图例
// ============================================================

AnalyticsDonutWidget::AnalyticsDonutWidget(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(220);
}

void AnalyticsDonutWidget::setData(const QStringList& labels, const QVector<double>& values,
                                   const QVector<int>& counts, const QVector<QColor>& colors)
{
    m_labels = labels;
    m_values = values;
    m_counts = counts;
    m_colors = colors;
    update();
}

void AnalyticsDonutWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const int w = width();
    const int h = height();

    p.fillRect(rect(), QColor(Brand::Card));

    if (m_values.isEmpty())
        return;

    // 环形图位于左侧，图例位于右侧
    const int donutSize = qMin(h - 24, w / 2);
    const int donutX = 12;
    const int donutY = (h - donutSize) / 2;

    QRectF pieRect(donutX, donutY, donutSize, donutSize);
    const int outerR = donutSize / 2;
    const int innerR = outerR * 0.62;
    QPointF center(donutX + outerR, donutY + outerR);

    double total = 0;
    for (double v : m_values) total += v;
    if (total <= 0) total = 1.0;

    // 绘制各段
    p.setPen(Qt::NoPen);
    double startAngle = 90.0;
    for (int i = 0; i < m_values.size(); ++i) {
        double span = -m_values[i] / total * 360.0;
        p.setBrush(m_colors[i]);
        p.drawPie(pieRect, static_cast<int>(startAngle * 16),
                  static_cast<int>(span * 16));
        startAngle += span;
    }

    // 中心圆形成环形
    p.setBrush(QColor(Brand::Card));
    p.setPen(Qt::NoPen);
    p.drawEllipse(center, innerR, innerR);

    // 中心文字
    p.setPen(QColor(Brand::Foreground));
    QFont centerFont(QStringLiteral("Microsoft YaHei UI"), 10);
    centerFont.setBold(true);
    p.setFont(centerFont);
    p.drawText(QRectF(center.x() - innerR, center.y() - innerR - 4,
                      innerR * 2, innerR * 2),
               Qt::AlignCenter, QString::number(static_cast<int>(total)) + "\n总调用");

    // 右侧图例：占比 + 数量
    int legendX = donutX + donutSize + 20;
    int legendY = donutY + 8;
    int legendW = w - legendX - 12;

    QFont legendFont(QStringLiteral("Microsoft YaHei UI"), 9);
    QFont valueFont(QStringLiteral("Microsoft YaHei UI"), 8);
    p.setFont(legendFont);

    for (int i = 0; i < m_labels.size(); ++i) {
        int y = legendY + i * 40;

        // 色块
        p.setBrush(m_colors[i]);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(legendX, y, 10, 10), 2, 2);

        // 模型名称
        p.setPen(QColor(Brand::Foreground));
        p.setFont(legendFont);
        p.drawText(QRect(legendX + 16, y - 4, legendW - 50, 18),
                   Qt::AlignLeft | Qt::AlignVCenter, m_labels[i]);

        // 百分比 + 数量
        double pct = m_values[i] / total * 100.0;
        p.setPen(QColor(Brand::MutedForeground));
        p.setFont(valueFont);
        p.drawText(QRect(legendX + 16, y + 12, legendW - 50, 18),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   QString::number(pct, 'f', 1) + "%  ·  " +
                   QString::number(m_counts.value(i)) + " 次");
    }
}

// ============================================================
//  HorizontalBarChartWidget — 类型分布水平柱状图
// ============================================================

HorizontalBarChartWidget::HorizontalBarChartWidget(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(200);
}

void HorizontalBarChartWidget::setData(const QStringList& labels,
                                       const QVector<double>& values,
                                       const QVector<QColor>& colors)
{
    m_labels = labels;
    m_values = values;
    m_colors = colors;
    update();
}

void HorizontalBarChartWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const int w = width();
    const int h = height();
    const int padL = 64;
    const int padR = 56;
    const int padT = 12;
    const int padB = 12;

    const int chartW = w - padL - padR;
    const int chartH = h - padT - padB;

    p.fillRect(rect(), QColor(Brand::Card));

    if (m_values.isEmpty())
        return;

    double maxVal = *std::max_element(m_values.begin(), m_values.end());
    if (maxVal <= 0) maxVal = 1.0;

    const int n = m_values.size();
    const int rowH = chartH / n;
    const int barH = qMax(14, rowH * 2 / 3);

    QFont labelFont(QStringLiteral("Microsoft YaHei UI"), 9);
    QFont valueFont(QStringLiteral("Microsoft YaHei UI"), 9);
    valueFont.setBold(true);

    for (int i = 0; i < n; ++i) {
        int y = padT + rowH * i + (rowH - barH) / 2;
        double ratio = m_values[i] / maxVal;
        int barW = static_cast<int>(chartW * ratio);

        // 类型名称（左侧）
        p.setPen(QColor(Brand::Foreground));
        p.setFont(labelFont);
        p.drawText(QRect(0, y - 2, padL - 8, barH + 4),
                   Qt::AlignRight | Qt::AlignVCenter, m_labels.value(i));

        // 背景轨道
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(Brand::Muted));
        p.drawRoundedRect(QRectF(padL, y, chartW, barH), barH / 2.0, barH / 2.0);

        // 实心柱
        QColor c = (i < m_colors.size()) ? m_colors[i] : QColor(Brand::Primary);
        p.setBrush(c);
        p.drawRoundedRect(QRectF(padL, y, barW, barH), barH / 2.0, barH / 2.0);

        // 数值（右侧）
        p.setPen(QColor(Brand::Foreground));
        p.setFont(valueFont);
        p.drawText(QRect(padL + chartW + 8, y - 2, padR - 8, barH + 4),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   QString::number(static_cast<int>(m_values[i])));
    }
}

// ============================================================
//  AnalyticsPage — 数据分析页面
// ============================================================

AnalyticsPage::AnalyticsPage(QWidget* parent)
    : BasePage("数据分析", parent)
{
    buildUI();
}

void AnalyticsPage::buildUI()
{
    // 标题行：标题 + 描述 + 时间范围下拉 + 导出按钮
    auto* header = createHeaderRow("监控提示词生成趋势、模型用量与类型分布");

    m_rangeCombo = new QComboBox;
    m_rangeCombo->addItems({"近 7 天", "近 30 天", "近 90 天"});
    m_rangeCombo->setObjectName("FilterCombo");
    header->addWidget(m_rangeCombo);

    auto* exportBtn = createSecondaryButton("导出报告", "download");
    header->addWidget(exportBtn);

    contentLayout()->addLayout(header);

    setupStatCards();
    setupTrendChart();
    setupModelDistribution();
    setupTypeDistribution();
    setupDetailTable();

    contentLayout()->addStretch();

    // 导出按钮：导出生成历史
    connect(exportBtn, &QPushButton::clicked, this, [this]() {
        QString filePath = QFileDialog::getSaveFileName(
            this, "导出分析报告",
            QStringLiteral("analytics_report.json"),
            "JSON Files (*.json);;Markdown Files (*.md);;Text Files (*.txt)");
        if (filePath.isEmpty())
            return;

        auto records = DatabaseManager::instance().recentGenerations(500);
        QString format = QStringLiteral("json");
        if (filePath.endsWith(QStringLiteral(".md"), Qt::CaseInsensitive))
            format = QStringLiteral("markdown");
        else if (filePath.endsWith(QStringLiteral(".txt"), Qt::CaseInsensitive))
            format = QStringLiteral("txt");

        ExportService::instance().exportHistory(records, filePath, format);
    });
}

void AnalyticsPage::setupStatCards()
{
    auto* grid = new QGridLayout;
    grid->setSpacing(16);

    // 从数据库获取真实统计数据
    QList<Prompt> prompts = DatabaseManager::instance().allPrompts();
    QList<GenerationRecord> records = DatabaseManager::instance().recentGenerations(500);

    int totalPrompts = prompts.size();
    int totalGenerations = DatabaseManager::instance().generationCount();

    // Token 总消耗
    int totalTokens = 0;
    for (const auto& r : records)
        totalTokens += r.inputTokens + r.outputTokens;

    // 总费用
    double totalCost = DatabaseManager::instance().totalCost();

    // 平均安全评分
    int avgSecurityScore = 0;
    int scoredCount = 0;
    for (const auto& p : prompts) {
        if (p.securityScore >= 0) {
            avgSecurityScore += p.securityScore;
            ++scoredCount;
        }
    }
    if (scoredCount > 0)
        avgSecurityScore /= scoredCount;

    m_cardTotal   = new StatCard("library",      "总提示词数",   QString::number(totalPrompts));
    m_cardSafety  = new StatCard("shield-check",  "平均安全评分", scoredCount > 0 ? QString::number(avgSecurityScore) : QStringLiteral("—"));
    m_cardTokens  = new StatCard("cpu",           "Token 总消耗", formatTokenCount(totalTokens));
    m_cardLatency = new StatCard("clock",         "总费用",       QString("¥ %1").arg(QString::number(totalCost, 'f', 2)));

    grid->addWidget(m_cardTotal,   0, 0);
    grid->addWidget(m_cardSafety,  0, 1);
    grid->addWidget(m_cardTokens,  0, 2);
    grid->addWidget(m_cardLatency, 0, 3);

    for (int c = 0; c < 4; ++c)
        grid->setColumnStretch(c, 1);

    contentLayout()->addLayout(grid);
}

void AnalyticsPage::setupTrendChart()
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);

    auto* title = new QLabel("生成趋势");
    title->setObjectName("CardTitle");
    cardLayout->addWidget(title);

    auto* desc = new QLabel("每日提示词生成数量（近 7 天）");
    desc->setObjectName("CardDescription");
    cardLayout->addWidget(desc);

    // 从生成记录中按日期分组统计
    QList<GenerationRecord> records = DatabaseManager::instance().recentGenerations(500);

    QDate today = QDate::currentDate();
    QStringList labels;
    QVector<double> values;

    // 初始化近 7 天的数据
    for (int i = 6; i >= 0; --i) {
        QDate date = today.addDays(-i);
        labels << date.toString("MM/dd");
        values << 0.0;
    }

    // 统计每日生成数量
    for (const auto& r : records) {
        QDate recordDate = r.createdAt.date();
        if (recordDate >= today.addDays(-6) && recordDate <= today) {
            QString dateStr = recordDate.toString("MM/dd");
            int idx = labels.indexOf(dateStr);
            if (idx >= 0)
                values[idx] += 1.0;
        }
    }

    auto* chart = new BarChartWidget;
    chart->setData(labels, values);
    cardLayout->addWidget(chart, 1);

    contentLayout()->addWidget(card);
}

void AnalyticsPage::setupModelDistribution()
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);

    auto* title = new QLabel("模型使用分布");
    title->setObjectName("CardTitle");
    cardLayout->addWidget(title);

    auto* desc = new QLabel("各模型调用次数占比与数量");
    desc->setObjectName("CardDescription");
    cardLayout->addWidget(desc);

    // 从生成记录中按模型分组统计
    QList<GenerationRecord> records = DatabaseManager::instance().recentGenerations(500);
    QMap<QString, int> modelCounts;
    for (const auto& r : records) {
        QString model = r.modelId.isEmpty() ? QStringLiteral("默认模型") : r.modelId;
        modelCounts[model]++;
    }

    QStringList labels;
    QVector<double> values;
    QVector<int> counts;
    QVector<QColor> colors;

    int colorIdx = 0;
    for (auto it = modelCounts.begin(); it != modelCounts.end(); ++it) {
        labels << it.key();
        values << static_cast<double>(it.value());
        counts << it.value();
        colors << kChartColors[colorIdx % kChartColors.size()];
        ++colorIdx;
    }

    auto* chart = new AnalyticsDonutWidget;
    chart->setData(labels, values, counts, colors);
    cardLayout->addWidget(chart, 1);

    contentLayout()->addWidget(card);
}

void AnalyticsPage::setupTypeDistribution()
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);

    auto* title = new QLabel("类型分布");
    title->setObjectName("CardTitle");
    cardLayout->addWidget(title);

    auto* desc = new QLabel("各类内容生成数量占比");
    desc->setObjectName("CardDescription");
    cardLayout->addWidget(desc);

    // 从所有提示词中按类型分组统计
    QList<Prompt> prompts = DatabaseManager::instance().allPrompts();
    QMap<PromptType, int> typeCounts;
    for (const auto& p : prompts) {
        typeCounts[p.type]++;
    }

    QStringList labels;
    QVector<double> values;
    QVector<QColor> colors;

    // 按枚举顺序遍历，只显示有数据的类型
    const PromptType types[] = {PromptType::Text, PromptType::Image,
                                PromptType::Video, PromptType::Audio,
                                PromptType::Software};
    int colorIdx = 0;
    for (PromptType t : types) {
        if (typeCounts.value(t, 0) > 0) {
            labels << promptTypeString(t);
            values << static_cast<double>(typeCounts.value(t));
            colors << kChartColors[colorIdx % kChartColors.size()];
            ++colorIdx;
        }
    }

    auto* chart = new HorizontalBarChartWidget;
    chart->setData(labels, values, colors);
    cardLayout->addWidget(chart, 1);

    contentLayout()->addWidget(card);
}

void AnalyticsPage::setupDetailTable()
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);

    auto* title = new QLabel("热门提示词 Top 5");
    title->setObjectName("CardTitle");
    cardLayout->addWidget(title);

    auto* desc = new QLabel("使用次数最多的 5 个提示词");
    desc->setObjectName("CardDescription");
    cardLayout->addWidget(desc);

    m_detailTable = new QTableWidget(0, 6);
    m_detailTable->setHorizontalHeaderLabels(
        {"提示词名称", "类型", "使用次数", "安全评分", "标签", "更新时间"});
    m_detailTable->verticalHeader()->setVisible(false);
    m_detailTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_detailTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_detailTable->horizontalHeader()->setStretchLastSection(true);
    m_detailTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_detailTable->setMinimumHeight(260);

    // 从所有提示词中按使用次数排序，取前 5
    QList<Prompt> prompts = DatabaseManager::instance().allPrompts();
    std::sort(prompts.begin(), prompts.end(), [](const Prompt& a, const Prompt& b) {
        return a.usageCount > b.usageCount;
    });

    int topN = qMin(5, prompts.size());
    m_detailTable->setRowCount(topN);

    for (int i = 0; i < topN; ++i) {
        const Prompt& p = prompts[i];
        m_detailTable->setItem(i, 0, new QTableWidgetItem(p.title));
        m_detailTable->setItem(i, 1, new QTableWidgetItem(promptTypeString(p.type)));
        m_detailTable->setItem(i, 2, new QTableWidgetItem(QString::number(p.usageCount)));
        m_detailTable->setItem(i, 3, new QTableWidgetItem(
            p.securityScore >= 0 ? QString::number(p.securityScore) : QStringLiteral("—")));
        m_detailTable->setItem(i, 4, new QTableWidgetItem(p.tags.join(", ")));
        m_detailTable->setItem(i, 5, new QTableWidgetItem(
            p.updatedAt.toString("yyyy-MM-dd HH:mm")));
    }

    cardLayout->addWidget(m_detailTable);
    contentLayout()->addWidget(card);
}
