// PreviewPage.cpp — 提示词预览页面实现
// 展示当前提示词的渲染预览、原始文本、Markdown 和 JSON 结构

#include "PreviewPage.h"
#include "core/NavigationManager.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"
#include "core/TemplateEngine.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QFrame>
#include <QApplication>
#include <QClipboard>
#include <QFormLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QJsonDocument>

namespace {

QString typeString(PromptType t)
{
    switch (t) {
    case PromptType::Text:     return QStringLiteral("文本");
    case PromptType::Image:    return QStringLiteral("图片");
    case PromptType::Video:    return QStringLiteral("视频");
    case PromptType::Audio:    return QStringLiteral("音频");
    case PromptType::Software: return QStringLiteral("软件");
    }
    return QStringLiteral("文本");
}

QString statusString(PromptStatus s)
{
    switch (s) {
    case PromptStatus::Draft:   return QStringLiteral("草稿");
    case PromptStatus::Active:  return QStringLiteral("已发布");
    case PromptStatus::Archived:return QStringLiteral("已归档");
    case PromptStatus::Pending: return QStringLiteral("待审核");
    }
    return QStringLiteral("草稿");
}

QString fmtDateTime(const QDateTime& dt)
{
    if (!dt.isValid()) return QStringLiteral("—");
    return dt.toString("yyyy-MM-dd HH:mm");
}

} // namespace

PreviewPage::PreviewPage(QWidget* parent)
    : BasePage("提示词预览", parent)
{
    buildUI();
}

void PreviewPage::buildUI()
{
    const QString promptId = AppContext::instance().currentPromptId();
    const Prompt prompt = promptId.isEmpty() ? Prompt{} : DatabaseManager::instance().getPrompt(promptId);

    auto* root = new QHBoxLayout;
    root->setSpacing(16);
    contentLayout()->addLayout(root);

    auto* leftLayout = new QVBoxLayout;
    leftLayout->setSpacing(12);
    root->addLayout(leftLayout, 1);

    buildTopBar(leftLayout);

    if (prompt.id.isEmpty()) {
        // 未选择提示词 — 占位提示
        auto* holder = new QFrame;
        auto* v = new QVBoxLayout(holder);
        v->setAlignment(Qt::AlignCenter);
        auto* icon = new QLabel;
        icon->setPixmap(IconLoader::load("file-text", 48, Brand::MutedForeground).pixmap(48, 48));
        icon->setAlignment(Qt::AlignCenter);
        auto* hint = new QLabel(QStringLiteral("请先选择一个提示词"));
        hint->setObjectName("SectionHeader");
        hint->setAlignment(Qt::AlignCenter);
        auto* sub = new QLabel(QStringLiteral("在主工作台或提示词管理中选择一条提示词以查看预览"));
        sub->setObjectName("MutedLabel");
        sub->setAlignment(Qt::AlignCenter);
        v->addStretch();
        v->addWidget(icon);
        v->addWidget(hint);
        v->addWidget(sub);
        v->addStretch();
        leftLayout->addWidget(holder, 1);
        return;
    }

    buildPreviewArea(leftLayout);

    // ---- 右侧信息面板（固定宽 300px） ----
    auto* rightFrame = new QFrame;
    rightFrame->setObjectName("InfoPanel");
    rightFrame->setFixedWidth(300);
    auto* rightLayout = new QVBoxLayout(rightFrame);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(16);
    root->addWidget(rightFrame);

    buildInfoPanel(rightLayout);
}

void PreviewPage::buildTopBar(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(12);

    m_backBtn = createSecondaryButton("返回", "back");

    auto* titleLbl = new QLabel("提示词预览");
    titleLbl->setObjectName("H1Label");

    m_copyBtn = createSecondaryButton("复制", "copy");
    m_exportBtn = createSecondaryButton("导出", "download");

    bar->addWidget(m_backBtn);
    bar->addSpacing(4);
    bar->addWidget(titleLbl);
    bar->addStretch();
    bar->addWidget(m_copyBtn);
    bar->addWidget(m_exportBtn);

    parent->addLayout(bar);

    connect(m_backBtn, &QPushButton::clicked, this, &PreviewPage::onBack);
    connect(m_copyBtn, &QPushButton::clicked, this, &PreviewPage::onCopy);
    connect(m_exportBtn, &QPushButton::clicked, this, &PreviewPage::onExport);
}

void PreviewPage::buildPreviewArea(QVBoxLayout* parent)
{
    const QString promptId = AppContext::instance().currentPromptId();
    const Prompt prompt = DatabaseManager::instance().getPrompt(promptId);

    const QString content = prompt.content.isEmpty() ? prompt.description : prompt.content;

    // 格式切换 Tab
    m_tabs = new QTabWidget;
    m_tabs->setObjectName("PreviewTabs");

    // 渲染预览（富文本）
    m_preview = new QTextBrowser;
    m_preview->setObjectName("RenderedPreview");
    m_preview->setOpenExternalLinks(false);
    m_preview->setProperty("originalContent", content);

    // 生成 HTML
    QString htmlContent;
    if (content.isEmpty()) {
        htmlContent = QStringLiteral("<p style='color:#71717a;'>暂无内容</p>");
    } else {
        htmlContent = content.toHtmlEscaped();
        htmlContent.replace("\n", "<br/>");
    }

    const QString html = QStringLiteral(
        "<div style='color:#e4e4e7; font-family: sans-serif;'>"
        "<h2 style='color:#818cf8; margin:0;'>%1</h2>"
        "<p style='color:#71717a; font-size:11px; margin:2px 0 14px;'>%2</p>"
        "<p>%3</p>"
        "</div>")
        .arg(prompt.title.toHtmlEscaped())
        .arg(prompt.description.toHtmlEscaped().isEmpty() ? QStringLiteral("无描述") : prompt.description.toHtmlEscaped())
        .arg(htmlContent);
    m_preview->setHtml(html);
    m_tabs->addTab(m_preview, "渲染预览");

    // 原始文本
    m_rawView = new QPlainTextEdit;
    m_rawView->setObjectName("MonoLabel");
    m_rawView->setReadOnly(true);
    m_rawView->setPlainText(content.isEmpty() ? QStringLiteral("暂无内容") : content);
    m_tabs->addTab(m_rawView, "原始文本");

    // Markdown 源码
    m_markdownView = new QPlainTextEdit;
    m_markdownView->setObjectName("MonoLabel");
    m_markdownView->setReadOnly(true);
    m_markdownView->setPlainText(content.isEmpty() ? QStringLiteral("暂无内容") : content);
    m_tabs->addTab(m_markdownView, "Markdown");

    // JSON 结构
    m_jsonView = new QPlainTextEdit;
    m_jsonView->setObjectName("MonoLabel");
    m_jsonView->setReadOnly(true);
    const QJsonDocument jsonDoc(prompt.toJson());
    m_jsonView->setPlainText(QString::fromUtf8(jsonDoc.toJson(QJsonDocument::Indented)));
    m_tabs->addTab(m_jsonView, "JSON");

    parent->addWidget(m_tabs, 1);

    // ---- 变量输入区（仅当检测到变量时显示） ----
    const QStringList varNames = TemplateEngine::extractVariables(content);
    if (!varNames.isEmpty()) {
        auto* varFrame = new QFrame;
        varFrame->setObjectName("Card");
        auto* varLayout = new QVBoxLayout(varFrame);
        varLayout->setContentsMargins(16, 12, 16, 12);
        varLayout->setSpacing(8);

        auto* varTitle = new QLabel(QStringLiteral("变量输入（检测到 %1 个变量）").arg(varNames.size()));
        varTitle->setObjectName("SectionHeader");
        varLayout->addWidget(varTitle);

        auto* form = new QFormLayout;
        form->setSpacing(6);
        for (const auto& varName : varNames) {
            auto* edit = new QLineEdit;
            edit->setObjectName(QStringLiteral("VarInput_%1").arg(varName));
            edit->setPlaceholderText(QStringLiteral("输入 %1 的值...").arg(varName));
            form->addRow(QStringLiteral("{{%1}}:").arg(varName), edit);
        }
        varLayout->addLayout(form);

        auto* renderBtn = createPrimaryButton("渲染预览", "play");
        renderBtn->setFixedHeight(34);
        varLayout->addWidget(renderBtn);

        parent->addWidget(varFrame);

        // 渲染按钮 — 使用 TemplateEngine::render()
        connect(renderBtn, &QPushButton::clicked, this, [this, content, varNames]() {
            QMap<QString, QString> varMap;
            for (const auto& varName : varNames) {
                auto* edit = findChild<QLineEdit*>(QStringLiteral("VarInput_%1").arg(varName));
                if (edit)
                    varMap[varName] = edit->text();
            }
            const QString rendered = TemplateEngine::render(content, varMap);

            // 更新预览
            QString htmlContent = rendered.toHtmlEscaped();
            htmlContent.replace("\n", "<br/>");
            const QString html = QStringLiteral(
                "<div style='color:#e4e4e7; font-family: sans-serif;'>"
                "<p style='color:#a5b4fc; font-weight:600; margin:0 0 8px;'>渲染结果</p>"
                "<p>%1</p>"
                "</div>").arg(htmlContent);
            m_preview->setHtml(html);
            m_rawView->setPlainText(rendered);
            m_markdownView->setPlainText(rendered);
            m_tabs->setCurrentIndex(0);
        });
    }

    // 底部信息栏：字符数 / Token 估算 / 预估费用
    auto* infoBar = new QHBoxLayout;
    infoBar->setSpacing(24);

    const int charCount = content.length();
    const int tokenEst = charCount / 4;
    const double costEst = tokenEst * 0.00001;

    auto* charLbl = new QLabel("字符数");
    charLbl->setObjectName("MutedLabel");
    m_charCount = new QLabel(QString::number(charCount));
    m_charCount->setObjectName("MonoLabel");

    auto* tokLbl = new QLabel("Token 估算");
    tokLbl->setObjectName("MutedLabel");
    m_tokenEst = new QLabel(QStringLiteral("~%1").arg(tokenEst));
    m_tokenEst->setObjectName("MonoLabel");

    auto* costLbl = new QLabel("预估费用");
    costLbl->setObjectName("MutedLabel");
    m_costEst = new QLabel(QStringLiteral("$%1").arg(costEst, 0, 'f', 4));
    m_costEst->setObjectName("MonoLabel");

    infoBar->addWidget(charLbl);
    infoBar->addWidget(m_charCount);
    infoBar->addSpacing(8);
    infoBar->addWidget(tokLbl);
    infoBar->addWidget(m_tokenEst);
    infoBar->addSpacing(8);
    infoBar->addWidget(costLbl);
    infoBar->addWidget(m_costEst);
    infoBar->addStretch();

    parent->addLayout(infoBar);
}

void PreviewPage::buildInfoPanel(QVBoxLayout* parent)
{
    const QString promptId = AppContext::instance().currentPromptId();
    const Prompt prompt = DatabaseManager::instance().getPrompt(promptId);

    // ---- 提示词元数据卡片 ----
    QVBoxLayout* metaLayout;
    auto* metaCard = createCard(metaLayout);
    parent->addWidget(metaCard);

    auto* metaTitle = new QLabel("提示词元数据");
    metaTitle->setObjectName("SectionHeader");
    metaLayout->addWidget(metaTitle);

    auto* nameRow = new QHBoxLayout;
    nameRow->setSpacing(8);
    auto* nameLabel = new QLabel("名称");
    nameLabel->setObjectName("MutedLabel");
    auto* nameValue = new QLabel(prompt.title.isEmpty() ? QStringLiteral("—") : prompt.title);
    nameValue->setObjectName("MonoLabel");
    nameValue->setWordWrap(true);
    nameRow->addWidget(nameLabel);
    nameRow->addStretch();
    nameRow->addWidget(nameValue);
    metaLayout->addLayout(nameRow);

    // 类型标签 + 状态标签
    auto* tagRow = new QHBoxLayout;
    tagRow->setSpacing(8);
    auto* typeCaption = new QLabel("类型 / 状态");
    typeCaption->setObjectName("MutedLabel");
    tagRow->addWidget(typeCaption);
    tagRow->addStretch();
    tagRow->addWidget(createTag(typeString(prompt.type), "info"));
    tagRow->addWidget(createTag(statusString(prompt.status), "default"));
    metaLayout->addLayout(tagRow);

    addInfoRow(metaLayout, "创建时间", fmtDateTime(prompt.createdAt));
    addInfoRow(metaLayout, "修改时间", fmtDateTime(prompt.updatedAt));

    // 标签列表
    if (!prompt.tags.isEmpty()) {
        auto* tagsRow = new QHBoxLayout;
        tagsRow->setSpacing(6);
        auto* tagsCap = new QLabel("标签");
        tagsCap->setObjectName("MutedLabel");
        tagsRow->addWidget(tagsCap);
        tagsRow->addStretch();
        for (const auto& tag : prompt.tags) {
            tagsRow->addWidget(createTag(tag, "default"));
        }
        metaLayout->addLayout(tagsRow);
    }

    // ---- 模型配置卡片 ----
    QVBoxLayout* modelLayout;
    auto* modelCard = createCard(modelLayout);
    parent->addWidget(modelCard);

    auto* modelTitle = new QLabel("模型配置");
    modelTitle->setObjectName("SectionHeader");
    modelLayout->addWidget(modelTitle);

    addInfoRow(modelLayout, "模型", prompt.modelId.isEmpty() ? QStringLiteral("默认") : prompt.modelId);
    addInfoRow(modelLayout, "温度", QString::number(prompt.temperature, 'f', 2));
    addInfoRow(modelLayout, "Max Token", QString::number(prompt.maxTokens));

    // ---- 安全状态卡片 ----
    QVBoxLayout* safeLayout;
    auto* safeCard = createCard(safeLayout);
    parent->addWidget(safeCard);

    auto* safeTitle = new QLabel("安全状态");
    safeTitle->setObjectName("SectionHeader");
    safeLayout->addWidget(safeTitle);

    // 安全评分行
    auto* scoreRow = new QHBoxLayout;
    scoreRow->setSpacing(8);
    auto* scoreLbl = new QLabel("安全评分");
    scoreLbl->setObjectName("MutedLabel");
    scoreRow->addWidget(scoreLbl);
    scoreRow->addStretch();
    if (prompt.securityScore < 0) {
        scoreRow->addWidget(createTag(QStringLiteral("未检测"), "warning"));
    } else if (prompt.securityScore >= 80) {
        scoreRow->addWidget(createTag(QStringLiteral("%1 良好").arg(prompt.securityScore), "success"));
    } else if (prompt.securityScore >= 60) {
        scoreRow->addWidget(createTag(QStringLiteral("%1 注意").arg(prompt.securityScore), "warning"));
    } else {
        scoreRow->addWidget(createTag(QStringLiteral("%1 风险").arg(prompt.securityScore), "error"));
    }
    safeLayout->addLayout(scoreRow);

    addInfoRow(safeLayout, "使用次数", QString::number(prompt.usageCount));
    addInfoRow(safeLayout, "版本", QStringLiteral("v%1").arg(prompt.version));

    // ---- 操作按钮区 ----
    QVBoxLayout* actionLayout;
    auto* actionCard = createCard(actionLayout);
    parent->addWidget(actionCard);

    auto* actionTitle = new QLabel("操作");
    actionTitle->setObjectName("SectionHeader");
    actionLayout->addWidget(actionTitle);

    auto* securityBtn = createPrimaryButton("安全检查", "shield");
    auto* reasoningBtn = createSecondaryButton("推理分析", "cpu");
    auto* noteBtn = createSecondaryButton("添加为笔记", "book");
    auto* editBtn = createSecondaryButton("编辑", "edit");
    auto* testBtn = createSecondaryButton("测试", "play");

    actionLayout->addWidget(securityBtn);
    actionLayout->addWidget(reasoningBtn);
    actionLayout->addWidget(noteBtn);
    actionLayout->addWidget(editBtn);
    actionLayout->addWidget(testBtn);

    parent->addStretch();

    connect(securityBtn, &QPushButton::clicked, this, &PreviewPage::onSecurityCheck);
    connect(reasoningBtn, &QPushButton::clicked, this, &PreviewPage::onReasoning);
    connect(noteBtn, &QPushButton::clicked, this, &PreviewPage::onAddNote);
    connect(editBtn, &QPushButton::clicked, this, &PreviewPage::onEdit);
    connect(testBtn, &QPushButton::clicked, this, &PreviewPage::onTest);
}

void PreviewPage::addInfoRow(QVBoxLayout* parent, const QString& label, const QString& value)
{
    auto* row = new QHBoxLayout;
    row->setSpacing(8);
    auto* l = new QLabel(label);
    l->setObjectName("MutedLabel");
    auto* v = new QLabel(value);
    v->setObjectName("MonoLabel");
    v->setWordWrap(true);
    row->addWidget(l);
    row->addStretch();
    row->addWidget(v);
    parent->addLayout(row);
}

void PreviewPage::onBack()
{
    NavigationManager::instance().navigateTo("page-workspace");
}

void PreviewPage::onCopy()
{
    const QString promptId = AppContext::instance().currentPromptId();
    if (promptId.isEmpty()) return;
    const Prompt prompt = DatabaseManager::instance().getPrompt(promptId);
    const QString content = prompt.content.isEmpty() ? prompt.description : prompt.content;
    QApplication::clipboard()->setText(content);
}

void PreviewPage::onExport()
{
    NavigationManager::instance().navigateTo("page-export-center");
}

void PreviewPage::onSecurityCheck()
{
    NavigationManager::instance().navigateTo("page-security");
}

void PreviewPage::onReasoning()
{
    NavigationManager::instance().navigateTo("page-reasoning");
}

void PreviewPage::onAddNote()
{
    NavigationManager::instance().navigateTo("page-notes");
}

void PreviewPage::onEdit()
{
    NavigationManager::instance().navigateTo("page-prompt-detail");
}

void PreviewPage::onTest()
{
    NavigationManager::instance().navigateTo("page-playground");
}
