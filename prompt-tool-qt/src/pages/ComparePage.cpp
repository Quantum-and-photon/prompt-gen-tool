// ComparePage.cpp — 提示词对比分析实现（接入 DatabaseManager 真实数据）

#include "ComparePage.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QSplitter>
#include <QTextEdit>
#include <QSet>
#include <QLayoutItem>

// ------------------------------------------------------------
// 文件级辅助：清空布局并删除其中的控件
// ------------------------------------------------------------
static void clearLayout(QLayout* layout)
{
    if (!layout) return;
    QLayoutItem* item = nullptr;
    while ((item = layout->takeAt(0)) != nullptr) {
        if (item->widget()) {
            delete item->widget();
        } else if (item->layout()) {
            clearLayout(item->layout());
        }
        delete item;
    }
}

// ------------------------------------------------------------
// 文件级辅助：构建单侧提示词富文本（内容差异高亮 + 参数/标签/使用次数）
// isA=true 时，A 侧独有行以「删除」样式标红；isA=false 时，B 侧独有行以「新增」样式标绿
// ------------------------------------------------------------
static QString buildSideHtml(const Prompt& self, const Prompt& other, bool isA)
{
    auto normal = [](const QString& t) {
        return QStringLiteral("<p style=\"margin:0;padding:3px 8px;color:%1;\">%2</p>")
            .arg(Brand::Foreground, t.toHtmlEscaped());
    };
    auto removed = [](const QString& t) {
        return QStringLiteral(
            "<p style=\"margin:0;padding:3px 8px;\">"
            "<span style=\"background-color: rgba(239,68,68,0.28); color:#fca5a5; "
            "border-radius:3px; padding:1px 4px;\">- %1</span></p>")
            .arg(t.toHtmlEscaped());
    };
    auto added = [](const QString& t) {
        return QStringLiteral(
            "<p style=\"margin:0;padding:3px 8px;\">"
            "<span style=\"background-color: rgba(34,197,94,0.28); color:#86efac; "
            "border-radius:3px; padding:1px 4px;\">+ %1</span></p>")
            .arg(t.toHtmlEscaped());
    };

    QString html;
    if (self.id.isEmpty()) {
        html += QStringLiteral("<p style=\"color:%1;padding:8px;\">未选择提示词</p>")
            .arg(Brand::MutedForeground);
        return html;
    }

    QStringList selfLines = self.content.split('\n');
    QStringList otherLines = other.content.split('\n');
    QSet<QString> otherSet(otherLines.begin(), otherLines.end());

    for (const QString& line : selfLines) {
        if (line.trimmed().isEmpty()) {
            html += QStringLiteral("<p style=\"margin:0;padding:3px 8px;\">&nbsp;</p>");
            continue;
        }
        bool unique = !otherSet.contains(line);
        if (isA)
            html += unique ? removed(line) : normal(line);
        else
            html += unique ? added(line) : normal(line);
    }

    // 元数据：参数 / 安全评分 / 使用次数 / 标签
    html += QStringLiteral("<hr style=\"border:none;border-top:1px solid %1;margin:8px 0;\">")
        .arg(Brand::Border);
    html += QStringLiteral(
        "<p style=\"margin:2px 8px;color:%1;font-size:12px;\">"
        "温度: <b>%2</b> &nbsp;|&nbsp; 最大Token: <b>%3</b> &nbsp;|&nbsp; "
        "安全评分: <b>%4</b> &nbsp;|&nbsp; 使用次数: <b>%5</b></p>")
        .arg(Brand::MutedForeground)
        .arg(self.temperature, 0, 'f', 2)
        .arg(self.maxTokens)
        .arg(self.securityScore < 0 ? QStringLiteral("未检测") : QString::number(self.securityScore))
        .arg(self.usageCount);

    QString tagStr = self.tags.join(", ");
    html += QStringLiteral("<p style=\"margin:2px 8px;color:%1;font-size:12px;\">标签: %2</p>")
        .arg(Brand::MutedForeground, tagStr.isEmpty() ? QStringLiteral("无") : tagStr.toHtmlEscaped());

    return html;
}

ComparePage::ComparePage(QWidget* parent)
    : BasePage("提示词对比", parent)
{
    buildUI();
}

void ComparePage::buildUI()
{
    buildTopBar(contentLayout());
    buildLegend(contentLayout());
    buildCompareArea(contentLayout());
    buildResultCards(contentLayout());
    contentLayout()->addStretch();
}

void ComparePage::buildTopBar(QVBoxLayout* parent)
{
    auto* header = createHeaderRow("选择两个提示词进行内容与指标对比，辅助决策选型");

    auto* aLabel = new QLabel("提示词 A");
    aLabel->setObjectName("MutedLabel");
    m_comboA = new QComboBox;
    m_comboA->setObjectName("TypeFilter");
    m_comboA->setMinimumHeight(34);
    m_comboA->setMinimumWidth(200);

    auto* bLabel = new QLabel("提示词 B");
    bLabel->setObjectName("MutedLabel");
    m_comboB = new QComboBox;
    m_comboB->setObjectName("TypeFilter");
    m_comboB->setMinimumHeight(34);
    m_comboB->setMinimumWidth(200);

    // 从数据库加载提示词填充下拉
    const auto prompts = DatabaseManager::instance().allPrompts();
    m_comboA->blockSignals(true);
    m_comboB->blockSignals(true);
    for (const auto& p : prompts) {
        m_comboA->addItem(p.title, p.id);
        m_comboB->addItem(p.title, p.id);
    }
    if (m_comboA->count() > 0) m_comboA->setCurrentIndex(0);
    if (m_comboB->count() >= 2) m_comboB->setCurrentIndex(1);
    else if (m_comboB->count() > 0) m_comboB->setCurrentIndex(0);
    m_comboA->blockSignals(false);
    m_comboB->blockSignals(false);

    m_compareBtn = createPrimaryButton("开始对比", "git-branch");

    header->addWidget(aLabel);
    header->addWidget(m_comboA);
    header->addWidget(bLabel);
    header->addWidget(m_comboB);
    header->addWidget(m_compareBtn);
    parent->addLayout(header);

    connect(m_compareBtn, &QPushButton::clicked, this, &ComparePage::onCompare);
    // 下拉切换即时重新对比
    connect(m_comboA, &QComboBox::currentIndexChanged, this, &ComparePage::onCompare);
    connect(m_comboB, &QComboBox::currentIndexChanged, this, &ComparePage::onCompare);
}

void ComparePage::buildLegend(QVBoxLayout* parent)
{
    auto* row = new QHBoxLayout;
    row->setSpacing(24);
    row->addStretch();

    auto makeLegend = [](const QString& swatch, const QString& text) {
        auto* lbl = new QLabel(QStringLiteral(
            "<span style=\"background-color:%1; color:%1;\">&nbsp;&nbsp;&nbsp;</span> %2")
            .arg(swatch, text));
        lbl->setTextFormat(Qt::RichText);
        lbl->setStyleSheet(QStringLiteral("QLabel { color: %1; font-size: 12px; }").arg(Brand::MutedForeground));
        return lbl;
    };

    row->addWidget(makeLegend("rgba(34,197,94,0.45)", "新增"));
    row->addWidget(makeLegend("rgba(239,68,68,0.45)", "删除"));
    row->addWidget(makeLegend("rgba(245,158,11,0.45)", "修改"));

    row->addStretch();
    parent->addLayout(row);
}

void ComparePage::buildCompareArea(QVBoxLayout* parent)
{
    m_compareContainer = new QFrame;
    m_compareContainer->setObjectName("CompareContainer");
    auto* lay = new QVBoxLayout(m_compareContainer);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);
    parent->addWidget(m_compareContainer);

    populateCompare();
}

void ComparePage::buildResultCards(QVBoxLayout* parent)
{
    m_resultContainer = new QFrame;
    m_resultContainer->setObjectName("ResultContainer");
    auto* lay = new QVBoxLayout(m_resultContainer);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(16);
    parent->addWidget(m_resultContainer);

    populateResults();
}

void ComparePage::populateCompare()
{
    if (!m_compareContainer) return;
    clearLayout(m_compareContainer->layout());

    QString idA = m_comboA ? m_comboA->currentData().toString() : QString();
    QString idB = m_comboB ? m_comboB->currentData().toString() : QString();
    Prompt pA = DatabaseManager::instance().getPrompt(idA);
    Prompt pB = DatabaseManager::instance().getPrompt(idB);

    if (pA.id.isEmpty() && pB.id.isEmpty()) {
        auto* lbl = new QLabel("暂无提示词，请先在「提示词管理」中创建后再进行对比。");
        lbl->setStyleSheet(QStringLiteral("QLabel{color:%1;padding:24px;}").arg(Brand::MutedForeground));
        lbl->setWordWrap(true);
        m_compareContainer->layout()->addWidget(lbl);
        return;
    }

    int scoreA = pA.securityScore < 0 ? 0 : pA.securityScore;
    int scoreB = pB.securityScore < 0 ? 0 : pB.securityScore;
    QString nameA = pA.id.isEmpty() ? QStringLiteral("（未选择）") : pA.title;
    QString nameB = pB.id.isEmpty() ? QStringLiteral("（未选择）") : pB.title;

    auto* splitter = new QSplitter(Qt::Horizontal);
    splitter->setHandleWidth(12);
    splitter->setChildrenCollapsible(false);
    splitter->setMinimumHeight(360);

    auto* sideA = buildCompareSide(nameA, scoreA, buildPromptHtmlA(), Brand::MutedForeground);
    auto* sideB = buildCompareSide(nameB, scoreB, buildPromptHtmlB(), Brand::Primary);

    splitter->addWidget(sideA);
    splitter->addWidget(sideB);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({500, 500});

    m_compareContainer->layout()->addWidget(splitter);
}

void ComparePage::populateResults()
{
    if (!m_resultContainer) return;
    clearLayout(m_resultContainer->layout());

    QString idA = m_comboA ? m_comboA->currentData().toString() : QString();
    QString idB = m_comboB ? m_comboB->currentData().toString() : QString();
    Prompt pA = DatabaseManager::instance().getPrompt(idA);
    Prompt pB = DatabaseManager::instance().getPrompt(idB);
    int scoreA = pA.securityScore < 0 ? 0 : pA.securityScore;
    int scoreB = pB.securityScore < 0 ? 0 : pB.securityScore;

    auto* grid = new QGridLayout;
    grid->setSpacing(16);

    QFrame* card1 = buildMetricCard("安全评分对比", scoreA, scoreB, true);
    QFrame* card2 = buildMetricCard("最大 Token 对比", pA.maxTokens, pB.maxTokens, true);
    QFrame* card3 = buildMetricCard("使用次数对比", pA.usageCount, pB.usageCount, true);

    grid->addWidget(card1, 0, 0);
    grid->addWidget(card2, 0, 1);
    grid->addWidget(card3, 0, 2);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(2, 1);
    m_resultContainer->layout()->addItem(grid);

    // 推荐结果卡片
    QVBoxLayout* recLayout = nullptr;
    QFrame* recCard = createCard(recLayout);
    recCard->setStyleSheet(QStringLiteral(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: 12px; }")
        .arg(Brand::Card, Brand::Border));

    auto* recRow = new QHBoxLayout;
    recRow->setSpacing(12);
    auto* iconLbl = new QLabel;
    iconLbl->setPixmap(IconLoader::load("sparkles", 18, "#22c55e").pixmap(18, 18));
    recRow->addWidget(iconLbl);

    auto* recTitle = new QLabel("推荐结果");
    recTitle->setObjectName("SectionHeader");
    recRow->addWidget(recTitle);

    QString recText;
    if (scoreB > scoreA) {
        recRow->addWidget(createTag("推荐 B", "success"));
        recText = "提示词 B 安全评分更高，推荐使用";
    } else if (scoreA > scoreB) {
        recRow->addWidget(createTag("推荐 A", "success"));
        recText = "提示词 A 安全评分更高，推荐使用";
    } else {
        recRow->addWidget(createTag("两者相当", "info"));
        recText = "两个提示词安全评分相同，可按需选择";
    }
    recRow->addSpacing(8);

    auto* recTextLabel = new QLabel(recText);
    recTextLabel->setStyleSheet(QStringLiteral("QLabel { color: %1; font-size: 14px; }").arg(Brand::Foreground));
    recRow->addWidget(recTextLabel);
    recRow->addStretch();

    recLayout->addLayout(recRow);
    m_resultContainer->layout()->addWidget(recCard);
}

QWidget* ComparePage::buildCompareSide(const QString& name, int score, const QString& html,
                                       const QString& accentColor)
{
    QVBoxLayout* cardLayout = nullptr;
    QFrame* card = createCard(cardLayout);

    // B 侧使用 Primary 边框作为推荐强调
    QString borderColor = (accentColor == Brand::Primary) ? Brand::Primary : Brand::Border;
    card->setStyleSheet(QStringLiteral(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: 12px; }")
        .arg(Brand::Card, borderColor));

    // 标题栏: 名称 + 评分
    auto* header = new QHBoxLayout;
    header->setSpacing(10);
    auto* nameLbl = new QLabel(name);
    nameLbl->setObjectName("SectionHeader");
    header->addWidget(nameLbl);
    header->addStretch();

    QString scoreColor = score >= 90 ? "#22c55e" : (score >= 80 ? "#f59e0b" : "#ef4444");
    auto* scoreLbl = new QLabel(QStringLiteral("安全评分 %1").arg(score));
    scoreLbl->setStyleSheet(QStringLiteral("QLabel { color: %1; font-weight: 600; font-family: %2; }")
                            .arg(scoreColor, Brand::FontMono));
    header->addWidget(scoreLbl);
    cardLayout->addLayout(header);

    auto* edit = new QTextEdit;
    edit->setObjectName("CompareEdit");
    edit->setReadOnly(true);
    edit->setHtml(html);
    edit->setStyleSheet(QStringLiteral(
        "QTextEdit#CompareEdit { background-color: %1; border: 1px solid %2; border-radius: 8px; "
        "color: %3; font-family: %4; font-size: 13px; padding: 8px; }")
        .arg(Brand::Popover, Brand::Border, Brand::Foreground, Brand::FontMono));
    cardLayout->addWidget(edit, 1);

    return card;
}

QString ComparePage::buildPromptHtmlA()
{
    QString idA = m_comboA ? m_comboA->currentData().toString() : QString();
    QString idB = m_comboB ? m_comboB->currentData().toString() : QString();
    Prompt pA = DatabaseManager::instance().getPrompt(idA);
    Prompt pB = DatabaseManager::instance().getPrompt(idB);
    return buildSideHtml(pA, pB, true);
}

QString ComparePage::buildPromptHtmlB()
{
    QString idA = m_comboA ? m_comboA->currentData().toString() : QString();
    QString idB = m_comboB ? m_comboB->currentData().toString() : QString();
    Prompt pA = DatabaseManager::instance().getPrompt(idA);
    Prompt pB = DatabaseManager::instance().getPrompt(idB);
    return buildSideHtml(pB, pA, false);
}

QFrame* ComparePage::buildMetricCard(const QString& title, int valueA, int valueB, bool higherBetter)
{
    QVBoxLayout* cardLayout = nullptr;
    QFrame* card = createCard(cardLayout);
    card->setStyleSheet(QStringLiteral(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: 12px; }")
        .arg(Brand::Card, Brand::Border));

    auto* titleLbl = new QLabel(title);
    titleLbl->setObjectName("SectionHeader");
    cardLayout->addWidget(titleLbl);

    auto* row = new QHBoxLayout;
    row->setSpacing(8);
    QFont valFont(Brand::FontSans, 20, QFont::Bold);

    auto* aBox = new QVBoxLayout;
    aBox->setSpacing(2);
    auto* aCap = new QLabel("A");
    aCap->setObjectName("MutedLabel");
    aCap->setAlignment(Qt::AlignCenter);
    auto* aVal = new QLabel(QString::number(valueA));
    aVal->setFont(valFont);
    aVal->setAlignment(Qt::AlignCenter);
    aBox->addWidget(aCap);
    aBox->addWidget(aVal);
    row->addLayout(aBox);

    auto* vs = new QLabel("VS");
    vs->setObjectName("MutedLabel");
    vs->setAlignment(Qt::AlignCenter);
    row->addWidget(vs);

    auto* bBox = new QVBoxLayout;
    bBox->setSpacing(2);
    auto* bCap = new QLabel("B");
    bCap->setObjectName("MutedLabel");
    bCap->setAlignment(Qt::AlignCenter);
    auto* bVal = new QLabel(QString::number(valueB));
    bVal->setFont(valFont);
    bVal->setAlignment(Qt::AlignCenter);
    bBox->addWidget(bCap);
    bBox->addWidget(bVal);
    row->addLayout(bBox);

    cardLayout->addLayout(row);

    // 更优者标绿, 另一侧弱化
    bool bWins = higherBetter ? (valueB > valueA) : (valueB < valueA);
    const QString winColor = "#22c55e";
    const QString loseColor = Brand::MutedForeground;
    if (bWins) {
        bVal->setStyleSheet(QStringLiteral("QLabel { color: %1; }").arg(winColor));
        aVal->setStyleSheet(QStringLiteral("QLabel { color: %1; }").arg(loseColor));
    } else {
        aVal->setStyleSheet(QStringLiteral("QLabel { color: %1; }").arg(winColor));
        bVal->setStyleSheet(QStringLiteral("QLabel { color: %1; }").arg(loseColor));
    }

    // delta 文案
    int delta = valueB - valueA;
    int absDelta = delta < 0 ? -delta : delta;
    QString deltaText = higherBetter
        ? QStringLiteral("B 比 A %1 %2").arg(delta >= 0 ? "高" : "低").arg(absDelta)
        : QStringLiteral("B 比 A %1 %2").arg(delta >= 0 ? "多" : "少").arg(absDelta);
    auto* deltaLbl = new QLabel(deltaText);
    deltaLbl->setObjectName("MutedLabel");
    deltaLbl->setAlignment(Qt::AlignCenter);
    cardLayout->addWidget(deltaLbl);

    return card;
}

void ComparePage::onCompare()
{
    populateCompare();
    populateResults();
}
