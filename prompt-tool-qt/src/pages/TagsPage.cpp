// TagsPage.cpp — 标签管理实现

#include "TagsPage.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QFrame>
#include <QPushButton>
#include <QWidget>
#include <QSplitter>
#include <QTreeWidgetItem>
#include <QListWidgetItem>
#include <QHeaderView>
#include <QInputDialog>
#include <QMessageBox>
#include <QColorDialog>
#include <QUuid>
#include <QDateTime>
#include <algorithm>

namespace {

// 编辑标签（文件内自由函数，避免改动头文件）
void editTag(QWidget* parent, const QString& tagId)
{
    Tag tag;
    bool found = false;
    for (const auto& t : DatabaseManager::instance().allTags()) {
        if (t.id == tagId) { tag = t; found = true; break; }
    }
    if (!found) return;

    bool ok = false;
    const QString name = QInputDialog::getText(parent, QStringLiteral("编辑标签"),
        QStringLiteral("标签名称："), QLineEdit::Normal, tag.name, &ok);
    if (!ok || name.trimmed().isEmpty()) return;

    const QColor color = QColorDialog::getColor(
        QColor(tag.color.isEmpty() ? QStringLiteral("#818cf8") : tag.color),
        parent, QStringLiteral("选择标签颜色"));
    if (!color.isValid()) return;

    tag.name = name.trimmed();
    tag.color = color.name();
    DatabaseManager::instance().updateTag(tag);
}

// 删除标签
void deleteTag(QWidget* parent, const QString& tagId)
{
    Tag tag;
    bool found = false;
    for (const auto& t : DatabaseManager::instance().allTags()) {
        if (t.id == tagId) { tag = t; found = true; break; }
    }
    if (!found) return;

    const auto ret = QMessageBox::question(parent, QStringLiteral("删除标签"),
        QStringLiteral("确认删除标签「%1」？此操作不可撤销。").arg(tag.name),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    DatabaseManager::instance().deleteTag(tagId);
}

} // namespace

// ============================================================
//  TagsPage — 标签管理
// ============================================================

TagsPage::TagsPage(QWidget* parent)
    : BasePage("标签管理", parent)
    , m_searchEdit(nullptr)
    , m_groupTree(nullptr)
    , m_tagList(nullptr)
    , m_detailContainer(nullptr)
    , m_detailNameLabel(nullptr)
    , m_detailColorLabel(nullptr)
    , m_detailDescLabel(nullptr)
    , m_detailPromptsList(nullptr)
{
    buildUI();

    // 初始展示第一条标签详情
    if (m_tagList && m_tagList->count() > 0)
        updateDetailPanel(0);

    // 数据变更后刷新列表 / 统计 / 详情
    connect(&AppContext::instance(), &AppContext::tagsChanged, this, [this]() {
        populateTagList();

        QList<Tag> ts = DatabaseManager::instance().allTags();
        int total = ts.size();
        int used = 0;
        for (const auto& t : ts)
            if (t.promptCount > 0) ++used;
        if (auto* v = findChild<QLabel*>("StatTotalValue"))  v->setText(QString::number(total));
        if (auto* v = findChild<QLabel*>("StatUsedValue"))   v->setText(QString::number(used));
        if (auto* v = findChild<QLabel*>("StatUnusedValue")) v->setText(QString::number(total - used));

        if (m_tagList && m_tagList->count() > 0)
            updateDetailPanel(m_tagList->currentRow() >= 0 ? m_tagList->currentRow() : 0);
    });
}

void TagsPage::buildUI()
{
    buildTopBar(contentLayout());
    buildStatsBar(contentLayout());
    buildMainArea(contentLayout());
    contentLayout()->addStretch();
}

// ------------------------------------------------------------
//  顶部：标题 + 新建标签 + 搜索
// ------------------------------------------------------------

void TagsPage::buildTopBar(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(12);

    auto* titleLbl = new QLabel("标签管理");
    titleLbl->setObjectName("H1Label");
    bar->addWidget(titleLbl);
    bar->addStretch();

    auto* newBtn = createPrimaryButton("新建标签", "plus");
    newBtn->setMinimumHeight(36);
    bar->addWidget(newBtn);

    m_searchEdit = new QLineEdit;
    m_searchEdit->setObjectName("SearchInput");
    m_searchEdit->setPlaceholderText("搜索标签名称...");
    m_searchEdit->addAction(IconLoader::load("search", 14, Brand::MutedForeground),
                             QLineEdit::LeadingPosition);
    m_searchEdit->setMinimumHeight(36);
    m_searchEdit->setMinimumWidth(240);
    m_searchEdit->setClearButtonEnabled(true);
    bar->addWidget(m_searchEdit);

    parent->addLayout(bar);

    connect(newBtn, &QPushButton::clicked, this, &TagsPage::onNewTag);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &TagsPage::onSearchChanged);
}

// ------------------------------------------------------------
//  统计条：3 个小统计
// ------------------------------------------------------------

void TagsPage::buildStatsBar(QVBoxLayout* parent)
{
    QList<Tag> tags = DatabaseManager::instance().allTags();
    int total = tags.size();
    int used = 0;
    for (const auto& t : tags)
        if (t.promptCount > 0) ++used;
    int unused = total - used;

    auto* row = new QHBoxLayout;
    row->setSpacing(16);

    auto* f1 = createSmallStat("tag",    "标签总数", QString::number(total));
    auto* f2 = createSmallStat("check",  "已使用",   QString::number(used));
    auto* f3 = createSmallStat("circle", "未使用",   QString::number(unused));

    if (auto* v = f1->findChild<QLabel*>("MonoLabel")) v->setObjectName("StatTotalValue");
    if (auto* v = f2->findChild<QLabel*>("MonoLabel")) v->setObjectName("StatUsedValue");
    if (auto* v = f3->findChild<QLabel*>("MonoLabel")) v->setObjectName("StatUnusedValue");

    row->addWidget(f1);
    row->addWidget(f2);
    row->addWidget(f3);
    row->addStretch();

    parent->addLayout(row);
}

QWidget* TagsPage::createSmallStat(const QString& icon, const QString& label,
                                    const QString& value)
{
    auto* frame = new QFrame;
    frame->setObjectName("Card");
    auto* layout = new QHBoxLayout(frame);
    layout->setContentsMargins(16, 12, 16, 12);
    layout->setSpacing(12);

    auto* iconLbl = new QLabel;
    iconLbl->setPixmap(IconLoader::load(icon, 16, Brand::Primary).pixmap(16, 16));
    iconLbl->setFixedSize(32, 32);
    iconLbl->setAlignment(Qt::AlignCenter);
    iconLbl->setStyleSheet("background-color: rgba(129,140,248,0.10); border-radius: 6px;");
    layout->addWidget(iconLbl);

    auto* textBox = new QVBoxLayout;
    textBox->setSpacing(2);
    auto* lbl = new QLabel(label);
    lbl->setObjectName("MutedLabel");
    auto* val = new QLabel(value);
    val->setObjectName("MonoLabel");
    val->setStyleSheet("font-size: 18px; font-weight: 700;");
    textBox->addWidget(lbl);
    textBox->addWidget(val);
    layout->addLayout(textBox);

    layout->addStretch();
    return frame;
}

// ------------------------------------------------------------
//  三栏主区
// ------------------------------------------------------------

void TagsPage::buildMainArea(QVBoxLayout* parent)
{
    auto* splitter = new QSplitter(Qt::Horizontal);
    splitter->setHandleWidth(12);
    splitter->setChildrenCollapsible(false);
    splitter->setMinimumHeight(520);

    buildGroupTree();
    splitter->addWidget(m_groupTree);

    buildTagList();
    splitter->addWidget(m_tagList);

    buildDetailPanel();
    splitter->addWidget(m_detailContainer);

    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setStretchFactor(2, 0);
    splitter->setSizes({220, 600, 260});

    parent->addWidget(splitter, 1);
}

// ------------------------------------------------------------
//  左侧分组树（固定宽 220px）
// ------------------------------------------------------------

void TagsPage::buildGroupTree()
{
    m_groupTree = new QTreeWidget;
    m_groupTree->setObjectName("CategoryTree");
    m_groupTree->setHeaderHidden(true);
    m_groupTree->setFixedWidth(220);
    m_groupTree->setIndentation(16);
    m_groupTree->setStyleSheet(QString(
        "QTreeWidget { background-color: %1; border: 1px solid %2; border-radius: 8px; "
        "padding: 8px; color: %3; font-size: 13px; }"
        "QTreeWidget::item { padding: 6px 4px; border-radius: 4px; }"
        "QTreeWidget::item:selected { background-color: rgba(129,140,248,0.15); color: %4; }"
        "QTreeWidget::branch { background: transparent; }")
        .arg(Brand::Card, Brand::Border, Brand::MutedForeground, Brand::PrimaryLight));

    QList<Tag> tags = DatabaseManager::instance().allTags();
    int used = 0;
    for (const auto& t : tags)
        if (t.promptCount > 0) ++used;
    int unused = tags.size() - used;

    struct Group { QString name; int count; QString icon; int id; };
    const QList<Group> groups = {
        {"全部标签", static_cast<int>(tags.size()), "layers",          0},
        {"已使用",   used,        "check",           1},
        {"未使用",   unused,      "circle",          2},
    };

    for (const auto& g : groups) {
        auto* item = new QTreeWidgetItem(m_groupTree,
            {QString("%1 (%2)").arg(g.name).arg(g.count)});
        item->setIcon(0, IconLoader::load(g.icon, 14, Brand::Primary));
        item->setData(0, Qt::UserRole, g.id);
    }
    m_groupTree->setCurrentItem(m_groupTree->topLevelItem(0));

    connect(m_groupTree, &QTreeWidget::itemSelectionChanged,
            this, &TagsPage::onGroupChanged);
}

// ------------------------------------------------------------
//  中间标签列表（自定义 itemWidget）
// ------------------------------------------------------------

void TagsPage::buildTagList()
{
    m_tagList = new QListWidget;
    m_tagList->setObjectName("TagList");
    m_tagList->setStyleSheet(QString(
        "QListWidget { background-color: %1; border: 1px solid %2; border-radius: 8px; "
        "padding: 4px; color: %3; font-size: 13px; }"
        "QListWidget::item { border-bottom: 1px solid %2; padding: 0; }"
        "QListWidget::item:selected { background-color: rgba(129,140,248,0.10); }")
        .arg(Brand::Card, Brand::Border, Brand::Foreground));

    populateTagList();

    connect(m_tagList, &QListWidget::currentRowChanged,
            this, &TagsPage::onTagSelected);
}

void TagsPage::populateTagList()
{
    m_tagList->clear();

    // 分组过滤
    int groupId = 0;
    if (m_groupTree && m_groupTree->currentItem())
        groupId = m_groupTree->currentItem()->data(0, Qt::UserRole).toInt();

    // 搜索过滤
    const QString keyword = m_searchEdit ? m_searchEdit->text().trimmed().toLower() : QString();

    QList<Tag> tags = DatabaseManager::instance().allTags();
    std::sort(tags.begin(), tags.end(),
              [](const Tag& a, const Tag& b) { return a.name.toLower() < b.name.toLower(); });

    int row = 0;
    for (const auto& t : tags) {
        if (groupId == 1 && t.promptCount <= 0) continue; // 已使用
        if (groupId == 2 && t.promptCount > 0)  continue; // 未使用
        if (!keyword.isEmpty() && !t.name.toLower().contains(keyword)) continue;

        auto* item = new QListWidgetItem(m_tagList);
        item->setData(Qt::UserRole, t.id);
        item->setSizeHint(QSize(0, 64));

        const QString created = t.createdAt.isValid()
                ? t.createdAt.toString("yyyy-MM-dd")
                : QStringLiteral("—");

        auto* widget = createTagItemWidget(t.name, t.color, t.promptCount, created);
        m_tagList->setItemWidget(item, widget);

        // 连接行内编辑/删除按钮
        const QString tagId = t.id;
        if (auto* editBtn = widget->findChild<QPushButton*>("TagEditBtn")) {
            connect(editBtn, &QPushButton::clicked, this, [this, tagId]() { editTag(this, tagId); });
        }
        if (auto* delBtn = widget->findChild<QPushButton*>("TagDeleteBtn")) {
            connect(delBtn, &QPushButton::clicked, this, [this, tagId]() { deleteTag(this, tagId); });
        }
        ++row;
    }

    if (row == 0) {
        auto* item = new QListWidgetItem(m_tagList);
        item->setSizeHint(QSize(0, 48));
        auto* empty = new QLabel(QStringLiteral("暂无数据"));
        empty->setObjectName("MutedLabel");
        empty->setAlignment(Qt::AlignCenter);
        m_tagList->setItemWidget(item, empty);
    }

    if (m_tagList->count() > 0)
        m_tagList->setCurrentRow(0);
}

QWidget* TagsPage::createTagItemWidget(const QString& name, const QString& color,
                                        int usage, const QString& created)
{
    auto* widget = new QWidget;
    auto* layout = new QHBoxLayout(widget);
    layout->setContentsMargins(12, 8, 12, 8);
    layout->setSpacing(10);

    // 颜色块
    auto* colorBlock = new QFrame;
    colorBlock->setFixedSize(14, 14);
    colorBlock->setStyleSheet(
        QString("background-color: %1; border-radius: 3px;").arg(color.isEmpty() ? QStringLiteral("#818cf8") : color));
    layout->addWidget(colorBlock);

    // 名称 + 创建时间
    auto* nameBox = new QVBoxLayout;
    nameBox->setSpacing(2);
    auto* nameLbl = new QLabel(name);
    nameLbl->setStyleSheet("font-size: 14px; font-weight: 600; color: " + Brand::Foreground + ";");
    auto* createdLbl = new QLabel("创建于 " + created);
    createdLbl->setObjectName("MutedLabel");
    nameBox->addWidget(nameLbl);
    nameBox->addWidget(createdLbl);
    layout->addLayout(nameBox, 1);

    // 使用次数
    auto* usageBox = new QVBoxLayout;
    usageBox->setSpacing(2);
    auto* usageVal = new QLabel(QString::number(usage));
    usageVal->setObjectName("MonoLabel");
    usageVal->setAlignment(Qt::AlignRight);
    usageVal->setStyleSheet("font-size: 14px; font-weight: 600;");
    auto* usageCap = new QLabel("使用次数");
    usageCap->setObjectName("MutedLabel");
    usageCap->setAlignment(Qt::AlignRight);
    usageBox->addWidget(usageVal);
    usageBox->addWidget(usageCap);
    layout->addLayout(usageBox);

    // 编辑 / 删除按钮
    auto* editBtn = new QPushButton;
    editBtn->setObjectName("TagEditBtn");
    editBtn->setIcon(IconLoader::load("pencil", 14, Brand::MutedForeground));
    editBtn->setFixedSize(28, 28);
    editBtn->setCursor(Qt::PointingHandCursor);
    editBtn->setToolTip("编辑");

    auto* deleteBtn = new QPushButton;
    deleteBtn->setObjectName("TagDeleteBtn");
    deleteBtn->setIcon(IconLoader::load("trash-2", 14, "#ef4444"));
    deleteBtn->setFixedSize(28, 28);
    deleteBtn->setCursor(Qt::PointingHandCursor);
    deleteBtn->setToolTip("删除");

    layout->addWidget(editBtn);
    layout->addWidget(deleteBtn);

    return widget;
}

// ------------------------------------------------------------
//  右侧标签详情（固定宽 260px）
// ------------------------------------------------------------

void TagsPage::buildDetailPanel()
{
    m_detailContainer = new QWidget;
    m_detailContainer->setFixedWidth(260);
    m_detailContainer->setObjectName("DetailPanel");

    auto* outer = new QVBoxLayout(m_detailContainer);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    outer->addWidget(card);

    // 头部：标题 + 图标
    auto* headerRow = new QHBoxLayout;
    headerRow->setSpacing(8);
    auto* iconLbl = new QLabel;
    iconLbl->setPixmap(IconLoader::load("tag", 16, Brand::Primary).pixmap(16, 16));
    auto* sectionTitle = new QLabel("标签详情");
    sectionTitle->setObjectName("SectionHeader");
    headerRow->addWidget(iconLbl);
    headerRow->addWidget(sectionTitle);
    headerRow->addStretch();
    cardLayout->addLayout(headerRow);

    // 名称
    m_detailNameLabel = new QLabel("—");
    m_detailNameLabel->setObjectName("H1Label");
    m_detailNameLabel->setWordWrap(true);
    cardLayout->addWidget(m_detailNameLabel);

    // 颜色
    auto* colorRow = new QHBoxLayout;
    colorRow->setSpacing(8);
    auto* colorCap = new QLabel("颜色");
    colorCap->setObjectName("MutedLabel");
    m_detailColorLabel = new QLabel;
    m_detailColorLabel->setFixedSize(28, 14);
    m_detailColorLabel->setStyleSheet("background-color: #818cf8; border-radius: 3px;");
    colorRow->addWidget(colorCap);
    colorRow->addWidget(m_detailColorLabel);
    colorRow->addStretch();
    cardLayout->addLayout(colorRow);

    // 分隔线
    auto* sep = new QFrame;
    sep->setFrameShape(QFrame::HLine);
    sep->setStyleSheet(QString("color: %1;").arg(Brand::Border));
    cardLayout->addWidget(sep);

    // 描述
    auto* descCap = new QLabel("描述");
    descCap->setObjectName("MutedLabel");
    cardLayout->addWidget(descCap);
    m_detailDescLabel = new QLabel("—");
    m_detailDescLabel->setObjectName("MutedLabel");
    m_detailDescLabel->setWordWrap(true);
    cardLayout->addWidget(m_detailDescLabel);

    // 分隔线
    auto* sep2 = new QFrame;
    sep2->setFrameShape(QFrame::HLine);
    sep2->setStyleSheet(QString("color: %1;").arg(Brand::Border));
    cardLayout->addWidget(sep2);

    // 关联提示词
    auto* promptsTitle = new QLabel("关联提示词");
    promptsTitle->setObjectName("SectionHeader");
    cardLayout->addWidget(promptsTitle);

    m_detailPromptsList = new QListWidget;
    m_detailPromptsList->setObjectName("DetailPromptsList");
    m_detailPromptsList->setStyleSheet(QString(
        "QListWidget { background-color: transparent; border: none; color: %1; "
        "font-size: 13px; }"
        "QListWidget::item { padding: 6px 4px; border-bottom: 1px solid %2; }")
        .arg(Brand::Foreground, Brand::Border));
    cardLayout->addWidget(m_detailPromptsList, 1);

    outer->addStretch();
}

// ------------------------------------------------------------
//  详情更新
// ------------------------------------------------------------

void TagsPage::updateDetailPanel(int row)
{
    if (!m_detailNameLabel || !m_detailColorLabel || !m_detailDescLabel || !m_detailPromptsList)
        return;

    if (row < 0 || row >= m_tagList->count()) {
        m_detailNameLabel->setText("—");
        m_detailColorLabel->setStyleSheet("background-color: transparent; border-radius: 3px;");
        m_detailDescLabel->setText("暂无数据");
        m_detailPromptsList->clear();
        m_detailPromptsList->addItem("暂无数据");
        return;
    }

    QListWidgetItem* item = m_tagList->item(row);
    if (!item) return;
    const QString tagId = item->data(Qt::UserRole).toString();

    Tag current;
    bool found = false;
    for (const auto& t : DatabaseManager::instance().allTags()) {
        if (t.id == tagId) { current = t; found = true; break; }
    }
    if (!found) return;

    m_detailNameLabel->setText(current.name);
    m_detailColorLabel->setStyleSheet(
        QString("background-color: %1; border-radius: 3px;")
            .arg(current.color.isEmpty() ? QStringLiteral("#818cf8") : current.color));

    m_detailDescLabel->setText(current.promptCount > 0
        ? QStringLiteral("共关联 %1 个提示词").arg(current.promptCount)
        : QStringLiteral("暂未关联任何提示词"));

    m_detailPromptsList->clear();
    QList<Prompt> prompts = DatabaseManager::instance().promptsByTag(current.name);
    if (prompts.isEmpty()) {
        m_detailPromptsList->addItem("暂无数据");
    } else {
        for (const auto& p : prompts)
            m_detailPromptsList->addItem(p.title.isEmpty() ? QStringLiteral("(未命名)") : p.title);
    }
}

// ------------------------------------------------------------
//  槽函数
// ------------------------------------------------------------

void TagsPage::onNewTag()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("新建标签"),
        QStringLiteral("标签名称："), QLineEdit::Normal, QString(), &ok);
    if (!ok || name.trimmed().isEmpty()) return;

    const QColor color = QColorDialog::getColor(QColor("#818cf8"), this,
                                                QStringLiteral("选择标签颜色"));
    if (!color.isValid()) return;

    Tag t;
    t.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    t.name = name.trimmed();
    t.color = color.name();
    t.createdAt = QDateTime::currentDateTime();

    DatabaseManager::instance().insertTag(t);
}

void TagsPage::onSearchChanged(const QString& text)
{
    Q_UNUSED(text);
    populateTagList();
}

void TagsPage::onGroupChanged()
{
    populateTagList();
}

void TagsPage::onTagSelected(int row)
{
    updateDetailPanel(row);
}
