// RoleDetailPage.cpp — 角色详情实现（真实数据）

#include "RoleDetailPage.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"
#include "core/NavigationManager.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QFrame>
#include <QPushButton>
#include <QHeaderView>
#include <QTableWidgetItem>
#include <QComboBox>
#include <QInputDialog>
#include <QMessageBox>
#include <QUuid>
#include <QDateTime>
#include <QSignalBlocker>

// ============================================================
//  本文件辅助
// ============================================================
namespace {
    QString promptTypeText(PromptType t)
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

    QString promptStatusText(PromptStatus s)
    {
        switch (s) {
        case PromptStatus::Draft:   return QStringLiteral("草稿");
        case PromptStatus::Active:  return QStringLiteral("已发布");
        case PromptStatus::Archived:return QStringLiteral("已归档");
        case PromptStatus::Pending: return QStringLiteral("待审核");
        }
        return QStringLiteral("草稿");
    }
}

// ============================================================
//  RoleDetailPage — 角色详情
// ============================================================

RoleDetailPage::RoleDetailPage(QWidget* parent)
    : BasePage("角色详情", parent)
    , m_roleNameLabel(nullptr)
    , m_roleDescLabel(nullptr)
    , m_systemPromptEdit(nullptr)
    , m_tempLabel(nullptr)
    , m_maxTokenLabel(nullptr)
    , m_topPLabel(nullptr)
    , m_promptsTable(nullptr)
    , m_roleCombo(nullptr)
    , m_promptsCountLabel(nullptr)
    , m_capLayout(nullptr)
{
    buildUI();
    refreshRoles();
    loadRoleDetail();
}

void RoleDetailPage::buildUI()
{
    buildTopBar(contentLayout());
    buildRoleInfoCard(contentLayout());
    buildRoleConfigCard(contentLayout());
    buildAssociatedPromptsCard(contentLayout());
    buildBottomBar(contentLayout());

    contentLayout()->addStretch();
}

// ------------------------------------------------------------
//  顶部操作栏：返回 + 标题 + 角色切换 + 新增
// ------------------------------------------------------------

void RoleDetailPage::buildTopBar(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(12);

    auto* backBtn = createSecondaryButton("返回", "arrow-left");
    auto* titleLbl = new QLabel("角色详情");
    titleLbl->setObjectName("H1Label");

    bar->addWidget(backBtn);
    bar->addSpacing(4);
    bar->addWidget(titleLbl);
    bar->addStretch();

    auto* roleCap = new QLabel("当前角色：");
    roleCap->setObjectName("MutedLabel");
    m_roleCombo = new QComboBox;
    m_roleCombo->setMinimumWidth(220);
    m_roleCombo->setStyleSheet(QString(
        "QComboBox { background-color: %1; border: 1px solid %2; border-radius: 8px; "
        "padding: 4px 10px; color: %3; }"
        "QComboBox::drop-down { border: none; width: 22px; }"
        "QComboBox QAbstractItemView { background-color: %1; color: %3; "
        "selection-background-color: %4; }")
        .arg(Brand::Popover, Brand::Border, Brand::Foreground, Brand::Primary));

    auto* addBtn = createPrimaryButton("新增角色", "plus");

    bar->addWidget(roleCap);
    bar->addWidget(m_roleCombo);
    bar->addSpacing(8);
    bar->addWidget(addBtn);
    parent->addLayout(bar);

    connect(backBtn, &QPushButton::clicked, this, &RoleDetailPage::onBack);
    connect(m_roleCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) {
                const QString id = m_roleCombo->currentData().toString();
                if (id != m_currentRoleId) {
                    m_currentRoleId = id;
                    loadRoleDetail();
                }
            });
    connect(addBtn, &QPushButton::clicked, this, [this]() {
        bool ok = false;
        const QString name = QInputDialog::getText(this,
            QStringLiteral("新增角色"), QStringLiteral("角色名称："),
            QLineEdit::Normal, QString(), &ok);
        if (!ok || name.trimmed().isEmpty()) return;

        bool ok2 = false;
        const QString desc = QInputDialog::getText(this,
            QStringLiteral("角色描述"), QStringLiteral("简短描述（可留空）："),
            QLineEdit::Normal, QString(), &ok2);

        Role r;
        r.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        r.name = name.trimmed();
        r.description = ok2 ? desc.trimmed() : QString();
        r.systemPrompt = QStringLiteral("# 角色设定\n你是一位%1，请根据用户需求提供专业支持。").arg(r.name);
        r.icon = QStringLiteral("sparkles");
        r.createdAt = QDateTime::currentDateTime();

        if (DatabaseManager::instance().insertRole(r)) {
            refreshRoles();
            // 选中新创建的角色
            for (int i = 0; i < m_roleCombo->count(); ++i) {
                if (m_roleCombo->itemData(i).toString() == r.id) {
                    m_roleCombo->setCurrentIndex(i);
                    break;
                }
            }
            QMessageBox::information(this, QStringLiteral("已创建"),
                QStringLiteral("角色「%1」已创建，可在下方编辑详情。").arg(r.name));
        } else {
            QMessageBox::warning(this, QStringLiteral("操作失败"),
                QStringLiteral("创建角色失败，请重试。"));
        }
    });
}

// ------------------------------------------------------------
//  角色信息卡片
// ------------------------------------------------------------

void RoleDetailPage::buildRoleInfoCard(QVBoxLayout* parent)
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    parent->addWidget(card);

    // 头部：图标 + 名称 + 描述
    auto* headerRow = new QHBoxLayout;
    headerRow->setSpacing(16);

    auto* iconBox = new QLabel;
    iconBox->setPixmap(IconLoader::load("sparkles", 24, Brand::Primary).pixmap(24, 24));
    iconBox->setFixedSize(56, 56);
    iconBox->setAlignment(Qt::AlignCenter);
    iconBox->setStyleSheet(
        "background-color: rgba(129,140,248,0.12); border-radius: 12px;");
    headerRow->addWidget(iconBox);

    auto* titleBox = new QVBoxLayout;
    titleBox->setSpacing(6);

    m_roleNameLabel = new QLabel(QStringLiteral("—"));
    m_roleNameLabel->setObjectName("SectionHeader");
    m_roleNameLabel->setStyleSheet("font-size: 20px; font-weight: 700;");
    titleBox->addWidget(m_roleNameLabel);

    m_roleDescLabel = new QLabel(QStringLiteral("—"));
    m_roleDescLabel->setObjectName("MutedLabel");
    m_roleDescLabel->setWordWrap(true);
    titleBox->addWidget(m_roleDescLabel);

    headerRow->addLayout(titleBox, 1);
    cardLayout->addLayout(headerRow);

    // 分隔线
    auto* sep = new QFrame;
    sep->setFrameShape(QFrame::HLine);
    sep->setStyleSheet(QString("color: %1;").arg(Brand::Border));
    cardLayout->addWidget(sep);

    // 能力标签 pills（动态填充）
    auto* styleTitle = new QLabel("能力标签");
    styleTitle->setObjectName("MutedLabel");
    cardLayout->addWidget(styleTitle);

    m_capLayout = new QHBoxLayout;
    m_capLayout->setSpacing(8);
    cardLayout->addLayout(m_capLayout);
}

// ------------------------------------------------------------
//  角色配置区：系统提示词 + 角色属性
// ------------------------------------------------------------

void RoleDetailPage::buildRoleConfigCard(QVBoxLayout* parent)
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    parent->addWidget(card);

    auto* header = new QHBoxLayout;
    auto* title = new QLabel("角色配置");
    title->setObjectName("SectionHeader");
    auto* hint = new QLabel("系统提示词 · 只读");
    hint->setObjectName("MutedLabel");
    header->addWidget(title);
    header->addStretch();
    header->addWidget(hint);
    cardLayout->addLayout(header);

    // 系统提示词
    m_systemPromptEdit = new QTextEdit;
    m_systemPromptEdit->setReadOnly(true);
    m_systemPromptEdit->setObjectName("MonoLabel");
    QFont monoFont;
    QStringList monoFamilies = Brand::FontMono.split(',', Qt::SkipEmptyParts);
    for (auto& f : monoFamilies) f = f.trimmed();
    monoFont.setFamilies(monoFamilies);
    monoFont.setPointSize(10);
    monoFont.setStyleHint(QFont::Monospace);
    m_systemPromptEdit->setFont(monoFont);
    m_systemPromptEdit->setMinimumHeight(180);
    cardLayout->addWidget(m_systemPromptEdit, 1);

    // 角色属性：使用次数 / 输出风格 / 创建时间
    auto* paramTitle = new QLabel("角色属性");
    paramTitle->setObjectName("MutedLabel");
    cardLayout->addWidget(paramTitle);

    auto* paramGrid = new QGridLayout;
    paramGrid->setSpacing(12);

    auto makeParam = [this](const QString& caption, QLabel*& valueLbl) {
        auto* cap = new QLabel(caption);
        cap->setObjectName("MutedLabel");
        valueLbl = new QLabel(QStringLiteral("—"));
        valueLbl->setObjectName("MonoLabel");
        valueLbl->setStyleSheet("font-size: 16px; font-weight: 600; color: " + Brand::Primary + ";");
        auto* box = new QVBoxLayout;
        box->setSpacing(4);
        box->addWidget(cap);
        box->addWidget(valueLbl);
        auto* frame = new QFrame;
        frame->setObjectName("Card");
        auto* inner = new QHBoxLayout(frame);
        inner->setContentsMargins(16, 12, 16, 12);
        inner->addLayout(box);
        return frame;
    };

    paramGrid->addWidget(makeParam(QStringLiteral("使用次数"), m_tempLabel), 0, 0);
    paramGrid->addWidget(makeParam(QStringLiteral("输出风格"), m_maxTokenLabel), 0, 1);
    paramGrid->addWidget(makeParam(QStringLiteral("创建时间"), m_topPLabel), 0, 2);

    paramGrid->setColumnStretch(0, 1);
    paramGrid->setColumnStretch(1, 1);
    paramGrid->setColumnStretch(2, 1);
    cardLayout->addLayout(paramGrid);
}

// ------------------------------------------------------------
//  关联提示词列表
// ------------------------------------------------------------

void RoleDetailPage::buildAssociatedPromptsCard(QVBoxLayout* parent)
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    parent->addWidget(card);

    auto* header = new QHBoxLayout;
    auto* title = new QLabel("关联提示词");
    title->setObjectName("SectionHeader");
    m_promptsCountLabel = new QLabel(QStringLiteral("共 0 条"));
    m_promptsCountLabel->setObjectName("MutedLabel");
    header->addWidget(title);
    header->addStretch();
    header->addWidget(m_promptsCountLabel);
    cardLayout->addLayout(header);

    m_promptsTable = new QTableWidget(0, 5);
    m_promptsTable->setObjectName("PromptTable");
    m_promptsTable->setHorizontalHeaderLabels(
        {"名称", "类型", "安全评分", "使用次数", "状态"});
    m_promptsTable->verticalHeader()->setVisible(false);
    m_promptsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_promptsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_promptsTable->setAlternatingRowColors(true);
    m_promptsTable->setStyleSheet(QString(
        "QTableWidget { background-color: %1; border: 1px solid %2; border-radius: 8px; "
        "gridline-color: %2; color: %3; font-size: 13px; }"
        "QTableWidget::item { padding: 8px 6px; border: none; }"
        "QTableWidget::item:selected { background-color: rgba(129,140,248,0.18); color: %4; }"
        "QHeaderView::section { background-color: %5; color: %3; padding: 8px 6px; "
        "border: none; border-bottom: 1px solid %2; font-weight: 600; }")
        .arg(Brand::Card, Brand::Border, Brand::Foreground, Brand::PrimaryLight, Brand::Popover));
    m_promptsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_promptsTable->horizontalHeader()->setHighlightSections(false);
    m_promptsTable->setMinimumHeight(280);

    cardLayout->addWidget(m_promptsTable);
}

void RoleDetailPage::populatePromptsTable()
{
    if (!m_promptsTable) return;

    QList<Prompt> all = DatabaseManager::instance().allPrompts();
    QList<Prompt> matched;
    for (const auto& p : all)
        if (!m_currentRoleId.isEmpty() && p.roleId == m_currentRoleId)
            matched.append(p);

    m_promptsCountLabel->setText(QStringLiteral("共 %1 条").arg(matched.size()));
    m_promptsTable->setRowCount(matched.size());

    for (int i = 0; i < matched.size(); ++i) {
        const auto& p = matched[i];

        m_promptsTable->setItem(i, 0,
            new QTableWidgetItem(p.title.isEmpty() ? QStringLiteral("(无标题)") : p.title));
        m_promptsTable->setItem(i, 1, new QTableWidgetItem(promptTypeText(p.type)));

        // 安全评分着色
        auto* scoreItem = new QTableWidgetItem(
            p.securityScore < 0 ? QStringLiteral("未检测") : QString::number(p.securityScore));
        scoreItem->setTextAlignment(Qt::AlignCenter);
        const int score = p.securityScore;
        const QString scoreColor = score >= 90 ? "#22c55e" :
                                   score >= 80 ? "#f59e0b" :
                                   score >= 0  ? "#ef4444" : Brand::MutedForeground;
        scoreItem->setForeground(QColor(scoreColor));
        m_promptsTable->setItem(i, 2, scoreItem);

        auto* usageItem = new QTableWidgetItem(QString::number(p.usageCount));
        usageItem->setTextAlignment(Qt::AlignCenter);
        usageItem->setForeground(QColor(Brand::MutedForeground));
        m_promptsTable->setItem(i, 3, usageItem);

        auto* statusItem = new QTableWidgetItem(promptStatusText(p.status));
        statusItem->setTextAlignment(Qt::AlignCenter);
        const QString statusColor = p.status == PromptStatus::Active ? "#22c55e" :
                                    p.status == PromptStatus::Pending ? "#f59e0b" :
                                    Brand::MutedForeground;
        statusItem->setForeground(QColor(statusColor));
        m_promptsTable->setItem(i, 4, statusItem);
    }

    m_promptsTable->resizeColumnsToContents();
    m_promptsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    for (int i = 0; i < m_promptsTable->rowCount(); ++i)
        m_promptsTable->setRowHeight(i, 42);
}

// ------------------------------------------------------------
//  底部操作栏
// ------------------------------------------------------------

void RoleDetailPage::buildBottomBar(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(12);

    auto* useBtn = createPrimaryButton("使用此角色生成", "sparkles");
    useBtn->setMinimumHeight(40);
    useBtn->setMinimumWidth(180);

    auto* editBtn = createSecondaryButton("编辑角色", "pencil");
    editBtn->setMinimumHeight(38);

    auto* deleteBtn = createSecondaryButton("删除角色", "trash-2");
    deleteBtn->setMinimumHeight(38);

    bar->addStretch();
    bar->addWidget(useBtn);
    bar->addWidget(editBtn);
    bar->addWidget(deleteBtn);
    parent->addLayout(bar);

    connect(useBtn, &QPushButton::clicked, this, &RoleDetailPage::onUseRole);
    connect(editBtn, &QPushButton::clicked, this, &RoleDetailPage::onEdit);
    connect(deleteBtn, &QPushButton::clicked, this, &RoleDetailPage::onDelete);
}

// ------------------------------------------------------------
//  真实数据加载
// ------------------------------------------------------------

void RoleDetailPage::refreshRoles()
{
    if (!m_roleCombo) return;
    QSignalBlocker blocker(m_roleCombo);

    m_roleCombo->clear();
    QList<Role> roles = DatabaseManager::instance().allRoles();

    if (roles.isEmpty()) {
        m_currentRoleId.clear();
        m_roleCombo->addItem(QStringLiteral("暂无角色"), QString());
        return;
    }

    for (const auto& r : roles)
        m_roleCombo->addItem(r.name.isEmpty() ? QStringLiteral("(未命名)") : r.name, r.id);

    m_currentRoleId = roles.first().id;
    m_roleCombo->setCurrentIndex(0);
}

void RoleDetailPage::loadRoleDetail()
{
    // 清空能力标签
    if (m_capLayout) {
        QLayoutItem* it;
        while ((it = m_capLayout->takeAt(0)) != nullptr) {
            if (it->widget()) delete it->widget();
            delete it;
        }
    }

    if (m_currentRoleId.isEmpty()) {
        m_roleNameLabel->setText(QStringLiteral("暂无数据"));
        m_roleDescLabel->setText(QStringLiteral("请先创建一个角色。"));
        m_systemPromptEdit->setPlainText(QString());
        m_tempLabel->setText("—");
        m_maxTokenLabel->setText("—");
        m_topPLabel->setText("—");
        auto* empty = new QLabel(QStringLiteral("暂无能力标签"));
        empty->setObjectName("MutedLabel");
        m_capLayout->addWidget(empty);
        m_capLayout->addStretch();
        populatePromptsTable();
        return;
    }

    const Role r = DatabaseManager::instance().getRole(m_currentRoleId);
    if (r.id.isEmpty()) {
        m_roleNameLabel->setText(QStringLiteral("未找到角色"));
        m_roleDescLabel->setText(QStringLiteral("该角色可能已被删除。"));
        populatePromptsTable();
        return;
    }

    m_roleNameLabel->setText(r.name.isEmpty() ? QStringLiteral("(未命名)") : r.name);
    m_roleDescLabel->setText(r.description.isEmpty() ? QStringLiteral("暂无描述") : r.description);
    m_systemPromptEdit->setPlainText(
        r.systemPrompt.isEmpty() ? QStringLiteral("（未配置系统提示词）") : r.systemPrompt);

    // 能力标签
    if (r.capabilities.isEmpty()) {
        auto* empty = new QLabel(QStringLiteral("暂无能力标签"));
        empty->setObjectName("MutedLabel");
        m_capLayout->addWidget(empty);
    } else {
        const QStringList types = {"info", "success", "warning", "default"};
        for (int i = 0; i < r.capabilities.size(); ++i)
            m_capLayout->addWidget(createTag(r.capabilities[i], types[i % types.size()]));
    }
    m_capLayout->addStretch();

    // 角色属性
    m_tempLabel->setText(QString::number(r.usageCount));
    m_maxTokenLabel->setText(r.outputStyle.isEmpty() ? QStringLiteral("默认") : r.outputStyle);
    m_topPLabel->setText(r.createdAt.isValid()
                         ? r.createdAt.toString("yyyy-MM-dd")
                         : QStringLiteral("—"));

    populatePromptsTable();
}

// ------------------------------------------------------------
//  槽函数
// ------------------------------------------------------------

void RoleDetailPage::onBack()
{
    NavigationManager::instance().navigateTo("page-management");
}

void RoleDetailPage::onUseRole()
{
    if (m_currentRoleId.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"),
            QStringLiteral("请先选择一个角色。"));
        return;
    }
    NavigationManager::instance().navigateTo("page-workspace");
}

void RoleDetailPage::onEdit()
{
    if (m_currentRoleId.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"),
            QStringLiteral("请先选择一个角色。"));
        return;
    }
    Role r = DatabaseManager::instance().getRole(m_currentRoleId);
    if (r.id.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("操作失败"),
            QStringLiteral("未找到该角色。"));
        return;
    }

    bool ok = false;
    const QString name = QInputDialog::getText(this,
        QStringLiteral("编辑角色名称"), QStringLiteral("名称："),
        QLineEdit::Normal, r.name, &ok);
    if (!ok || name.trimmed().isEmpty()) return;

    bool ok2 = false;
    const QString desc = QInputDialog::getText(this,
        QStringLiteral("编辑角色描述"), QStringLiteral("描述："),
        QLineEdit::Normal, r.description, &ok2);

    bool ok3 = false;
    const QString sys = QInputDialog::getMultiLineText(this,
        QStringLiteral("编辑系统提示词"), QStringLiteral("系统提示词："),
        r.systemPrompt, &ok3);

    r.name = name.trimmed();
    if (ok2) r.description = desc.trimmed();
    if (ok3) r.systemPrompt = sys;

    if (DatabaseManager::instance().updateRole(r)) {
        refreshRoles();
        for (int i = 0; i < m_roleCombo->count(); ++i) {
            if (m_roleCombo->itemData(i).toString() == r.id) {
                QSignalBlocker b(m_roleCombo);
                m_roleCombo->setCurrentIndex(i);
                break;
            }
        }
        loadRoleDetail();
        QMessageBox::information(this, QStringLiteral("已保存"),
            QStringLiteral("角色信息已更新。"));
    } else {
        QMessageBox::warning(this, QStringLiteral("操作失败"),
            QStringLiteral("保存角色失败，请重试。"));
    }
}

void RoleDetailPage::onDelete()
{
    if (m_currentRoleId.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"),
            QStringLiteral("请先选择一个角色。"));
        return;
    }
    const Role r = DatabaseManager::instance().getRole(m_currentRoleId);
    const auto ret = QMessageBox::question(this,
        QStringLiteral("删除角色"),
        QStringLiteral("确认删除角色「%1」？此操作不可撤销。")
            .arg(r.name.isEmpty() ? QStringLiteral("未命名") : r.name),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    if (DatabaseManager::instance().deleteRole(m_currentRoleId)) {
        refreshRoles();
        loadRoleDetail();
        QMessageBox::information(this, QStringLiteral("已删除"),
            QStringLiteral("角色已删除。"));
    } else {
        QMessageBox::warning(this, QStringLiteral("操作失败"),
            QStringLiteral("删除角色失败，请重试。"));
    }
}
