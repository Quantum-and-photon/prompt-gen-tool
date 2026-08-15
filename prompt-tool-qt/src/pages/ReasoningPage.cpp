// ReasoningPage.cpp — 推理分析页面实现

#include "ReasoningPage.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"
#include "core/TemplateEngine.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QFrame>
#include <QTextEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QProgressBar>
#include <QPushButton>
#include <QVariant>
#include <QApplication>
#include <QClipboard>
#include <QDateTime>

// ============================================================
//  文件作用域：提示词分析
// ============================================================

struct PromptAnalysis {
    bool hasPrompt = false;
    QString promptTitle;
    QString promptContent;
    QStringList sections;
    QStringList variables;
    int tokenEstimate = 0;
    int charCount = 0;
    int lineCount = 0;

    struct Issue {
        QString text;
        QString severity; // "error", "warning", "info"
    };
    QList<Issue> issues;
    QStringList fixes;

    int clarityScore = 0;
    int completenessScore = 0;
    int executabilityScore = 0;
    QString reasoningText;
};

static PromptAnalysis s_lastAnalysis;

static PromptAnalysis analyzePrompt(const QString& title, const QString& content)
{
    PromptAnalysis a;
    a.hasPrompt = !content.isEmpty();
    a.promptTitle = title;
    a.promptContent = content;

    if (!a.hasPrompt) return a;

    a.charCount = content.length();
    a.lineCount = content.count('\n') + 1;
    a.tokenEstimate = content.length() / 4;

    // Extract sections (markdown headers)
    const auto lines = content.split('\n');
    for (const auto& line : lines) {
        QString trimmed = line.trimmed();
        if (trimmed.startsWith('#')) {
            a.sections.append(trimmed);
        }
    }

    // Extract variables
    a.variables = TemplateEngine::extractVariables(content);

    // Detect components
    bool hasRole = content.contains("角色", Qt::CaseInsensitive) ||
                   content.contains("role", Qt::CaseInsensitive) ||
                   content.contains("你是一位", Qt::CaseInsensitive) ||
                   content.contains("你是一名", Qt::CaseInsensitive) ||
                   content.contains("你是", Qt::CaseInsensitive);
    bool hasTask = content.contains("任务", Qt::CaseInsensitive) ||
                   content.contains("目标", Qt::CaseInsensitive) ||
                   content.contains("请", Qt::CaseInsensitive);
    bool hasConstraint = content.contains("约束", Qt::CaseInsensitive) ||
                         content.contains("限制", Qt::CaseInsensitive) ||
                         content.contains("要求", Qt::CaseInsensitive) ||
                         content.contains("规则", Qt::CaseInsensitive);
    bool hasOutputFormat = content.contains("输出格式", Qt::CaseInsensitive) ||
                           content.contains("格式", Qt::CaseInsensitive) ||
                           content.contains("JSON", Qt::CaseInsensitive) ||
                           content.contains("表格", Qt::CaseInsensitive) ||
                           content.contains("Markdown", Qt::CaseInsensitive);
    bool hasExample = content.contains("示例", Qt::CaseInsensitive) ||
                      content.contains("例子", Qt::CaseInsensitive) ||
                      content.contains("例如", Qt::CaseInsensitive) ||
                      content.contains("Example", Qt::CaseInsensitive);

    // Issues
    if (!hasRole)
        a.issues.append({QStringLiteral("未指定角色身份，回答风格可能不一致"), "warning"});
    if (!hasTask)
        a.issues.append({QStringLiteral("缺少明确的任务指令，模型可能偏离目标"), "error"});
    if (!hasConstraint)
        a.issues.append({QStringLiteral("缺少约束条件，输出范围不可控"), "warning"});
    if (!hasOutputFormat)
        a.issues.append({QStringLiteral("输出格式未明确定义，结果可能难以解析"), "warning"});
    if (!hasExample)
        a.issues.append({QStringLiteral("缺少示例，模型理解可能存在偏差"), "info"});
    if (a.charCount < 50)
        a.issues.append({QStringLiteral("提示词过短，上下文信息不足"), "error"});
    if (a.charCount > 2000)
        a.issues.append({QStringLiteral("提示词过长，可能超出 token 限制或分散注意力"), "info"});
    if (a.variables.size() > 10)
        a.issues.append({QStringLiteral("变量数量过多（%1个），渲染复杂度高").arg(a.variables.size()), "info"});
    if (a.sections.isEmpty())
        a.issues.append({QStringLiteral("未使用标题分节，结构不够清晰"), "warning"});

    if (a.issues.isEmpty())
        a.issues.append({QStringLiteral("提示词结构完整，暂未发现明显问题"), "info"});

    // Fixes
    if (!hasRole) a.fixes.append(QStringLiteral("增加角色定义，如「你是一位资深XX专家」"));
    if (!hasTask) a.fixes.append(QStringLiteral("明确任务目标，使用「请...」句式给出具体指令"));
    if (!hasConstraint) a.fixes.append(QStringLiteral("补充约束条件，限定输出范围与风格"));
    if (!hasOutputFormat) a.fixes.append(QStringLiteral("明确输出格式，使用 JSON / 表格 / Markdown 结构"));
    if (!hasExample) a.fixes.append(QStringLiteral("添加 1-2 个示例，帮助模型理解预期输出"));
    if (a.charCount < 50) a.fixes.append(QStringLiteral("扩充上下文信息，补充背景与领域知识"));
    if (a.sections.isEmpty()) a.fixes.append(QStringLiteral("使用 Markdown 标题（# / ##）划分章节"));
    if (a.fixes.isEmpty()) a.fixes.append(QStringLiteral("提示词已较为完善，可尝试微调温度参数优化效果"));

    // Scores
    a.clarityScore = 50;
    if (!a.sections.isEmpty()) a.clarityScore += 20;
    if (hasRole) a.clarityScore += 10;
    if (hasTask) a.clarityScore += 10;
    if (a.charCount >= 50 && a.charCount <= 2000) a.clarityScore += 10;
    a.clarityScore = qBound(0, a.clarityScore, 100);

    a.completenessScore = 20;
    if (hasRole) a.completenessScore += 20;
    if (hasTask) a.completenessScore += 20;
    if (hasConstraint) a.completenessScore += 20;
    if (hasOutputFormat) a.completenessScore += 20;
    a.completenessScore = qBound(0, a.completenessScore, 100);

    a.executabilityScore = 30;
    if (hasOutputFormat) a.executabilityScore += 25;
    if (hasExample) a.executabilityScore += 20;
    if (hasConstraint) a.executabilityScore += 15;
    if (!a.variables.isEmpty()) a.executabilityScore += 10;
    a.executabilityScore = qBound(0, a.executabilityScore, 100);

    // Reasoning text
    QString reasoning;
    reasoning += QStringLiteral("[步骤 1] 解析提示词结构\n");
    reasoning += QStringLiteral("  -> 字符数：%1，行数：%2\n").arg(a.charCount).arg(a.lineCount);
    reasoning += QStringLiteral("  -> 识别到 %1 个章节标题\n").arg(a.sections.size());
    for (const auto& s : a.sections) {
        reasoning += QStringLiteral("     · %1\n").arg(s);
    }
    reasoning += QStringLiteral("  -> 结构清晰度评分：%1 / 100\n\n").arg(a.clarityScore);

    reasoning += QStringLiteral("[步骤 2] 评估上下文完整性\n");
    reasoning += QStringLiteral("  -> 角色定义：%1\n").arg(hasRole ? "已包含" : "缺失");
    reasoning += QStringLiteral("  -> 任务指令：%1\n").arg(hasTask ? "已包含" : "缺失");
    reasoning += QStringLiteral("  -> 约束条件：%1\n").arg(hasConstraint ? "已包含" : "缺失");
    reasoning += QStringLiteral("  -> 输出格式：%1\n").arg(hasOutputFormat ? "已包含" : "缺失");
    reasoning += QStringLiteral("  -> 示例参考：%1\n").arg(hasExample ? "已包含" : "缺失");
    reasoning += QStringLiteral("  -> 完整性评分：%1 / 100\n\n").arg(a.completenessScore);

    reasoning += QStringLiteral("[步骤 3] 检查可执行性\n");
    reasoning += QStringLiteral("  -> 检测到 %1 个模板变量\n").arg(a.variables.size());
    if (!a.variables.isEmpty()) {
        reasoning += QStringLiteral("     变量列表：%1\n").arg(a.variables.join(", "));
    }
    reasoning += QStringLiteral("  -> Token 估算：约 %1 tokens\n").arg(a.tokenEstimate);
    reasoning += QStringLiteral("  -> 可执行性评分：%1 / 100\n\n").arg(a.executabilityScore);

    reasoning += QStringLiteral("[步骤 4] 综合诊断\n");
    const int avgScore = (a.clarityScore + a.completenessScore + a.executabilityScore) / 3;
    reasoning += QStringLiteral("  -> 综合评分：%1 / 100\n").arg(avgScore);
    if (avgScore >= 80) {
        reasoning += QStringLiteral("  -> 诊断结论：提示词质量优秀，结构清晰且约束完整\n");
    } else if (avgScore >= 60) {
        reasoning += QStringLiteral("  -> 诊断结论：提示词质量良好，部分组件可进一步完善\n");
    } else if (avgScore >= 40) {
        reasoning += QStringLiteral("  -> 诊断结论：提示词质量一般，建议补充缺失组件\n");
    } else {
        reasoning += QStringLiteral("  -> 诊断结论：提示词质量较差，需要大幅重构\n");
    }

    a.reasoningText = reasoning;
    return a;
}

static void loadCurrentPromptAnalysis()
{
    QString promptId = AppContext::instance().currentPromptId();
    QString title, content;

    if (!promptId.isEmpty()) {
        Prompt p = DatabaseManager::instance().getPrompt(promptId);
        if (!p.id.isEmpty()) {
            title = p.title;
            content = p.content;
        }
    }

    s_lastAnalysis = analyzePrompt(title, content);
}

// ============================================================
//  ReasoningPage
// ============================================================

ReasoningPage::ReasoningPage(QWidget* parent)
    : BasePage("推理分析", parent)
{
    buildUI();
}

void ReasoningPage::buildUI()
{
    loadCurrentPromptAnalysis();

    buildTopBar(contentLayout());

    auto* mainLayout = new QHBoxLayout;
    mainLayout->setSpacing(16);
    contentLayout()->addLayout(mainLayout, 1);

    buildLeftArea(mainLayout);
    buildRightPanel(mainLayout);

    buildBottomBar(contentLayout());
}

void ReasoningPage::buildTopBar(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(12);

    auto* backBtn = createSecondaryButton("返回", "arrow-left");

    auto* titleLbl = new QLabel("推理分析");
    titleLbl->setObjectName("H1Label");

    auto* descLbl = new QLabel("查看提示词的结构分析、Token 估算与优化建议");
    descLbl->setObjectName("MutedLabel");

    auto* titleBox = new QVBoxLayout;
    titleBox->setSpacing(4);
    titleBox->addWidget(titleLbl);
    titleBox->addWidget(descLbl);

    bar->addWidget(backBtn);
    bar->addSpacing(4);
    bar->addLayout(titleBox);
    bar->addStretch();

    parent->addLayout(bar);

    connect(backBtn, &QPushButton::clicked, this, &ReasoningPage::onBack);
}

void ReasoningPage::buildLeftArea(QHBoxLayout* root)
{
    auto* leftLayout = new QVBoxLayout;
    leftLayout->setSpacing(16);
    root->addLayout(leftLayout, 1);

    // ---- 提示词原文卡片 ----
    QVBoxLayout* promptLayout;
    auto* promptCard = createCard(promptLayout);
    leftLayout->addWidget(promptCard, 1);

    auto* promptTitle = new QLabel("提示词原文");
    promptTitle->setObjectName("SectionHeader");
    promptLayout->addWidget(promptTitle);

    m_promptView = new QTextEdit;
    m_promptView->setObjectName("MonoLabel");
    m_promptView->setReadOnly(true);
    if (s_lastAnalysis.hasPrompt) {
        m_promptView->setPlainText(s_lastAnalysis.promptContent);
    } else {
        m_promptView->setPlainText(QStringLiteral("请先选择一个提示词"));
    }
    promptLayout->addWidget(m_promptView, 1);

    // ---- 推理过程卡片 ----
    QVBoxLayout* reasoningLayout;
    auto* reasoningCard = createCard(reasoningLayout);
    leftLayout->addWidget(reasoningCard, 1);

    auto* reasoningTitle = new QLabel("推理过程");
    reasoningTitle->setObjectName("SectionHeader");
    reasoningLayout->addWidget(reasoningTitle);

    auto* reasoningDesc = new QLabel("逐步分析提示词的结构、完整性与可执行性");
    reasoningDesc->setObjectName("MutedLabel");
    reasoningLayout->addWidget(reasoningDesc);

    m_reasoningView = new QTextEdit;
    m_reasoningView->setObjectName("MonoLabel");
    m_reasoningView->setReadOnly(true);
    if (s_lastAnalysis.hasPrompt) {
        m_reasoningView->setPlainText(s_lastAnalysis.reasoningText);
    } else {
        m_reasoningView->setPlainText(QStringLiteral("请先选择一个提示词以查看推理分析。"));
    }
    reasoningLayout->addWidget(m_reasoningView, 1);
}

void ReasoningPage::buildRightPanel(QHBoxLayout* root)
{
    auto* rightFrame = new QFrame;
    rightFrame->setFixedWidth(320);
    auto* rightLayout = new QVBoxLayout(rightFrame);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(16);
    root->addWidget(rightFrame);

    // ---- 潜在问题卡片 ----
    QVBoxLayout* issuesLayout;
    auto* issuesCard = createCard(issuesLayout);
    rightLayout->addWidget(issuesCard);

    auto* issuesTitle = new QLabel("潜在问题");
    issuesTitle->setObjectName("SectionHeader");
    issuesLayout->addWidget(issuesTitle);

    m_issuesList = new QListWidget;
    m_issuesList->setObjectName("IssuesList");
    m_issuesList->setFixedHeight(228);
    if (s_lastAnalysis.hasPrompt) {
        for (const auto& issue : s_lastAnalysis.issues) {
            addIssueItem(m_issuesList, issue.text, issue.severity);
        }
    } else {
        addIssueItem(m_issuesList, QStringLiteral("暂无数据"), "info");
    }
    issuesLayout->addWidget(m_issuesList);

    // ---- 修复建议卡片 ----
    QVBoxLayout* fixesLayout;
    auto* fixesCard = createCard(fixesLayout);
    rightLayout->addWidget(fixesCard);

    auto* fixesTitle = new QLabel("修复建议");
    fixesTitle->setObjectName("SectionHeader");
    fixesLayout->addWidget(fixesTitle);

    m_fixesList = new QListWidget;
    m_fixesList->setObjectName("FixesList");
    m_fixesList->setFixedHeight(168);
    if (s_lastAnalysis.hasPrompt) {
        for (const auto& f : s_lastAnalysis.fixes) {
            m_fixesList->addItem(f);
        }
    } else {
        m_fixesList->addItem(QStringLiteral("暂无数据"));
    }
    fixesLayout->addWidget(m_fixesList);

    // ---- 优化评分卡片 ----
    QVBoxLayout* scoreLayout;
    auto* scoreCard = createCard(scoreLayout);
    rightLayout->addWidget(scoreCard);

    auto* scoreTitle = new QLabel("优化评分");
    scoreTitle->setObjectName("SectionHeader");
    scoreLayout->addWidget(scoreTitle);

    m_clarityBar = addScoreRow(scoreLayout, "清晰度", s_lastAnalysis.clarityScore);
    m_completenessBar = addScoreRow(scoreLayout, "完整性", s_lastAnalysis.completenessScore);
    m_executabilityBar = addScoreRow(scoreLayout, "可执行性", s_lastAnalysis.executabilityScore);

    rightLayout->addStretch();
}

void ReasoningPage::buildBottomBar(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(12);

    auto* reReasonBtn = createSecondaryButton("重新推理", "refresh-cw");
    auto* applyFixBtn = createPrimaryButton("应用修复", "check");
    auto* saveNoteBtn = createSecondaryButton("保存为笔记", "book-open");

    bar->addStretch();
    bar->addWidget(reReasonBtn);
    bar->addWidget(applyFixBtn);
    bar->addWidget(saveNoteBtn);

    parent->addLayout(bar);

    connect(reReasonBtn, &QPushButton::clicked, this, &ReasoningPage::onReReason);
    connect(applyFixBtn, &QPushButton::clicked, this, &ReasoningPage::onApplyFix);
    connect(saveNoteBtn, &QPushButton::clicked, this, &ReasoningPage::onSaveNote);
}

void ReasoningPage::addIssueItem(QListWidget* list, const QString& text, const QString& severity)
{
    auto* item = new QListWidgetItem(list);
    item->setSizeHint(QSize(0, 44));

    auto* row = new QWidget;
    auto* lay = new QHBoxLayout(row);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(8);

    auto* txt = new QLabel(text);
    txt->setObjectName("MutedLabel");
    txt->setWordWrap(true);
    lay->addWidget(txt, 1);

    QString label, type;
    if (severity == "error") {
        label = QStringLiteral("高");
        type = "error";
    } else if (severity == "warning") {
        label = QStringLiteral("中");
        type = "warning";
    } else {
        label = QStringLiteral("低");
        type = "info";
    }
    lay->addWidget(createTag(label, type));

    list->setItemWidget(item, row);
}

QProgressBar* ReasoningPage::addScoreRow(QVBoxLayout* parent, const QString& name, int value)
{
    auto* row = new QHBoxLayout;
    row->setSpacing(10);

    auto* lbl = new QLabel(name);
    lbl->setObjectName("MutedLabel");
    lbl->setMinimumWidth(64);

    auto* bar = new QProgressBar;
    bar->setRange(0, 100);
    bar->setValue(value);
    bar->setTextVisible(false);
    bar->setFixedHeight(8);

    auto* valLbl = new QLabel(QString::number(value));
    valLbl->setObjectName("MonoLabel");
    valLbl->setMinimumWidth(32);

    // Store value label as property for later updates
    bar->setProperty("valueLabel", QVariant::fromValue<QLabel*>(valLbl));

    row->addWidget(lbl);
    row->addWidget(bar, 1);
    row->addWidget(valLbl);
    parent->addLayout(row);
    return bar;
}

// ============================================================
//  槽函数
// ============================================================

void ReasoningPage::onBack()
{
    navigateTo("page-workspace");
}

void ReasoningPage::onReReason()
{
    // Reload prompt and re-analyze
    loadCurrentPromptAnalysis();

    // Update prompt view
    if (s_lastAnalysis.hasPrompt) {
        m_promptView->setPlainText(s_lastAnalysis.promptContent);
        m_reasoningView->setPlainText(s_lastAnalysis.reasoningText);
    } else {
        m_promptView->setPlainText(QStringLiteral("请先选择一个提示词"));
        m_reasoningView->setPlainText(QStringLiteral("请先选择一个提示词以查看推理分析。"));
    }

    // Update issues list
    m_issuesList->clear();
    if (s_lastAnalysis.hasPrompt) {
        for (const auto& issue : s_lastAnalysis.issues) {
            addIssueItem(m_issuesList, issue.text, issue.severity);
        }
    } else {
        addIssueItem(m_issuesList, QStringLiteral("暂无数据"), "info");
    }

    // Update fixes list
    m_fixesList->clear();
    if (s_lastAnalysis.hasPrompt) {
        for (const auto& f : s_lastAnalysis.fixes) {
            m_fixesList->addItem(f);
        }
    } else {
        m_fixesList->addItem(QStringLiteral("暂无数据"));
    }

    // Update scores
    auto updateScore = [](QProgressBar* bar, int value) {
        bar->setValue(value);
        auto* lbl = bar->property("valueLabel").value<QLabel*>();
        if (lbl) lbl->setText(QString::number(value));
    };
    updateScore(m_clarityBar, s_lastAnalysis.clarityScore);
    updateScore(m_completenessBar, s_lastAnalysis.completenessScore);
    updateScore(m_executabilityBar, s_lastAnalysis.executabilityScore);
}

void ReasoningPage::onApplyFix()
{
    if (!s_lastAnalysis.hasPrompt) {
        return;
    }
    // Navigate to prompt detail for manual editing
    navigateTo("page-prompt-detail");
}

void ReasoningPage::onSaveNote()
{
    if (!s_lastAnalysis.hasPrompt) {
        return;
    }

    const QString note = QString(
        "【推理分析笔记】\n"
        "提示词：%1\n"
        "分析时间：%2\n"
        "Token 估算：%3\n"
        "清晰度：%4 / 100\n"
        "完整性：%5 / 100\n"
        "可执行性：%6 / 100\n"
        "──────────────────────\n\n"
        "%7")
        .arg(s_lastAnalysis.promptTitle)
        .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss"))
        .arg(s_lastAnalysis.tokenEstimate)
        .arg(s_lastAnalysis.clarityScore)
        .arg(s_lastAnalysis.completenessScore)
        .arg(s_lastAnalysis.executabilityScore)
        .arg(s_lastAnalysis.reasoningText);

    QApplication::clipboard()->setText(note);
}
