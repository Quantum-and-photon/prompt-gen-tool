// PromptDetailPage.cpp — 提示词详情实现

#include "PromptDetailPage.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"
#include "core/PromptService.h"
#include "core/ExportService.h"
#include "core/NavigationManager.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QFrame>
#include <QPushButton>
#include <QApplication>
#include <QClipboard>
#include <QFileDialog>
#include <QMessageBox>

// ============================================================
//  本文件辅助
// ============================================================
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

    // 取当前选中提示词
    Prompt currentPrompt()
    {
        const QString id = AppContext::instance().currentPromptId();
        if (id.isEmpty()) return Prompt{};
        return DatabaseManager::instance().getPrompt(id);
    }
}

// ============================================================
//  PromptDetailPage — 提示词详情
// ============================================================

PromptDetailPage::PromptDetailPage(QWidget* parent)
    : BasePage("提示词详情", parent)
    , m_nameLabel(nullptr)
    , m_descLabel(nullptr)
    , m_contentEdit(nullptr)
    , m_versionLabel(nullptr)
    , m_createdLabel(nullptr)
    , m_modifiedLabel(nullptr)
{
    buildUI();
}

void PromptDetailPage::buildUI()
{
    // ---- 顶部操作栏：返回 + 标题 + 编辑 + 删除 ----
    auto* topBar = new QHBoxLayout;
    topBar->setSpacing(12);

    auto* backBtn   = createSecondaryButton("返回", "arrow-left");
    auto* titleLbl  = new QLabel("提示词详情");
    titleLbl->setObjectName("H1Label");
    auto* editBtn   = createSecondaryButton("编辑", "pencil");
    auto* deleteBtn = createSecondaryButton("删除", "trash-2");

    topBar->addWidget(backBtn);
    topBar->addSpacing(4);
    topBar->addWidget(titleLbl);
    topBar->addStretch();
    topBar->addWidget(editBtn);
    topBar->addWidget(deleteBtn);
    contentLayout()->addLayout(topBar);

    connect(backBtn,   &QPushButton::clicked, this, &PromptDetailPage::onBack);
    connect(editBtn,   &QPushButton::clicked, this, &PromptDetailPage::onEdit);
    connect(deleteBtn, &QPushButton::clicked, this, &PromptDetailPage::onDelete);

    // ---- 未选择提示词时给出提示 ----
    const QString promptId = AppContext::instance().currentPromptId();
    if (promptId.isEmpty()) {
        auto* holder = new QFrame;
        auto* v = new QVBoxLayout(holder);
        v->setAlignment(Qt::AlignCenter);
        auto* icon = new QLabel;
        icon->setPixmap(IconLoader::load("file-text", 48, Brand::MutedForeground).pixmap(48, 48));
        icon->setAlignment(Qt::AlignCenter);
        auto* hint = new QLabel(QStringLiteral("请先选择一个提示词"));
        hint->setObjectName("SectionHeader");
        hint->setAlignment(Qt::AlignCenter);
        auto* sub = new QLabel(QStringLiteral("在主工作台或提示词管理中选择一条提示词以查看详情"));
        sub->setObjectName("MutedLabel");
        sub->setAlignment(Qt::AlignCenter);
        v->addStretch();
        v->addWidget(icon);
        v->addWidget(hint);
        v->addWidget(sub);
        v->addStretch();
        contentLayout()->addWidget(holder, 1);
        return;
    }

    // ---- 主区域：左主信息(flex 1) + 右信息面板(300) ----
    auto* mainLayout = new QHBoxLayout;
    mainLayout->setSpacing(16);
    mainLayout->setContentsMargins(0, 0, 0, 0);

    auto* leftPanel = createLeftMainPanel();
    mainLayout->addWidget(leftPanel, 1);

    auto* rightPanel = createRightInfoPanel();
    rightPanel->setFixedWidth(300);
    mainLayout->addWidget(rightPanel);

    contentLayout()->addLayout(mainLayout, 1);
}

// ------------------------------------------------------------
//  左侧主区域
// ------------------------------------------------------------

QWidget* PromptDetailPage::createLeftMainPanel()
{
    auto* container = new QVBoxLayout;
    container->setSpacing(16);
    container->setContentsMargins(0, 0, 0, 0);

    buildBasicInfoCard(container);
    buildContentCard(container);
    buildVersionInfoCard(container);

    auto* wrapper = new QWidget;
    wrapper->setLayout(container);
    return wrapper;
}

void PromptDetailPage::buildBasicInfoCard(QVBoxLayout* parent)
{
    const Prompt p = currentPrompt();

    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    parent->addWidget(card);

    // 名称
    m_nameLabel = new QLabel(p.title.isEmpty() ? QStringLiteral("(未命名提示词)") : p.title);
    m_nameLabel->setObjectName("SectionHeader");
    m_nameLabel->setStyleSheet("font-size: 18px;");
    cardLayout->addWidget(m_nameLabel);

    // 描述
    m_descLabel = new QLabel(p.description.isEmpty() ? QStringLiteral("暂无描述") : p.description);
    m_descLabel->setObjectName("MutedLabel");
    m_descLabel->setWordWrap(true);
    cardLayout->addWidget(m_descLabel);

    // 类型 + 状态标签
    auto* typeRow = new QHBoxLayout;
    typeRow->setSpacing(8);
    auto* typeTitle = new QLabel("类型：");
    typeTitle->setObjectName("MutedLabel");
    typeRow->addWidget(typeTitle);
    typeRow->addWidget(createTag(typeString(p.type), "info"));
    const QString statusTagType =
        (p.status == PromptStatus::Active) ? "success" :
        (p.status == PromptStatus::Pending) ? "warning" :
        (p.status == PromptStatus::Archived) ? "default" : "default";
    typeRow->addWidget(createTag(statusString(p.status), statusTagType));
    typeRow->addStretch();
    cardLayout->addLayout(typeRow);

    // 角色标签（查表）
    auto* roleRow = new QHBoxLayout;
    roleRow->setSpacing(8);
    auto* roleTitle = new QLabel("角色：");
    roleTitle->setObjectName("MutedLabel");
    roleRow->addWidget(roleTitle);
    if (!p.roleId.isEmpty()) {
        Role r = DatabaseManager::instance().getRole(p.roleId);
        if (!r.name.isEmpty()) {
            roleRow->addWidget(createTag(r.name, "success"));
        } else {
            roleRow->addWidget(createTag(QStringLiteral("未指定"), "default"));
        }
    } else {
        roleRow->addWidget(createTag(QStringLiteral("未指定"), "default"));
    }
    roleRow->addStretch();
    cardLayout->addLayout(roleRow);

    // 标签
    auto* tagRow = new QHBoxLayout;
    tagRow->setSpacing(8);
    auto* tagTitle = new QLabel("标签：");
    tagTitle->setObjectName("MutedLabel");
    tagRow->addWidget(tagTitle);
    if (p.tags.isEmpty()) {
        tagRow->addWidget(createTag(QStringLiteral("无"), "default"));
    } else {
        for (const auto& t : p.tags)
            tagRow->addWidget(createTag(t, "info"));
    }
    tagRow->addStretch();
    cardLayout->addLayout(tagRow);
}

void PromptDetailPage::buildContentCard(QVBoxLayout* parent)
{
    const Prompt p = currentPrompt();

    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    parent->addWidget(card, 1); // 占据主要空间

    auto* header = new QHBoxLayout;
    auto* title = new QLabel("提示词内容");
    title->setObjectName("SectionHeader");
    auto* hint = new QLabel("只读 · Mono 字体");
    hint->setObjectName("MutedLabel");
    header->addWidget(title);
    header->addStretch();
    header->addWidget(hint);
    cardLayout->addLayout(header);

    m_contentEdit = new QTextEdit;
    m_contentEdit->setReadOnly(true);
    m_contentEdit->setObjectName("MonoLabel");
    m_contentEdit->setFontFamily(Brand::FontMono);
    m_contentEdit->setPlainText(p.content.isEmpty() ? QStringLiteral("（暂无内容）") : p.content);
    cardLayout->addWidget(m_contentEdit, 1);
}

void PromptDetailPage::buildVersionInfoCard(QVBoxLayout* parent)
{
    const Prompt p = currentPrompt();

    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    parent->addWidget(card);

    auto* title = new QLabel("版本信息");
    title->setObjectName("SectionHeader");
    cardLayout->addWidget(title);

    auto* grid = new QGridLayout;
    grid->setSpacing(10);

    auto* vTitle = new QLabel("当前版本");
    vTitle->setObjectName("MutedLabel");
    grid->addWidget(vTitle, 0, 0);
    m_versionLabel = new QLabel(QStringLiteral("v%1").arg(p.version));
    m_versionLabel->setObjectName("MonoLabel");
    grid->addWidget(m_versionLabel, 0, 1);

    auto* cTitle = new QLabel("创建时间");
    cTitle->setObjectName("MutedLabel");
    grid->addWidget(cTitle, 1, 0);
    m_createdLabel = new QLabel(fmtDateTime(p.createdAt));
    grid->addWidget(m_createdLabel, 1, 1);

    auto* mTitle = new QLabel("修改时间");
    mTitle->setObjectName("MutedLabel");
    grid->addWidget(mTitle, 2, 0);
    m_modifiedLabel = new QLabel(fmtDateTime(p.updatedAt));
    grid->addWidget(m_modifiedLabel, 2, 1);

    cardLayout->addLayout(grid);
}

// ------------------------------------------------------------
//  右侧信息面板
// ------------------------------------------------------------

QWidget* PromptDetailPage::createRightInfoPanel()
{
    auto* container = new QVBoxLayout;
    container->setSpacing(16);
    container->setContentsMargins(0, 0, 0, 0);

    buildSafetyCard(container);
    buildUsageCard(container);
    buildCompatibilityCard(container);

    // 操作按钮
    auto* securityBtn = createPrimaryButton("安全检查", "shield-check");
    securityBtn->setMinimumHeight(38);
    connect(securityBtn, &QPushButton::clicked, this, &PromptDetailPage::onTest);
    container->addWidget(securityBtn);

    auto* exportBtn = createSecondaryButton("导出", "download");
    exportBtn->setMinimumHeight(36);
    connect(exportBtn, &QPushButton::clicked, this, &PromptDetailPage::onPreview);
    container->addWidget(exportBtn);

    auto* historyBtn = createSecondaryButton("版本历史", "clock");
    historyBtn->setMinimumHeight(36);
    connect(historyBtn, &QPushButton::clicked, this, &PromptDetailPage::onVersionHistory);
    container->addWidget(historyBtn);

    auto* dupBtn = createSecondaryButton("创建副本", "copy");
    dupBtn->setMinimumHeight(36);
    connect(dupBtn, &QPushButton::clicked, this, &PromptDetailPage::onCopy);
    container->addWidget(dupBtn);

    container->addStretch();

    auto* wrapper = new QWidget;
    wrapper->setLayout(container);
    return wrapper;
}

void PromptDetailPage::buildSafetyCard(QVBoxLayout* parent)
{
    const Prompt p = currentPrompt();

    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    parent->addWidget(card);

    auto* header = new QHBoxLayout;
    auto* title = new QLabel("安全评分");
    title->setObjectName("SectionHeader");
    header->addWidget(title);
    header->addStretch();
    auto* iconLbl = new QLabel;
    iconLbl->setPixmap(IconLoader::load("shield-check", 16, Brand::Primary).pixmap(16, 16));
    header->addWidget(iconLbl);
    cardLayout->addLayout(header);

    auto* scoreRow = new QHBoxLayout;
    const bool scored = (p.securityScore >= 0);
    auto* score = new QLabel(scored ? QString::number(p.securityScore) : QStringLiteral("--"));
    QString scoreColor = !scored ? Brand::MutedForeground :
                         (p.securityScore >= 90 ? "#22c55e" :
                          (p.securityScore >= 70 ? "#f59e0b" : "#ef4444"));
    score->setStyleSheet(QString("color:%1; font-size:32px; font-weight:700;").arg(scoreColor));
    auto* unit = new QLabel("/ 100");
    unit->setObjectName("MutedLabel");
    unit->setAlignment(Qt::AlignBottom | Qt::AlignLeft);
    scoreRow->addWidget(score);
    scoreRow->addWidget(unit);
    scoreRow->addStretch();
    cardLayout->addLayout(scoreRow);

    auto* status = new QLabel(scored ? QStringLiteral("已检测 · 见安全检查页详情")
                                     : QStringLiteral("尚未进行安全检测"));
    status->setObjectName("MonoLabel");
    cardLayout->addWidget(status);
}

void PromptDetailPage::buildUsageCard(QVBoxLayout* parent)
{
    const Prompt p = currentPrompt();

    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    parent->addWidget(card);

    auto* title = new QLabel("使用统计");
    title->setObjectName("SectionHeader");
    cardLayout->addWidget(title);

    auto makeMuted = []() {
        auto* l = new QLabel;
        l->setObjectName("MutedLabel");
        return l;
    };

    const QStringList labels = {"使用次数", "温度", "Max Tokens"};
    const QStringList values = {
        QString::number(p.usageCount),
        QString::number(p.temperature, 'f', 2),
        QString::number(p.maxTokens)
    };

    auto* grid = new QGridLayout;
    grid->setSpacing(8);
    for (int i = 0; i < labels.size(); ++i) {
        auto* l = makeMuted();
        l->setText(labels[i]);
        auto* v = new QLabel(values[i]);
        v->setObjectName("MonoLabel");
        grid->addWidget(l, i, 0);
        grid->addWidget(v, i, 1);
    }
    cardLayout->addLayout(grid);
}

void PromptDetailPage::buildCompatibilityCard(QVBoxLayout* parent)
{
    const Prompt p = currentPrompt();

    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    parent->addWidget(card);

    auto* title = new QLabel("模型与标签");
    title->setObjectName("SectionHeader");
    cardLayout->addWidget(title);

    auto* modelCap = new QLabel(QStringLiteral("默认模型"));
    modelCap->setObjectName("MutedLabel");
    cardLayout->addWidget(modelCap);

    auto* modelRow = new QHBoxLayout;
    modelRow->setSpacing(6);
    modelRow->addWidget(createTag(p.modelId.isEmpty() ? QStringLiteral("系统默认") : p.modelId, "success"));
    modelRow->addStretch();
    cardLayout->addLayout(modelRow);

    auto* tagCap = new QLabel(QStringLiteral("标签"));
    tagCap->setObjectName("MutedLabel");
    cardLayout->addWidget(tagCap);

    auto* tagRow = new QHBoxLayout;
    tagRow->setSpacing(6);
    if (p.tags.isEmpty()) {
        tagRow->addWidget(createTag(QStringLiteral("无"), "default"));
    } else {
        for (const auto& t : p.tags)
            tagRow->addWidget(createTag(t, "info"));
    }
    tagRow->addStretch();
    cardLayout->addLayout(tagRow);
    cardLayout->addStretch();
}

// ------------------------------------------------------------
//  槽函数
// ------------------------------------------------------------

void PromptDetailPage::onBack()
{
    NavigationManager::instance().navigateTo("page-management");
}

void PromptDetailPage::onEdit()
{
    // 进入主工作台编辑当前提示词
    NavigationManager::instance().navigateTo("page-workspace");
}

void PromptDetailPage::onDelete()
{
    const QString id = AppContext::instance().currentPromptId();
    if (id.isEmpty()) return;

    const Prompt p = DatabaseManager::instance().getPrompt(id);
    const auto ret = QMessageBox::question(this,
        QStringLiteral("删除提示词"),
        QStringLiteral("确认删除提示词「%1」？此操作不可撤销。")
            .arg(p.title.isEmpty() ? QStringLiteral("未命名") : p.title),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    if (PromptService::instance().deletePrompt(id)) {
        AppContext::instance().setCurrentPromptId(QString());
        NavigationManager::instance().navigateTo("page-management");
    } else {
        QMessageBox::warning(this, QStringLiteral("删除失败"),
            QStringLiteral("删除提示词失败，请重试。"));
    }
}

void PromptDetailPage::onTest()
{
    // 跳转安全检查页
    NavigationManager::instance().navigateTo("page-security");
}

void PromptDetailPage::onPreview()
{
    // 导出当前提示词
    const QString id = AppContext::instance().currentPromptId();
    if (id.isEmpty()) return;
    const Prompt p = DatabaseManager::instance().getPrompt(id);

    const QString path = QFileDialog::getSaveFileName(this,
        QStringLiteral("导出提示词"),
        p.title.isEmpty() ? QStringLiteral("prompt") : p.title + ".md",
        QStringLiteral("Markdown (*.md);;JSON (*.json);;文本 (*.txt);;HTML (*.html)"));
    if (path.isEmpty()) return;

    QString fmt = "markdown";
    if (path.endsWith(".json", Qt::CaseInsensitive))      fmt = "json";
    else if (path.endsWith(".txt", Qt::CaseInsensitive))  fmt = "txt";
    else if (path.endsWith(".html", Qt::CaseInsensitive)) fmt = "html";

    if (ExportService::instance().exportToFile(p, path, fmt)) {
        QMessageBox::information(this, QStringLiteral("导出成功"),
            QStringLiteral("已导出到：%1").arg(path));
    } else {
        QMessageBox::warning(this, QStringLiteral("导出失败"),
            QStringLiteral("无法写入文件：%1").arg(path));
    }
}

void PromptDetailPage::onVersionHistory()
{
    NavigationManager::instance().navigateTo("page-version-history");
}

void PromptDetailPage::onCopy()
{
    // 创建副本
    const QString id = AppContext::instance().currentPromptId();
    if (id.isEmpty()) return;
    if (PromptService::instance().duplicatePrompt(id)) {
        QMessageBox::information(this, QStringLiteral("已创建副本"),
            QStringLiteral("已基于当前提示词创建副本，可在提示词管理中查看。"));
    } else {
        QMessageBox::warning(this, QStringLiteral("操作失败"),
            QStringLiteral("创建副本失败，请重试。"));
    }
}
