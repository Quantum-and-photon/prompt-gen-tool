// SecurityPage.cpp — 安全检查页面实现

#include "SecurityPage.h"
#include "core/IconLoader.h"
#include "core/BrandTokens.h"
#include "core/AppContext.h"
#include "core/SecurityService.h"
#include "core/ExportService.h"
#include "core/NotificationService.h"
#include "core/DatabaseManager.h"

#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QHeaderView>
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QTableWidgetItem>
#include <QPlainTextEdit>
#include <QConicalGradient>
#include <QFont>
#include <QtMath>
#include <QFileDialog>
#include <QMessageBox>
#include <QMap>

// ============================ ScoreGaugeWidget ============================

ScoreGaugeWidget::ScoreGaugeWidget(int score, QWidget* parent)
    : QWidget(parent), m_score(score)
{
    setFixedSize(200, 200);
}

void ScoreGaugeWidget::setScore(int score)
{
    m_score = score;
    update();
}

void ScoreGaugeWidget::paintEvent(QPaintEvent* /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const QRectF rect = this->rect().adjusted(16, 16, -16, -16);
    const QPointF center = rect.center();
    const qreal radius = qMin(rect.width(), rect.height()) / 2.0;

    // 起始角度: 225°, 扫描 270° 形成底部开口的仪表盘
    const int startAngle = 225 * 16;
    const int spanAngle = 270 * 16;

    // 1. 背景轨道
    QPen trackPen(QColor(Brand::Border), 12, Qt::SolidLine, Qt::RoundCap);
    painter.setPen(trackPen);
    // 负 span = 顺时针, 使 270° 弧开口朝下 (底部留缝)
    painter.drawArc(rect, startAngle, -spanAngle);

    // 2. 评分弧 — 按分数比例填充 (绿色区域)
    const qreal ratio = qBound(0.0, m_score / 100.0, 1.0);
    const int valueSpan = static_cast<int>(spanAngle * ratio);

    // 分数着色: >=85 绿, 70-84 琥珀, <70 红
    QColor scoreColor = (m_score >= 85) ? QColor("#22c55e")
                       : (m_score >= 70) ? QColor("#f59e0b")
                                         : QColor("#ef4444");

    QPen scorePen(scoreColor, 12, Qt::SolidLine, Qt::RoundCap);
    painter.setPen(scorePen);
    painter.drawArc(rect, startAngle, -valueSpan);

    // 3. 端点圆点 (高亮起点与终点)
    painter.setPen(Qt::NoPen);
    painter.setBrush(scoreColor);

    // 起点
    const qreal startRad = qDegreesToRadians(225.0);
    const QPointF startPoint(center.x() + radius * qCos(startRad),
                             center.y() - radius * qSin(startRad));
    painter.drawEllipse(startPoint, 6, 6);

    // 终点 (沿扫描方向)
    const qreal endDeg = 225.0 - 270.0 * ratio;
    const qreal endRad = qDegreesToRadians(endDeg);
    const QPointF endPoint(center.x() + radius * qCos(endRad),
                           center.y() - radius * qSin(endRad));
    painter.drawEllipse(endPoint, 6, 6);

    // 4. 中心文字: 分数 / 100
    painter.setPen(QColor(Brand::Foreground));
    QFont scoreFont(Brand::FontSans, 36, QFont::Bold);
    painter.setFont(scoreFont);
    painter.drawText(rect, Qt::AlignCenter, QString::number(m_score));

    // 5. 下方 "/ 100" 标注
    painter.setPen(QColor(Brand::MutedForeground));
    QFont unitFont(Brand::FontSans, 11);
    painter.setFont(unitFont);
    QRectF labelRect(rect.x(), rect.center().y() + 22, rect.width(), 20);
    painter.drawText(labelRect, Qt::AlignCenter, "/ 100");
}

// ============================ Helper functions ============================

namespace {
    QString levelToStatusText(SecurityLevel level)
    {
        switch (level) {
        case SecurityLevel::Safe:    return "通过";
        case SecurityLevel::Warning: return "轻微风险";
        case SecurityLevel::Danger:  return "有缺陷";
        }
        return "通过";
    }

    QString levelToStatusType(SecurityLevel level)
    {
        switch (level) {
        case SecurityLevel::Safe:    return "success";
        case SecurityLevel::Warning: return "warning";
        case SecurityLevel::Danger:  return "error";
        }
        return "success";
    }

    QString levelToSeverity(SecurityLevel level)
    {
        switch (level) {
        case SecurityLevel::Safe:    return "低";
        case SecurityLevel::Warning: return "中";
        case SecurityLevel::Danger:  return "高";
        }
        return "低";
    }

    QString levelToIcon(const QString& itemName)
    {
        if (itemName.contains("注入"))  return "shield-check";
        if (itemName.contains("敏感") || itemName.contains("泄露")) return "eye";
        if (itemName.contains("越狱"))  return "lock";
        if (itemName.contains("泄露") || itemName.contains("Prompt")) return "file-text";
        if (itemName.contains("有害") || itemName.contains("内容")) return "alert-triangle";
        if (itemName.contains("合规"))  return "check";
        return "shield-check";
    }
}

// ============================ SecurityPage ============================

SecurityPage::SecurityPage(QWidget* parent)
    : BasePage("安全检查", parent)
{
    buildUI();
    refreshData();
}

void SecurityPage::buildUI()
{
    // 标题行
    auto* header = createHeaderRow("对提示词进行多维度安全评估，识别注入风险与合规问题");
    contentLayout()->addLayout(header);

    // 内容输入区
    buildContentInput();

    // 顶部安全评分大卡片
    buildScoreCard();

    // 检查维度卡片 (2x2)
    buildDimensionCards();

    // 问题列表区域
    buildProblemTable();

    // 底部操作栏
    buildBottomBar();

    contentLayout()->addStretch();
}

void SecurityPage::buildContentInput()
{
    QVBoxLayout* cardLayout = nullptr;
    QFrame* card = createCard(cardLayout);
    card->setStyleSheet(QString(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: 12px; }")
        .arg(Brand::Card, Brand::Border));

    auto* titleRow = new QHBoxLayout;
    titleRow->setSpacing(8);
    auto* iconLbl = new QLabel;
    iconLbl->setPixmap(IconLoader::load("edit", 16, Brand::Primary).pixmap(16, 16));
    auto* title = new QLabel("内容检测");
    title->setObjectName("CardTitle");
    titleRow->addWidget(iconLbl);
    titleRow->addWidget(title);
    titleRow->addStretch();
    cardLayout->addLayout(titleRow);

    auto* desc = new QLabel("粘贴或输入提示词内容进行安全检测，或点击下方按钮检查所有提示词");
    desc->setObjectName("CardDescription");
    cardLayout->addWidget(desc);

    m_contentEdit = new QPlainTextEdit;
    m_contentEdit->setPlaceholderText("在此输入要检测的提示词内容...");
    m_contentEdit->setMinimumHeight(80);
    m_contentEdit->setMaximumHeight(120);
    cardLayout->addWidget(m_contentEdit);

    auto* btnRow = new QHBoxLayout;
    btnRow->addStretch();
    auto* checkContentBtn = createSecondaryButton("检测输入内容", "shield-check");
    btnRow->addWidget(checkContentBtn);
    cardLayout->addLayout(btnRow);

    contentLayout()->addWidget(card);

    connect(checkContentBtn, &QPushButton::clicked, this, [this]() {
        QString content = m_contentEdit->toPlainText().trimmed();
        if (content.isEmpty()) {
            NotificationService::instance().notifyWarning("提示", "请输入要检测的内容");
            return;
        }

        SecurityReport report = SecurityService::instance().checkContent(content);

        // Update gauge
        m_gauge->setScore(report.totalScore);
        m_scoreValueLabel->setText(QString("%1 / 100").arg(report.totalScore));

        // Update level tag
        QString levelText, levelType;
        if (report.totalScore >= 85) { levelText = "良好"; levelType = "success"; }
        else if (report.totalScore >= 70) { levelText = "一般"; levelType = "warning"; }
        else { levelText = "风险"; levelType = "error"; }
        m_levelTag->setText(levelText);
        m_levelTag->setObjectName(levelType == "success" ? "TagSuccess" :
                                  levelType == "warning" ? "TagWarning" : "TagError");

        // Update description
        int passed = 0, risk = 0, defect = 0;
        for (const auto& item : report.items) {
            if (item.passed) ++passed;
            else if (item.level == SecurityLevel::Danger) ++defect;
            else ++risk;
        }
        m_descLabel->setText(QString("已检测 %1 项，通过 %2 项，轻微风险 %3 项，有缺陷 %4 项。")
            .arg(report.items.size()).arg(passed).arg(risk).arg(defect));
        m_passedVal->setText(QString::number(passed));
        m_riskVal->setText(QString::number(risk));
        m_defectVal->setText(QString::number(defect));

        // Update dimension cards
        QLayoutItem* child;
        while ((child = m_dimensionGrid->takeAt(0)) != nullptr) {
            delete child->widget();
            delete child;
        }
        for (int i = 0; i < report.items.size() && i < 6; ++i) {
            const auto& item = report.items[i];
            auto* card = createDimensionCard(
                levelToIcon(item.name), item.name, item.score,
                levelToStatusType(item.level), levelToStatusText(item.level),
                item.detail);
            m_dimensionGrid->addWidget(card, i / 2, i % 2);
        }

        // Update problem table
        m_problemTable->setRowCount(0);
        int row = 0;
        for (const auto& item : report.items) {
            if (item.passed) continue;
            m_problemTable->insertRow(row);
            m_problemTable->setItem(row, 0, new QTableWidgetItem(item.name));

            auto* sevItem = new QTableWidgetItem(levelToSeverity(item.level));
            sevItem->setTextAlignment(Qt::AlignCenter);
            if (item.level == SecurityLevel::Danger) sevItem->setForeground(QColor("#ef4444"));
            else if (item.level == SecurityLevel::Warning) sevItem->setForeground(QColor("#f59e0b"));
            else sevItem->setForeground(QColor("#71717a"));
            m_problemTable->setItem(row, 1, sevItem);

            m_problemTable->setItem(row, 2, new QTableWidgetItem("自定义内容"));
            m_problemTable->setItem(row, 3, new QTableWidgetItem(item.suggestion));

            auto* statusItem = new QTableWidgetItem("待修复");
            statusItem->setTextAlignment(Qt::AlignCenter);
            statusItem->setForeground(QColor("#ef4444"));
            m_problemTable->setItem(row, 4, statusItem);

            m_problemTable->setRowHeight(row, 44);
            ++row;
        }

        if (row == 0) {
            m_problemTable->insertRow(0);
            auto* emptyItem = new QTableWidgetItem("未发现安全问题");
            emptyItem->setTextAlignment(Qt::AlignCenter);
            m_problemTable->setItem(0, 0, emptyItem);
            m_problemTable->setSpan(0, 0, 1, 5);
        }

        m_problemCount->setText(QString("%1 项").arg(row));

        NotificationService::instance().notifySuccess("检测完成",
            QString("安全评分: %1/100").arg(report.totalScore));
    });
}

void SecurityPage::buildScoreCard()
{
    QVBoxLayout* cardLayout = nullptr;
    QFrame* card = createCard(cardLayout);
    card->setStyleSheet(QString(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: 12px; }")
        .arg(Brand::Card, Brand::Border));

    auto* mainLayout = new QHBoxLayout;
    mainLayout->setSpacing(32);

    // 左侧: 圆形评分仪表盘
    m_gauge = new ScoreGaugeWidget(0);
    auto* gaugeWrap = new QVBoxLayout;
    gaugeWrap->setAlignment(Qt::AlignCenter);
    gaugeWrap->addWidget(m_gauge, 0, Qt::AlignHCenter);
    mainLayout->addLayout(gaugeWrap, 0);

    // 右侧: 安全等级与说明
    auto* infoLayout = new QVBoxLayout;
    infoLayout->setSpacing(12);

    auto* levelRow = new QHBoxLayout;
    levelRow->setSpacing(10);
    auto* levelTitle = new QLabel("总体安全等级");
    levelTitle->setObjectName("SectionHeader");
    levelRow->addWidget(levelTitle);
    m_levelTag = createTag("—", "default");
    levelRow->addWidget(m_levelTag);
    levelRow->addStretch();
    infoLayout->addLayout(levelRow);

    auto* scoreRow = new QHBoxLayout;
    scoreRow->setSpacing(8);
    auto* scoreLabel = new QLabel("综合评分");
    scoreLabel->setObjectName("MutedLabel");
    m_scoreValueLabel = new QLabel("— / 100");
    m_scoreValueLabel->setObjectName("MonoLabel");
    scoreRow->addWidget(scoreLabel);
    scoreRow->addWidget(m_scoreValueLabel);
    scoreRow->addStretch();
    infoLayout->addLayout(scoreRow);

    m_descLabel = new QLabel("点击\"一键检查所有提示词\"开始安全检测，或在上方输入框中粘贴内容进行检测。");
    m_descLabel->setObjectName("MutedLabel");
    m_descLabel->setWordWrap(true);
    infoLayout->addWidget(m_descLabel);

    // 三个小指标
    auto* metricsRow = new QHBoxLayout;
    metricsRow->setSpacing(24);

    auto* passedMetric = new QVBoxLayout;
    passedMetric->setSpacing(2);
    m_passedVal = new QLabel("0");
    m_passedVal->setObjectName("StatValue");
    m_passedVal->setStyleSheet("color: #22c55e;");
    auto* passedLbl = new QLabel("已通过");
    passedLbl->setObjectName("MutedLabel");
    passedMetric->addWidget(m_passedVal);
    passedMetric->addWidget(passedLbl);
    metricsRow->addLayout(passedMetric);

    auto* riskMetric = new QVBoxLayout;
    riskMetric->setSpacing(2);
    m_riskVal = new QLabel("0");
    m_riskVal->setObjectName("StatValue");
    m_riskVal->setStyleSheet("color: #f59e0b;");
    auto* riskLbl = new QLabel("轻微风险");
    riskLbl->setObjectName("MutedLabel");
    riskMetric->addWidget(m_riskVal);
    riskMetric->addWidget(riskLbl);
    metricsRow->addLayout(riskMetric);

    auto* defectMetric = new QVBoxLayout;
    defectMetric->setSpacing(2);
    m_defectVal = new QLabel("0");
    m_defectVal->setObjectName("StatValue");
    m_defectVal->setStyleSheet("color: #ef4444;");
    auto* defectLbl = new QLabel("有缺陷");
    defectLbl->setObjectName("MutedLabel");
    defectMetric->addWidget(m_defectVal);
    defectMetric->addWidget(defectLbl);
    metricsRow->addLayout(defectMetric);

    metricsRow->addStretch();
    infoLayout->addLayout(metricsRow);

    mainLayout->addLayout(infoLayout, 1);

    cardLayout->addLayout(mainLayout);
    contentLayout()->addWidget(card);
}

QFrame* SecurityPage::createDimensionCard(const QString& iconName, const QString& name,
                                          int score, const QString& statusType,
                                          const QString& statusText, const QString& desc)
{
    QVBoxLayout* cardLayout = nullptr;
    QFrame* card = createCard(cardLayout);
    card->setStyleSheet(QString(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: 12px; }")
        .arg(Brand::Card, Brand::Border));

    // 头部: 图标 + 维度名 + 状态标签
    auto* headerLayout = new QHBoxLayout;
    headerLayout->setSpacing(10);

    auto* iconLbl = new QLabel;
    iconLbl->setPixmap(IconLoader::load(iconName, 18, Brand::Primary).pixmap(18, 18));
    headerLayout->addWidget(iconLbl);

    auto* nameLbl = new QLabel(name);
    nameLbl->setObjectName("SectionHeader");
    headerLayout->addWidget(nameLbl);
    headerLayout->addStretch();
    headerLayout->addWidget(createTag(statusText, statusType));
    cardLayout->addLayout(headerLayout);

    // 分数
    QColor scoreColor = (score >= 90) ? QColor("#22c55e")
                       : (score >= 80) ? QColor("#f59e0b")
                                       : QColor("#ef4444");
    auto* scoreLbl = new QLabel(QString::number(score));
    QFont scoreFont(Brand::FontSans, 28, QFont::Bold);
    scoreLbl->setFont(scoreFont);
    scoreLbl->setStyleSheet(QString("color: %1;").arg(scoreColor.name()));
    cardLayout->addWidget(scoreLbl);

    // 简短说明
    auto* descLbl = new QLabel(desc);
    descLbl->setObjectName("MutedLabel");
    descLbl->setWordWrap(true);
    cardLayout->addWidget(descLbl);

    return card;
}

void SecurityPage::buildDimensionCards()
{
    m_dimensionGrid = new QGridLayout;
    m_dimensionGrid->setSpacing(16);

    m_dimensionGrid->setColumnStretch(0, 1);
    m_dimensionGrid->setColumnStretch(1, 1);

    contentLayout()->addLayout(m_dimensionGrid);
}

void SecurityPage::buildProblemTable()
{
    // 区域标题
    auto* titleRow = new QHBoxLayout;
    titleRow->setSpacing(8);
    auto* titleIcon = new QLabel;
    titleIcon->setPixmap(IconLoader::load("list", 16, Brand::Primary).pixmap(16, 16));
    auto* title = new QLabel("安全问题列表");
    title->setObjectName("SectionHeader");
    m_problemCount = new QLabel("0 项");
    m_problemCount->setObjectName("MutedLabel");
    titleRow->addWidget(titleIcon);
    titleRow->addWidget(title);
    titleRow->addWidget(m_problemCount);
    titleRow->addStretch();
    contentLayout()->addLayout(titleRow);

    m_problemTable = new QTableWidget(0, 5);
    m_problemTable->setObjectName("ProblemTable");
    m_problemTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_problemTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_problemTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_problemTable->setAlternatingRowColors(true);
    m_problemTable->verticalHeader()->setVisible(false);
    m_problemTable->setStyleSheet(QString(
        "QTableWidget { background-color: %1; border: 1px solid %2; border-radius: 8px; "
        "gridline-color: %2; color: %3; font-size: 13px; }"
        "QTableWidget::item { padding: 8px 6px; border: none; }"
        "QTableWidget::item:selected { background-color: rgba(129,140,248,0.18); color: %4; }"
        "QHeaderView::section { background-color: %5; color: %3; padding: 8px 6px; "
        "border: none; border-bottom: 1px solid %2; font-weight: 600; }")
        .arg(Brand::Card, Brand::Border, Brand::Foreground, Brand::PrimaryLight, Brand::Popover));

    QStringList headers = {"问题类型", "严重程度", "位置", "修复建议", "状态"};
    m_problemTable->setHorizontalHeaderLabels(headers);
    m_problemTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_problemTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_problemTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_problemTable->horizontalHeader()->setHighlightSections(false);

    // Empty state
    m_problemTable->insertRow(0);
    auto* emptyItem = new QTableWidgetItem("点击\"一键检查所有提示词\"开始检测");
    emptyItem->setTextAlignment(Qt::AlignCenter);
    m_problemTable->setItem(0, 0, emptyItem);
    m_problemTable->setSpan(0, 0, 1, 5);

    contentLayout()->addWidget(m_problemTable);
}

void SecurityPage::buildBottomBar()
{
    auto* barLayout = new QHBoxLayout;
    barLayout->setSpacing(12);
    barLayout->addStretch();

    auto* autoFixBtn = createSecondaryButton("自动修复", "wrench");
    auto* exportBtn = createSecondaryButton("导出报告", "download");
    auto* checkBtn = createPrimaryButton("一键检查所有提示词", "shield-check");

    barLayout->addWidget(autoFixBtn);
    barLayout->addWidget(exportBtn);
    barLayout->addWidget(checkBtn);

    contentLayout()->addLayout(barLayout);

    connect(checkBtn, &QPushButton::clicked, this, &SecurityPage::onCheckAll);
    connect(exportBtn, &QPushButton::clicked, this, &SecurityPage::onExportReport);
    connect(autoFixBtn, &QPushButton::clicked, this, &SecurityPage::onAutoFix);
}

void SecurityPage::refreshData()
{
    // On initial load, check all prompts if available
    auto& db = DatabaseManager::instance();
    QList<Prompt> prompts = db.allPrompts();
    if (!prompts.isEmpty()) {
        onCheckAll();
    }
}

void SecurityPage::onCheckAll()
{
    auto& db = DatabaseManager::instance();
    QList<Prompt> prompts = db.allPrompts();

    if (prompts.isEmpty()) {
        NotificationService::instance().notifyWarning("提示", "暂无提示词可检测");
        m_gauge->setScore(0);
        m_scoreValueLabel->setText("— / 100");
        return;
    }

    // Check each prompt and aggregate results
    QList<SecurityReport> reports;
    QMap<QString, QList<int>> dimensionScores; // name -> list of scores
    int totalScoreSum = 0;
    int checkedCount = 0;

    for (const auto& p : prompts) {
        if (p.content.isEmpty()) continue;
        SecurityReport report = SecurityService::instance().checkContent(p.content);
        reports.append(report);
        totalScoreSum += report.totalScore;
        ++checkedCount;

        for (const auto& item : report.items) {
            dimensionScores[item.name].append(item.score);
        }
    }

    if (checkedCount == 0) {
        NotificationService::instance().notifyWarning("提示", "所有提示词内容为空，无法检测");
        return;
    }

    int avgScore = totalScoreSum / checkedCount;

    // Update gauge
    m_gauge->setScore(avgScore);
    m_scoreValueLabel->setText(QString("%1 / 100").arg(avgScore));

    // Update level tag
    QString levelText, levelType;
    if (avgScore >= 85) { levelText = "良好"; levelType = "success"; }
    else if (avgScore >= 70) { levelText = "一般"; levelType = "warning"; }
    else { levelText = "风险"; levelType = "error"; }
    m_levelTag->setText(levelText);
    m_levelTag->setObjectName(levelType == "success" ? "TagSuccess" :
                              levelType == "warning" ? "TagWarning" : "TagError");

    // Build aggregated dimension items
    struct AggDimension {
        QString name;
        int avgScore;
        SecurityLevel level;
        QString detail;
        QString suggestion;
        bool passed;
    };
    QList<AggDimension> aggDimensions;

    int totalPassed = 0, totalRisk = 0, totalDefect = 0;

    for (auto it = dimensionScores.begin(); it != dimensionScores.end(); ++it) {
        const QList<int>& scores = it.value();
        int sum = 0;
        for (int s : scores) sum += s;
        int avg = sum / scores.size();

        SecurityLevel level = SecurityLevel::Safe;
        if (avg < 70) level = SecurityLevel::Danger;
        else if (avg < 85) level = SecurityLevel::Warning;

        bool passed = (level == SecurityLevel::Safe);
        if (passed) ++totalPassed;
        else if (level == SecurityLevel::Danger) ++totalDefect;
        else ++totalRisk;

        // Get detail from first report
        QString detail, suggestion;
        for (const auto& rpt : reports) {
            for (const auto& item : rpt.items) {
                if (item.name == it.key()) {
                    detail = item.detail;
                    suggestion = item.suggestion;
                    break;
                }
            }
            if (!detail.isEmpty()) break;
        }

        aggDimensions.append({it.key(), avg, level, detail, suggestion, passed});
    }

    // Update description
    m_descLabel->setText(QString("已检测 %1 条提示词，通过 %2 项，轻微风险 %3 项，有缺陷 %4 项。")
        .arg(checkedCount).arg(totalPassed).arg(totalRisk).arg(totalDefect));
    m_passedVal->setText(QString::number(totalPassed));
    m_riskVal->setText(QString::number(totalRisk));
    m_defectVal->setText(QString::number(totalDefect));

    // Update dimension cards
    QLayoutItem* child;
    while ((child = m_dimensionGrid->takeAt(0)) != nullptr) {
        delete child->widget();
        delete child;
    }
    for (int i = 0; i < aggDimensions.size() && i < 6; ++i) {
        const auto& dim = aggDimensions[i];
        auto* dimCard = createDimensionCard(
            levelToIcon(dim.name), dim.name, dim.avgScore,
            levelToStatusType(dim.level), levelToStatusText(dim.level),
            dim.detail.isEmpty() ? "暂无详细说明" : dim.detail);
        m_dimensionGrid->addWidget(dimCard, i / 2, i % 2);
    }

    // Update problem table
    m_problemTable->setRowCount(0);
    int row = 0;
    for (const auto& rpt : reports) {
        for (const auto& item : rpt.items) {
            if (item.passed) continue;
            m_problemTable->insertRow(row);
            m_problemTable->setItem(row, 0, new QTableWidgetItem(item.name));

            auto* sevItem = new QTableWidgetItem(levelToSeverity(item.level));
            sevItem->setTextAlignment(Qt::AlignCenter);
            if (item.level == SecurityLevel::Danger) sevItem->setForeground(QColor("#ef4444"));
            else if (item.level == SecurityLevel::Warning) sevItem->setForeground(QColor("#f59e0b"));
            else sevItem->setForeground(QColor("#71717a"));
            m_problemTable->setItem(row, 1, sevItem);

            // Find prompt title for this report
            QString location = "未知提示词";
            for (const auto& p : prompts) {
                if (p.content == rpt.content) {
                    location = p.title.isEmpty() ? "未命名" : p.title;
                    break;
                }
            }
            m_problemTable->setItem(row, 2, new QTableWidgetItem(location));
            m_problemTable->setItem(row, 3, new QTableWidgetItem(item.suggestion));

            auto* statusItem = new QTableWidgetItem("待修复");
            statusItem->setTextAlignment(Qt::AlignCenter);
            statusItem->setForeground(QColor("#ef4444"));
            m_problemTable->setItem(row, 4, statusItem);

            m_problemTable->setRowHeight(row, 44);
            ++row;
        }
    }

    if (row == 0) {
        m_problemTable->insertRow(0);
        auto* okItem = new QTableWidgetItem("未发现安全问题");
        okItem->setTextAlignment(Qt::AlignCenter);
        okItem->setForeground(QColor("#22c55e"));
        m_problemTable->setItem(0, 0, okItem);
        m_problemTable->setSpan(0, 0, 1, 5);
    }

    m_problemCount->setText(QString("%1 项").arg(row));

    NotificationService::instance().notifySuccess("检测完成",
        QString("已检测 %1 条提示词，平均安全评分: %2/100").arg(checkedCount).arg(avgScore));
}

void SecurityPage::onExportReport()
{
    // Build a report from current check results
    auto& db = DatabaseManager::instance();
    QList<Prompt> prompts = db.allPrompts();

    if (prompts.isEmpty()) {
        NotificationService::instance().notifyWarning("提示", "暂无提示词可导出报告");
        return;
    }

    // Use the first prompt's report as the export content (or aggregate)
    SecurityReport report;
    report.id = "report_export";
    report.content = "聚合安全报告";
    report.createdAt = QDateTime::currentDateTime();

    int totalScoreSum = 0;
    int checkedCount = 0;
    QMap<QString, QList<int>> dimScores;
    QList<QPair<QString, SecurityCheckItem>> allItems;

    for (const auto& p : prompts) {
        if (p.content.isEmpty()) continue;
        SecurityReport rpt = SecurityService::instance().checkContent(p.content);
        totalScoreSum += rpt.totalScore;
        ++checkedCount;
        for (const auto& item : rpt.items) {
            dimScores[item.name].append(item.score);
            if (!item.passed)
                allItems.append({p.title.isEmpty() ? "未命名" : p.title, item});
        }
    }

    if (checkedCount == 0) {
        NotificationService::instance().notifyWarning("提示", "所有提示词内容为空");
        return;
    }

    report.totalScore = totalScoreSum / checkedCount;

    // Build aggregated items
    for (auto it = dimScores.begin(); it != dimScores.end(); ++it) {
        SecurityCheckItem item;
        item.name = it.key();
        int sum = 0;
        for (int s : it.value()) sum += s;
        item.score = sum / it.value().size();
        item.level = (item.score < 70) ? SecurityLevel::Danger :
                     (item.score < 85) ? SecurityLevel::Warning : SecurityLevel::Safe;
        item.passed = (item.level == SecurityLevel::Safe);
        item.id = it.key();
        report.items.append(item);
    }

    QString filePath = QFileDialog::getSaveFileName(this, "导出安全报告",
        "security_report.md", "Markdown 文件 (*.md)");
    if (filePath.isEmpty()) return;

    bool ok = ExportService::instance().exportReport(report, filePath);
    if (ok)
        NotificationService::instance().notifySuccess("导出成功",
            QString("安全报告已导出到: %1").arg(filePath));
    else
        NotificationService::instance().notifyError("导出失败", "导出安全报告失败");
}

void SecurityPage::onAutoFix()
{
    NotificationService::instance().notify("自动修复",
        "自动修复功能暂未上线。建议根据安全问题列表中的修复建议手动调整提示词内容，"
        "重点关注高风险项（注入防护、敏感信息泄露等）。", "info");
}
