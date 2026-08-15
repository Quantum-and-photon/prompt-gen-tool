// DashboardPage.cpp — 仪表盘页面实现

#include "DashboardPage.h"
#include "widgets/StatCard.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/NavigationManager.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QFrame>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QMap>
#include <QDate>
#include <algorithm>

// ============================================================
//  TrendChartWidget — 生成趋势折线图
// ============================================================

TrendChartWidget::TrendChartWidget(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(200);
}

void TrendChartWidget::setData(const QVector<double>& data)
{
    m_data = data;
    update();
}

void TrendChartWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const int w = width();
    const int h = height();
    const int padL = 36;
    const int padR = 12;
    const int padT = 16;
    const int padB = 28;

    const int chartW = w - padL - padR;
    const int chartH = h - padT - padB;

    // 背景
    p.fillRect(rect(), QColor(Brand::Card));

    if (m_data.isEmpty())
        return;

    double maxVal = *std::max_element(m_data.begin(), m_data.end());
    double minVal = *std::min_element(m_data.begin(), m_data.end());
    if (maxVal == minVal) maxVal = minVal + 1.0;

    // 水平网格线 (4 条)
    p.setPen(QPen(QColor(Brand::Border), 1, Qt::DashLine));
    for (int i = 0; i <= 4; ++i) {
        int y = padT + chartH * i / 4;
        p.drawLine(padL, y, w - padR, y);
    }

    // Y 轴标签
    p.setPen(QColor(Brand::MutedForeground));
    QFont labelFont("Microsoft YaHei UI", 8);
    p.setFont(labelFont);
    for (int i = 0; i <= 4; ++i) {
        int y = padT + chartH * i / 4;
        double val = maxVal - (maxVal - minVal) * i / 4.0;
        p.drawText(QRect(0, y - 8, padL - 4, 16), Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(static_cast<int>(val)));
    }

    // X 轴日期标签 (每隔 5 天显示)
    int n = m_data.size();
    for (int i = 0; i < n; i += 5) {
        int x = padL + chartW * i / (n - 1);
        p.drawText(QRect(x - 20, h - padB + 4, 40, 16),
                   Qt::AlignCenter, QString("D%1").arg(i + 1));
    }

    // 计算点位
    QVector<QPointF> points;
    points.reserve(n);
    for (int i = 0; i < n; ++i) {
        double x = padL + chartW * i / (n - 1);
        double y = padT + chartH * (1.0 - (m_data[i] - minVal) / (maxVal - minVal));
        points.append(QPointF(x, y));
    }

    // 填充渐变区域
    QPainterPath fillPath;
    fillPath.moveTo(points[0].x(), padT + chartH);
    for (const auto& pt : points)
        fillPath.lineTo(pt);
    fillPath.lineTo(points.last().x(), padT + chartH);
    fillPath.closeSubpath();

    QLinearGradient grad(0, padT, 0, padT + chartH);
    grad.setColorAt(0.0, QColor(129, 140, 248, 80));
    grad.setColorAt(1.0, QColor(129, 140, 248, 0));
    p.fillPath(fillPath, QBrush(grad));

    // 折线
    QPainterPath linePath;
    linePath.moveTo(points[0]);
    for (int i = 1; i < points.size(); ++i)
        linePath.lineTo(points[i]);
    p.setPen(QPen(QColor(Brand::Primary), 2));
    p.setBrush(Qt::NoBrush);
    p.drawPath(linePath);

    // 数据点
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(Brand::Primary));
    for (int i = 0; i < n; ++i) {
        if (i % 3 == 0)
            p.drawEllipse(points[i], 2.5, 2.5);
    }
}

// ============================================================
//  DonutChartWidget — 模型使用分布环形图
// ============================================================

DonutChartWidget::DonutChartWidget(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(200);
}

void DonutChartWidget::setData(const QStringList& labels, const QVector<double>& values,
                               const QVector<QColor>& colors)
{
    m_labels = labels;
    m_values = values;
    m_colors = colors;
    update();
}

void DonutChartWidget::paintEvent(QPaintEvent*)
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

    // 绘制各段饼图
    p.setPen(Qt::NoPen);
    double startAngle = 90.0; // 从 12 点方向开始
    for (int i = 0; i < m_values.size(); ++i) {
        double span = -m_values[i] / total * 360.0; // 负值 = 顺时针
        p.setBrush(m_colors[i]);
        p.drawPie(pieRect, static_cast<int>(startAngle * 16),
                  static_cast<int>(span * 16));
        startAngle += span;
    }

    // 中心圆 (形成环形)
    p.setBrush(QColor(Brand::Card));
    p.setPen(Qt::NoPen);
    p.drawEllipse(center, innerR, innerR);

    // 中心文字
    p.setPen(QColor(Brand::Foreground));
    QFont centerFont("Microsoft YaHei UI", 10);
    centerFont.setBold(true);
    p.setFont(centerFont);
    p.drawText(QRectF(center.x() - innerR, center.y() - innerR - 4,
                      innerR * 2, innerR * 2),
               Qt::AlignCenter, QString::number(static_cast<int>(total)) + "\n总计");
    centerFont.setBold(false);
    centerFont.setPointSize(8);
    p.setFont(centerFont);
    p.setPen(QColor(Brand::MutedForeground));

    // 图例
    int legendX = donutX + donutSize + 20;
    int legendY = donutY + 8;
    int legendW = w - legendX - 12;

    QFont legendFont("Microsoft YaHei UI", 9);
    p.setFont(legendFont);

    for (int i = 0; i < m_labels.size(); ++i) {
        int y = legendY + i * 32;

        // 色块
        p.setBrush(m_colors[i]);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(legendX, y, 10, 10), 2, 2);

        // 标签
        p.setPen(QColor(Brand::Foreground));
        p.drawText(QRect(legendX + 16, y - 4, legendW - 50, 18),
                   Qt::AlignLeft | Qt::AlignVCenter, m_labels[i]);

        // 百分比
        double pct = m_values[i] / total * 100.0;
        p.setPen(QColor(Brand::MutedForeground));
        p.drawText(QRect(legendX + 16, y + 10, legendW - 50, 18),
                   Qt::AlignLeft | Qt::AlignVCenter,
                   QString::number(pct, 'f', 1) + "%");
    }
}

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

    QString formatTimeAgo(const QDateTime& dt)
    {
        if (!dt.isValid()) return "—";
        QDateTime now = QDateTime::currentDateTime();
        qint64 secs = dt.secsTo(now);
        if (secs < 60) return "刚刚";
        qint64 mins = secs / 60;
        if (mins < 60) return QString("%1 分钟前").arg(mins);
        qint64 hours = mins / 60;
        if (hours < 24) return QString("%1 小时前").arg(hours);
        qint64 days = hours / 24;
        if (days < 30) return QString("%1 天前").arg(days);
        return dt.toString("MM-dd HH:mm");
    }
}

// ============================================================
//  DashboardPage — 仪表盘页面
// ============================================================

DashboardPage::DashboardPage(QWidget* parent)
    : BasePage("仪表盘", parent)
{
    buildUI();
    refreshData();

    // Listen for data changes to auto-refresh
    connect(&AppContext::instance(), &AppContext::promptsChanged, this, [this]() { refreshData(); });
    connect(&AppContext::instance(), &AppContext::generationHistoryChanged, this, [this]() { refreshData(); });
}

void DashboardPage::buildUI()
{
    // 标题行
    auto* header = createHeaderRow("监控你的提示词生成活动、安全评分与模型用量");
    contentLayout()->addLayout(header);

    setupStatCards();
    setupCharts();
    setupRecentTable();
    setupQuickActions();

    contentLayout()->addStretch();
}

void DashboardPage::setupStatCards()
{
    auto* grid = new QGridLayout;
    grid->setSpacing(16);

    m_cardTotal  = new StatCard("library",       "提示词总数",     "—", "", true);
    m_cardToday  = new StatCard("sparkles",      "今日生成",       "—", "", true);
    m_cardSafety = new StatCard("shield-check",  "平均安全评分",   "—", "", true);
    m_cardTokens = new StatCard("cpu",           "本月 Token 用量", "—", "", true);

    grid->addWidget(m_cardTotal,  0, 0);
    grid->addWidget(m_cardToday,  0, 1);
    grid->addWidget(m_cardSafety, 0, 2);
    grid->addWidget(m_cardTokens, 0, 3);

    for (int c = 0; c < 4; ++c)
        grid->setColumnStretch(c, 1);

    contentLayout()->addLayout(grid);
}

void DashboardPage::setupCharts()
{
    auto* chartLayout = new QHBoxLayout;
    chartLayout->setSpacing(16);

    // --- 趋势图卡片 ---
    QVBoxLayout* trendLayout;
    auto* trendCard = createCard(trendLayout);

    auto* trendTitle = new QLabel("生成趋势（近 30 天）");
    trendTitle->setObjectName("CardTitle");
    trendLayout->addWidget(trendTitle);

    auto* trendDesc = new QLabel("每日提示词生成数量变化");
    trendDesc->setObjectName("CardDescription");
    trendLayout->addWidget(trendDesc);

    m_trendChart = new TrendChartWidget;
    trendLayout->addWidget(m_trendChart, 1);

    chartLayout->addWidget(trendCard, 3);

    // --- 模型分布环形图卡片 ---
    QVBoxLayout* donutLayout;
    auto* donutCard = createCard(donutLayout);

    auto* donutTitle = new QLabel("模型使用分布");
    donutTitle->setObjectName("CardTitle");
    donutLayout->addWidget(donutTitle);

    auto* donutDesc = new QLabel("各模型调用次数占比");
    donutDesc->setObjectName("CardDescription");
    donutLayout->addWidget(donutDesc);

    m_donutChart = new DonutChartWidget;
    donutLayout->addWidget(m_donutChart, 1);

    chartLayout->addWidget(donutCard, 2);

    contentLayout()->addLayout(chartLayout);
}

void DashboardPage::setupRecentTable()
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);

    auto* title = new QLabel("最近生成");
    title->setObjectName("CardTitle");
    cardLayout->addWidget(title);

    auto* desc = new QLabel("查看最近的提示词生成记录");
    desc->setObjectName("CardDescription");
    cardLayout->addWidget(desc);

    m_recentTable = new QTableWidget(0, 5);
    m_recentTable->setHorizontalHeaderLabels({"提示词名称", "模型", "类型", "状态", "时间"});
    m_recentTable->verticalHeader()->setVisible(false);
    m_recentTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_recentTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_recentTable->horizontalHeader()->setStretchLastSection(true);
    m_recentTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_recentTable->setMinimumHeight(280);

    cardLayout->addWidget(m_recentTable);
    contentLayout()->addWidget(card);

    // 双击表格行 → 跳转到提示词详情
    connect(m_recentTable, &QTableWidget::cellDoubleClicked, this, [](int, int) {
        NavigationManager::instance().navigateTo("page-prompt-detail");
    });
}

void DashboardPage::refreshData()
{
    auto& db = DatabaseManager::instance();

    // --- Stat cards ---
    // Total prompts
    int totalPrompts = db.promptCount();
    m_cardTotal->setValue(QString::number(totalPrompts));

    // Today's generations
    QList<GenerationRecord> recentGen = db.recentGenerations(200);
    QDate today = QDate::currentDate();
    int todayCount = 0;
    for (const auto& rec : recentGen) {
        if (rec.createdAt.isValid() && rec.createdAt.date() == today)
            ++todayCount;
    }
    m_cardToday->setValue(QString::number(todayCount));

    // Average security score
    QList<Prompt> allPrompts = db.allPrompts();
    int scoreSum = 0;
    int scoreCount = 0;
    for (const auto& p : allPrompts) {
        if (p.securityScore >= 0) {
            scoreSum += p.securityScore;
            ++scoreCount;
        }
    }
    int avgScore = scoreCount > 0 ? scoreSum / scoreCount : 0;
    m_cardSafety->setValue(scoreCount > 0 ? QString::number(avgScore) : "—");

    // Token usage (sum of inputTokens + outputTokens from recent 200)
    int totalTokens = 0;
    for (const auto& rec : recentGen) {
        totalTokens += rec.inputTokens + rec.outputTokens;
    }
    m_cardTokens->setValue(totalTokens > 0 ? formatTokens(totalTokens) : "0");

    // --- Trend chart (last 30 days) ---
    QMap<QDate, int> dailyCounts;
    for (int i = 29; i >= 0; --i)
        dailyCounts[today.addDays(-i)] = 0;
    for (const auto& rec : recentGen) {
        if (rec.createdAt.isValid()) {
            QDate d = rec.createdAt.date();
            if (dailyCounts.contains(d))
                dailyCounts[d] += 1;
        }
    }
    QVector<double> trendData;
    trendData.reserve(30);
    for (int i = 29; i >= 0; --i)
        trendData.append(static_cast<double>(dailyCounts.value(today.addDays(-i), 0)));
    m_trendChart->setData(trendData);

    // --- Donut chart (by modelId) ---
    QMap<QString, int> modelCounts;
    for (const auto& rec : recentGen) {
        if (!rec.modelId.isEmpty())
            modelCounts[rec.modelId] += 1;
    }
    QStringList donutLabels;
    QVector<double> donutValues;
    QVector<QColor> donutColors;
    QList<QColor> palette = {
        QColor("#818cf8"), QColor("#6366f1"), QColor("#a5b4fc"),
        QColor("#c7d2fe"), QColor("#e0e7ff"), QColor("#f59e0b"),
        QColor("#22c55e"), QColor("#ef4444")
    };
    int colorIdx = 0;
    for (auto it = modelCounts.begin(); it != modelCounts.end(); ++it) {
        donutLabels.append(it.key());
        donutValues.append(static_cast<double>(it.value()));
        donutColors.append(palette[colorIdx % palette.size()]);
        ++colorIdx;
    }
    m_donutChart->setData(donutLabels, donutValues, donutColors);

    // --- Recent table ---
    m_recentTable->setRowCount(0);
    QList<GenerationRecord> recent5 = db.recentGenerations(5);
    for (int i = 0; i < recent5.size(); ++i) {
        const auto& rec = recent5[i];
        m_recentTable->insertRow(i);

        // Look up prompt title
        QString promptTitle = "未知提示词";
        if (!rec.promptId.isEmpty()) {
            Prompt p = db.getPrompt(rec.promptId);
            if (!p.title.isEmpty())
                promptTitle = p.title;
        }

        m_recentTable->setItem(i, 0, new QTableWidgetItem(promptTitle));
        m_recentTable->setItem(i, 1, new QTableWidgetItem(rec.modelId.isEmpty() ? "—" : rec.modelId));

        // Type from prompt
        QString typeStr = "—";
        if (!rec.promptId.isEmpty()) {
            Prompt p = db.getPrompt(rec.promptId);
            typeStr = typeToString(p.type);
        }
        m_recentTable->setItem(i, 2, new QTableWidgetItem(typeStr));

        // Status with color
        auto* statusItem = new QTableWidgetItem(rec.statusString());
        QColor statusColor;
        switch (rec.status) {
        case GenerationStatus::Success:  statusColor = Brand::Success; break;
        case GenerationStatus::Failed:   statusColor = Brand::Error;   break;
        case GenerationStatus::Running:  statusColor = Brand::Warning; break;
        default:                          statusColor = Brand::MutedForeground; break;
        }
        statusItem->setForeground(statusColor);
        m_recentTable->setItem(i, 3, statusItem);

        m_recentTable->setItem(i, 4, new QTableWidgetItem(formatTimeAgo(rec.createdAt)));
    }

    if (recent5.isEmpty()) {
        m_recentTable->insertRow(0);
        auto* emptyItem = new QTableWidgetItem("暂无生成记录");
        emptyItem->setTextAlignment(Qt::AlignCenter);
        m_recentTable->setItem(0, 0, emptyItem);
        m_recentTable->setSpan(0, 0, 1, 5);
    }
}

void DashboardPage::setupQuickActions()
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);

    auto* title = new QLabel("快捷操作");
    title->setObjectName("CardTitle");
    cardLayout->addWidget(title);

    auto* btnLayout = new QHBoxLayout;
    btnLayout->setSpacing(16);

    // 快速生成
    auto* genBtn = new QPushButton;
    genBtn->setObjectName("PrimaryButton");
    genBtn->setCursor(Qt::PointingHandCursor);
    genBtn->setMinimumHeight(72);
    genBtn->setIcon(IconLoader::load("sparkles", 24, Brand::PrimaryFg));
    genBtn->setIconSize(QSize(24, 24));
    genBtn->setText("快速生成\n一键创建提示词");
    genBtn->setToolTip("快速生成提示词");

    // 安全检查
    auto* secBtn = new QPushButton;
    secBtn->setObjectName("SecondaryButton");
    secBtn->setCursor(Qt::PointingHandCursor);
    secBtn->setMinimumHeight(72);
    secBtn->setIcon(IconLoader::load("shield-check", 24, "#71717a"));
    secBtn->setIconSize(QSize(24, 24));
    secBtn->setText("安全检查\n检测提示词安全性");
    secBtn->setToolTip("一键安全检查");

    // 批量操作
    auto* batchBtn = new QPushButton;
    batchBtn->setObjectName("SecondaryButton");
    batchBtn->setCursor(Qt::PointingHandCursor);
    batchBtn->setMinimumHeight(72);
    batchBtn->setIcon(IconLoader::load("layers", 24, "#71717a"));
    batchBtn->setIconSize(QSize(24, 24));
    batchBtn->setText("批量操作\n批量生成与管理");
    batchBtn->setToolTip("批量操作");

    // 快捷操作导航
    connect(genBtn, &QPushButton::clicked, this, []() {
        NavigationManager::instance().navigateTo("page-workspace");
    });
    connect(secBtn, &QPushButton::clicked, this, []() {
        NavigationManager::instance().navigateTo("page-security");
    });
    connect(batchBtn, &QPushButton::clicked, this, []() {
        NavigationManager::instance().navigateTo("page-batch");
    });

    btnLayout->addWidget(genBtn);
    btnLayout->addWidget(secBtn);
    btnLayout->addWidget(batchBtn);

    cardLayout->addLayout(btnLayout);
    contentLayout()->addWidget(card);
}
