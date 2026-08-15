// VariablesPage.cpp — 变量管理页面实现

#include "VariablesPage.h"
#include "widgets/StatCard.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QFrame>
#include <QLineEdit>
#include <QComboBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QApplication>
#include <QClipboard>
#include <QHeaderView>
#include <QSplitter>
#include <QFont>
#include <QMap>
#include <QInputDialog>
#include <QMessageBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QApplication>
#include <QUuid>
#include <QDateTime>
#include <algorithm>

// ============================================================
//  文件内辅助
// ============================================================
namespace {

QString scopeDisplay(const QString& scope)
{
    if (scope == QStringLiteral("global"))  return QStringLiteral("全局");
    if (scope == QStringLiteral("project")) return QStringLiteral("项目");
    if (scope == QStringLiteral("role"))    return QStringLiteral("角色");
    return scope.isEmpty() ? QStringLiteral("全局") : scope;
}

QString scopeFromDisplay(const QString& display)
{
    if (display == QStringLiteral("全局")) return QStringLiteral("global");
    if (display == QStringLiteral("项目")) return QStringLiteral("project");
    if (display == QStringLiteral("角色")) return QStringLiteral("role");
    return QStringLiteral("global");
}

// 变量编辑对话框（新增 / 编辑共用）
bool variableDialog(QWidget* parent, Variable& var, const QString& title)
{
    QDialog dlg(parent);
    dlg.setWindowTitle(title);
    dlg.setMinimumWidth(380);

    auto* form = new QFormLayout(&dlg);
    form->setSpacing(12);
    form->setContentsMargins(20, 20, 20, 20);

    auto* nameEdit = new QLineEdit(var.name, &dlg);
    nameEdit->setPlaceholderText("如：用户名");

    auto* descEdit = new QLineEdit(var.description, &dlg);
    descEdit->setPlaceholderText("变量用途描述");

    auto* typeCombo = new QComboBox(&dlg);
    typeCombo->addItem(QStringLiteral("文本"),  static_cast<int>(Variable::String));
    typeCombo->addItem(QStringLiteral("数字"),  static_cast<int>(Variable::Number));
    typeCombo->addItem(QStringLiteral("布尔"),  static_cast<int>(Variable::Boolean));
    typeCombo->addItem(QStringLiteral("日期"),  static_cast<int>(Variable::Date));
    typeCombo->addItem(QStringLiteral("列表"),  static_cast<int>(Variable::List));
    typeCombo->addItem(QStringLiteral("JSON"),  static_cast<int>(Variable::Json));
    typeCombo->setCurrentIndex(static_cast<int>(var.type));

    auto* scopeCombo = new QComboBox(&dlg);
    scopeCombo->addItem(QStringLiteral("全局"), QStringLiteral("global"));
    scopeCombo->addItem(QStringLiteral("项目"), QStringLiteral("project"));
    scopeCombo->addItem(QStringLiteral("角色"), QStringLiteral("role"));
    int scopeIdx = 0;
    for (int i = 0; i < scopeCombo->count(); ++i) {
        if (scopeCombo->itemData(i).toString() == var.scope) { scopeIdx = i; break; }
    }
    scopeCombo->setCurrentIndex(scopeIdx);

    auto* valueEdit = new QLineEdit(var.defaultValue, &dlg);
    valueEdit->setPlaceholderText("默认值");

    form->addRow(QStringLiteral("名称："), nameEdit);
    form->addRow(QStringLiteral("描述："), descEdit);
    form->addRow(QStringLiteral("类型："), typeCombo);
    form->addRow(QStringLiteral("作用域："), scopeCombo);
    form->addRow(QStringLiteral("默认值："), valueEdit);

    auto* btnBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, &dlg);
    form->addRow(btnBox);

    QObject::connect(btnBox, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(btnBox, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() != QDialog::Accepted)
        return false;

    const QString name = nameEdit->text().trimmed();
    if (name.isEmpty()) return false;

    var.name         = name;
    var.description  = descEdit->text().trimmed();
    var.type         = static_cast<Variable::Type>(typeCombo->currentData().toInt());
    var.scope        = scopeCombo->currentData().toString();
    var.defaultValue = valueEdit->text().trimmed();
    return true;
}

void editVariable(QWidget* parent, const QString& varId)
{
    Variable var;
    bool found = false;
    for (const auto& v : DatabaseManager::instance().allVariables()) {
        if (v.id == varId) { var = v; found = true; break; }
    }
    if (!found) return;

    if (!variableDialog(parent, var, QStringLiteral("编辑变量")))
        return;

    DatabaseManager::instance().updateVariable(var);
}

void deleteVariable(QWidget* parent, const QString& varId)
{
    Variable var;
    bool found = false;
    for (const auto& v : DatabaseManager::instance().allVariables()) {
        if (v.id == varId) { var = v; found = true; break; }
    }
    if (!found) return;

    const auto ret = QMessageBox::question(parent, QStringLiteral("删除变量"),
        QStringLiteral("确认删除变量「%1」？此操作不可撤销。").arg(var.name),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    DatabaseManager::instance().deleteVariable(varId);
}

} // namespace

// ============================================================
//  VariablesPage
// ============================================================

VariablesPage::VariablesPage(QWidget* parent)
    : BasePage("变量管理", parent)
{
    buildUI();

    // 数据变更后刷新
    connect(&AppContext::instance(), &AppContext::variablesChanged, this, [this]() {
        populateTable();

        QList<Variable> vars = DatabaseManager::instance().allVariables();
        int total  = vars.size();
        int global = 0;
        int refs   = 0;
        for (const auto& v : vars) {
            if (v.scope == QStringLiteral("global")) ++global;
            refs += v.refCount;
        }
        m_cardTotal->setValue(QString::number(total));
        m_cardGlobal->setValue(QString::number(global));
        m_cardRefs->setValue(QString::number(refs));

        if (m_varTable->rowCount() > 0)
            updateDetailPanel(m_varTable->currentRow() >= 0 ? m_varTable->currentRow() : 0);
    });
}

void VariablesPage::buildUI()
{
    buildToolBar();
    buildStatsBar();
    buildMainArea();
    contentLayout()->addStretch();
}

// ============================================================
//  顶部工具条
// ============================================================
void VariablesPage::buildToolBar()
{
    auto* header = createHeaderRow("统一管理提示词中的动态变量，支持多作用域与类型");

    auto* importBtn = createSecondaryButton("导入", "upload");
    auto* createBtn = createPrimaryButton("新建变量", "plus");
    header->addWidget(importBtn);
    header->addWidget(createBtn);
    contentLayout()->addLayout(header);

    // 筛选行
    auto* filterRow = new QHBoxLayout;
    filterRow->setSpacing(12);

    m_searchEdit = new QLineEdit;
    m_searchEdit->setObjectName("SearchInput");
    m_searchEdit->setPlaceholderText("搜索变量名、描述或值...");
    m_searchEdit->addAction(IconLoader::load("search", 14, Brand::MutedForeground),
                            QLineEdit::LeadingPosition);
    m_searchEdit->setMinimumHeight(36);
    m_searchEdit->setClearButtonEnabled(true);

    m_typeFilter = new QComboBox;
    m_typeFilter->setObjectName("TypeFilter");
    m_typeFilter->setMinimumHeight(36);
    m_typeFilter->setMinimumWidth(140);
    m_typeFilter->addItem(IconLoader::load("filter", 14, Brand::MutedForeground), "全部类型");
    m_typeFilter->addItem("文本");
    m_typeFilter->addItem("数字");
    m_typeFilter->addItem("布尔");
    m_typeFilter->addItem("日期");
    m_typeFilter->addItem("列表");
    m_typeFilter->addItem("JSON");

    m_scopeFilter = new QComboBox;
    m_scopeFilter->setObjectName("ScopeFilter");
    m_scopeFilter->setMinimumHeight(36);
    m_scopeFilter->setMinimumWidth(140);
    m_scopeFilter->addItem(IconLoader::load("layers", 14, Brand::MutedForeground), "全部作用域");
    m_scopeFilter->addItem("全局");
    m_scopeFilter->addItem("项目");
    m_scopeFilter->addItem("角色");

    filterRow->addWidget(m_searchEdit, 1);
    filterRow->addWidget(m_typeFilter);
    filterRow->addWidget(m_scopeFilter);
    contentLayout()->addLayout(filterRow);

    connect(createBtn, &QPushButton::clicked, this, &VariablesPage::onCreateVariable);
    connect(importBtn, &QPushButton::clicked, this, &VariablesPage::onImport);
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this]() { populateTable(); });
    connect(m_typeFilter, &QComboBox::currentIndexChanged, this, [this]() { populateTable(); });
    connect(m_scopeFilter, &QComboBox::currentIndexChanged, this, [this]() { populateTable(); });
}

// ============================================================
//  统计条
// ============================================================
void VariablesPage::buildStatsBar()
{
    QList<Variable> vars = DatabaseManager::instance().allVariables();
    int total  = vars.size();
    int global = 0;
    int refs   = 0;
    for (const auto& v : vars) {
        if (v.scope == QStringLiteral("global")) ++global;
        refs += v.refCount;
    }

    auto* statsLayout = new QHBoxLayout;
    statsLayout->setSpacing(16);

    m_cardTotal  = new StatCard("layers", "变量总数", QString::number(total), QString(), true);
    m_cardGlobal = new StatCard("globe",  "全局变量", QString::number(global), QString(), true);
    m_cardRefs   = new StatCard("link",   "总引用数", QString::number(refs), QString(), true);

    statsLayout->addWidget(m_cardTotal);
    statsLayout->addWidget(m_cardGlobal);
    statsLayout->addWidget(m_cardRefs);
    contentLayout()->addLayout(statsLayout);
}

// ============================================================
//  三栏主区
// ============================================================
void VariablesPage::buildMainArea()
{
    auto* splitter = new QSplitter(Qt::Horizontal);
    splitter->setHandleWidth(12);
    splitter->setChildrenCollapsible(false);
    splitter->setMinimumHeight(520);

    buildGroupTree();
    buildVariableTable();
    buildDetailPanel();

    splitter->addWidget(m_groupTree);
    splitter->addWidget(m_varTable);
    splitter->addWidget(m_detailPanel);

    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setStretchFactor(2, 0);
    splitter->setSizes({220, 560, 280});

    contentLayout()->addWidget(splitter, 1);
}

// ============================================================
//  左侧变量分组树
// ============================================================
void VariablesPage::buildGroupTree()
{
    m_groupTree = new QTreeWidget;
    m_groupTree->setObjectName("CategoryTree");
    m_groupTree->setHeaderHidden(true);
    m_groupTree->setFixedWidth(220);
    m_groupTree->setIndentation(16);
    m_groupTree->setAnimated(true);
    m_groupTree->setStyleSheet(QString(
        "QTreeWidget { background-color: %1; border: 1px solid %2; border-radius: 8px; "
        "padding: 8px; color: %3; font-size: 13px; }"
        "QTreeWidget::item { padding: 6px 4px; border-radius: 4px; }"
        "QTreeWidget::item:selected { background-color: rgba(129,140,248,0.15); color: %4; }"
        "QTreeWidget::branch { background: transparent; }")
        .arg(Brand::Card, Brand::Border, Brand::MutedForeground, Brand::PrimaryLight));

    QList<Variable> vars = DatabaseManager::instance().allVariables();
    int globalCount = 0, projectCount = 0, roleCount = 0;
    for (const auto& v : vars) {
        if (v.scope == QStringLiteral("global"))       ++globalCount;
        else if (v.scope == QStringLiteral("project")) ++projectCount;
        else if (v.scope == QStringLiteral("role"))    ++roleCount;
    }

    auto* root = new QTreeWidgetItem(m_groupTree, {QStringLiteral("全部变量 (%1)").arg(vars.size())});
    root->setIcon(0, IconLoader::load("layers", 14, Brand::Primary));
    root->setData(0, Qt::UserRole, 0); // groupId: 0 = all
    root->setExpanded(true);

    auto* globalNode = new QTreeWidgetItem(root, {QStringLiteral("全局变量 (%1)").arg(globalCount)});
    globalNode->setIcon(0, IconLoader::load("globe", 14, "#3b82f6"));
    globalNode->setData(0, Qt::UserRole, 1); // groupId: 1 = global

    auto* projectNode = new QTreeWidgetItem(root, {QStringLiteral("项目变量 (%1)").arg(projectCount)});
    projectNode->setIcon(0, IconLoader::load("folder", 14, "#22c55e"));
    projectNode->setData(0, Qt::UserRole, 2); // groupId: 2 = project

    auto* roleNode = new QTreeWidgetItem(root, {QStringLiteral("角色变量 (%1)").arg(roleCount)});
    roleNode->setIcon(0, IconLoader::load("user", 14, "#f59e0b"));
    roleNode->setData(0, Qt::UserRole, 3); // groupId: 3 = role

    m_groupTree->setCurrentItem(root);
    connect(m_groupTree, &QTreeWidget::itemSelectionChanged,
            this, &VariablesPage::onGroupChanged);
}

// ============================================================
//  中间变量表格
// ============================================================
void VariablesPage::buildVariableTable()
{
    m_varTable = new QTableWidget(0, 7);
    m_varTable->setObjectName("VariablesTable");
    m_varTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_varTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_varTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_varTable->setAlternatingRowColors(true);
    m_varTable->verticalHeader()->setVisible(false);
    m_varTable->setStyleSheet(QString(
        "QTableWidget { background-color: %1; border: 1px solid %2; border-radius: 8px; "
        "gridline-color: %2; color: %3; font-size: 13px; }"
        "QTableWidget::item { padding: 8px 6px; border: none; }"
        "QTableWidget::item:selected { background-color: rgba(129,140,248,0.18); color: %4; }"
        "QHeaderView::section { background-color: %5; color: %3; padding: 8px 6px; "
        "border: none; border-bottom: 1px solid %2; font-weight: 600; }")
        .arg(Brand::Card, Brand::Border, Brand::Foreground, Brand::PrimaryLight, Brand::Popover));

    m_varTable->setHorizontalHeaderLabels(
        {"变量名", "类型", "值", "作用域", "引用次数", "创建时间", "操作"});
    m_varTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_varTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_varTable->horizontalHeader()->setSectionResizeMode(6, QHeaderView::ResizeToContents);
    m_varTable->horizontalHeader()->setHighlightSections(false);

    populateTable();

    connect(m_varTable, &QTableWidget::cellClicked,
            this, &VariablesPage::onVariableSelected);
}

void VariablesPage::populateTable()
{
    m_varTable->setRowCount(0);

    // 分组过滤
    int groupId = 0;
    if (m_groupTree && m_groupTree->currentItem())
        groupId = m_groupTree->currentItem()->data(0, Qt::UserRole).toInt();

    // 搜索过滤
    const QString keyword = m_searchEdit ? m_searchEdit->text().trimmed().toLower() : QString();

    // 类型过滤
    int typeFilterIdx = m_typeFilter ? m_typeFilter->currentIndex() : 0;

    // 作用域过滤
    int scopeFilterIdx = m_scopeFilter ? m_scopeFilter->currentIndex() : 0;

    // 类型 -> 颜色
    QMap<QString, QString> typeColor = {
        {"文本", "#3b82f6"}, {"数字", "#22c55e"}, {"布尔", "#f59e0b"},
        {"日期", "#8b5cf6"}, {"列表", "#06b6d4"}, {"JSON", "#ec4899"},
    };
    // 作用域 -> 颜色
    QMap<QString, QString> scopeColor = {
        {"全局", "#3b82f6"}, {"项目", "#22c55e"}, {"角色", "#f59e0b"},
    };

    QList<Variable> vars = DatabaseManager::instance().allVariables();
    std::sort(vars.begin(), vars.end(),
              [](const Variable& a, const Variable& b) { return a.name.toLower() < b.name.toLower(); });

    int row = 0;
    for (const auto& v : vars) {
        // 分组过滤
        if (groupId == 1 && v.scope != QStringLiteral("global"))  continue;
        if (groupId == 2 && v.scope != QStringLiteral("project")) continue;
        if (groupId == 3 && v.scope != QStringLiteral("role"))    continue;

        // 类型过滤 (index 0 = 全部, 1-6 对应 Type 0-5)
        if (typeFilterIdx > 0 && static_cast<int>(v.type) != typeFilterIdx - 1)
            continue;

        // 作用域过滤 (index 0 = 全部, 1=global, 2=project, 3=role)
        if (scopeFilterIdx > 0) {
            const QStringList scopeKeys = {QString(), QStringLiteral("global"), QStringLiteral("project"), QStringLiteral("role")};
            if (scopeFilterIdx < scopeKeys.size() && v.scope != scopeKeys[scopeFilterIdx])
                continue;
        }

        // 搜索过滤
        if (!keyword.isEmpty()) {
            bool match = v.name.toLower().contains(keyword)
                      || v.description.toLower().contains(keyword)
                      || v.defaultValue.toLower().contains(keyword);
            if (!match) continue;
        }

        m_varTable->insertRow(row);

        // 变量名 (Mono)
        auto* nameItem = new QTableWidgetItem(v.name);
        QFont monoFont;
        QStringList monoFamilies = Brand::FontMono.split(',', Qt::SkipEmptyParts);
        for (auto& f : monoFamilies) f = f.trimmed();
        monoFont.setFamilies(monoFamilies);
        monoFont.setPointSize(11);
        monoFont.setStyleHint(QFont::Monospace);
        nameItem->setFont(monoFont);
        nameItem->setForeground(QColor(Brand::PrimaryLight));
        nameItem->setData(Qt::UserRole, v.id); // 存储 ID
        m_varTable->setItem(row, 0, nameItem);

        // 类型
        const QString typeStr = v.typeString();
        auto* typeItem = new QTableWidgetItem(typeStr);
        typeItem->setTextAlignment(Qt::AlignCenter);
        typeItem->setForeground(QColor(typeColor.value(typeStr, Brand::Foreground)));
        m_varTable->setItem(row, 1, typeItem);

        // 值 (defaultValue)
        auto* valueItem = new QTableWidgetItem(v.defaultValue);
        valueItem->setForeground(QColor(Brand::Foreground));
        m_varTable->setItem(row, 2, valueItem);

        // 作用域
        const QString scopeStr = scopeDisplay(v.scope);
        auto* scopeItem = new QTableWidgetItem(scopeStr);
        scopeItem->setTextAlignment(Qt::AlignCenter);
        scopeItem->setForeground(QColor(scopeColor.value(scopeStr, Brand::MutedForeground)));
        m_varTable->setItem(row, 3, scopeItem);

        // 引用次数
        auto* refsItem = new QTableWidgetItem(QString::number(v.refCount));
        refsItem->setTextAlignment(Qt::AlignCenter);
        refsItem->setForeground(QColor(Brand::Foreground));
        m_varTable->setItem(row, 4, refsItem);

        // 创建时间
        const QString created = v.createdAt.isValid()
                ? v.createdAt.toString("yyyy-MM-dd HH:mm")
                : QStringLiteral("—");
        auto* modItem = new QTableWidgetItem(created);
        modItem->setTextAlignment(Qt::AlignCenter);
        modItem->setForeground(QColor(Brand::MutedForeground));
        m_varTable->setItem(row, 5, modItem);

        // 操作按钮
        auto* actions = new QWidget;
        auto* actLayout = new QHBoxLayout(actions);
        actLayout->setContentsMargins(4, 0, 4, 0);
        actLayout->setSpacing(6);

        auto* editBtn = new QPushButton;
        editBtn->setObjectName("IconButton");
        editBtn->setIcon(IconLoader::load("pencil", 14, Brand::MutedForeground));
        editBtn->setFixedSize(28, 28);
        editBtn->setCursor(Qt::PointingHandCursor);
        editBtn->setToolTip("编辑");

        auto* copyBtn = new QPushButton;
        copyBtn->setObjectName("IconButton");
        copyBtn->setIcon(IconLoader::load("copy", 14, Brand::Primary));
        copyBtn->setFixedSize(28, 28);
        copyBtn->setCursor(Qt::PointingHandCursor);
        copyBtn->setToolTip("复制");

        auto* delBtn = new QPushButton;
        delBtn->setObjectName("IconButton");
        delBtn->setIcon(IconLoader::load("trash-2", 14, "#ef4444"));
        delBtn->setFixedSize(28, 28);
        delBtn->setCursor(Qt::PointingHandCursor);
        delBtn->setToolTip("删除");

        actLayout->addWidget(editBtn);
        actLayout->addWidget(copyBtn);
        actLayout->addWidget(delBtn);
        m_varTable->setCellWidget(row, 6, actions);

        const QString varId = v.id;
        connect(editBtn, &QPushButton::clicked, this, [this, varId]() { editVariable(this, varId); });
        connect(copyBtn, &QPushButton::clicked, this, [varId]() {
            for (const auto& v : DatabaseManager::instance().allVariables()) {
                if (v.id == varId) {
                    QApplication::clipboard()->setText(
                        QStringLiteral("{{%1}}").arg(v.name));
                    break;
                }
            }
        });
        connect(delBtn, &QPushButton::clicked, this, [this, varId]() { deleteVariable(this, varId); });

        m_varTable->setRowHeight(row, 44);
        ++row;
    }

    if (row == 0) {
        m_varTable->insertRow(0);
        auto* empty = new QTableWidgetItem(QStringLiteral("暂无数据"));
        empty->setTextAlignment(Qt::AlignCenter);
        empty->setFlags(Qt::NoItemFlags);
        empty->setForeground(QColor(Brand::MutedForeground));
        m_varTable->setItem(0, 0, empty);
        m_varTable->setRowHeight(0, 48);
        m_varTable->setSpan(0, 0, 1, 7);
    } else {
        m_varTable->selectRow(0);
        updateDetailPanel(0);
    }

    m_varTable->resizeColumnsToContents();
    m_varTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_varTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
}

// ============================================================
//  右侧变量详情面板
// ============================================================
void VariablesPage::buildDetailPanel()
{
    m_detailPanel = new QWidget;
    m_detailPanel->setFixedWidth(280);
    m_detailPanel->setObjectName("DetailPanel");

    auto* outer = new QVBoxLayout(m_detailPanel);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    QVBoxLayout* cardLayout = nullptr;
    QFrame* card = createCard(cardLayout);
    card->setStyleSheet(QString(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: 12px; }")
        .arg(Brand::Card, Brand::Border));
    outer->addWidget(card);

    // 头部
    auto* headerLayout = new QHBoxLayout;
    headerLayout->setSpacing(8);
    auto* iconLbl = new QLabel;
    iconLbl->setPixmap(IconLoader::load("key", 18, Brand::Primary).pixmap(18, 18));
    auto* sectionTitle = new QLabel("变量详情");
    sectionTitle->setObjectName("SectionHeader");
    headerLayout->addWidget(iconLbl);
    headerLayout->addWidget(sectionTitle);
    headerLayout->addStretch();
    cardLayout->addLayout(headerLayout);

    // 变量名 (Mono 大字)
    m_detailName = new QLabel("—");
    m_detailName->setObjectName("MonoLabel");
    QFont monoFont;
    QStringList monoFamilies = Brand::FontMono.split(',', Qt::SkipEmptyParts);
    for (auto& f : monoFamilies) f = f.trimmed();
    monoFont.setFamilies(monoFamilies);
    monoFont.setPointSize(15);
    monoFont.setBold(true);
    monoFont.setStyleHint(QFont::Monospace);
    m_detailName->setFont(monoFont);
    m_detailName->setStyleSheet(QString("color: %1;").arg(Brand::PrimaryLight));
    m_detailName->setWordWrap(true);
    cardLayout->addWidget(m_detailName);

    // 类型 + 作用域 标签行
    auto* tagsRow = new QHBoxLayout;
    tagsRow->setSpacing(6);
    auto* typeTag = createTag("—", "info");
    typeTag->setProperty("detailRole", "type");
    auto* scopeTag = createTag("—", "success");
    scopeTag->setProperty("detailRole", "scope");
    tagsRow->addWidget(typeTag);
    tagsRow->addWidget(scopeTag);
    tagsRow->addStretch();
    cardLayout->addLayout(tagsRow);

    // 分隔线
    auto* sep1 = new QFrame;
    sep1->setFrameShape(QFrame::HLine);
    sep1->setStyleSheet(QString("color: %1;").arg(Brand::Border));
    cardLayout->addWidget(sep1);

    // 描述
    auto* descTitle = new QLabel("描述");
    descTitle->setObjectName("SectionHeader");
    cardLayout->addWidget(descTitle);
    m_detailDesc = new QLabel("暂无描述");
    m_detailDesc->setObjectName("MutedLabel");
    m_detailDesc->setWordWrap(true);
    cardLayout->addWidget(m_detailDesc);

    // 当前值 (JSON Mono)
    auto* valTitle = new QLabel("当前值");
    valTitle->setObjectName("SectionHeader");
    cardLayout->addWidget(valTitle);
    m_detailValue = new QLabel("—");
    m_detailValue->setObjectName("MonoLabel");
    m_detailValue->setWordWrap(true);
    m_detailValue->setStyleSheet(QString(
        "background-color: %1; border: 1px solid %2; border-radius: 6px; "
        "padding: 8px; color: %3;").arg(Brand::Muted, Brand::Border, Brand::Foreground));
    cardLayout->addWidget(m_detailValue);

    // 分隔线
    auto* sep2 = new QFrame;
    sep2->setFrameShape(QFrame::HLine);
    sep2->setStyleSheet(QString("color: %1;").arg(Brand::Border));
    cardLayout->addWidget(sep2);

    // 引用次数
    auto* refTitle = new QLabel("引用信息");
    refTitle->setObjectName("SectionHeader");
    cardLayout->addWidget(refTitle);

    auto* refsLabel = new QLabel("引用次数：0");
    refsLabel->setObjectName("MutedLabel");
    refsLabel->setProperty("detailRole", "refs");
    cardLayout->addWidget(refsLabel);

    outer->addStretch();
}

void VariablesPage::updateDetailPanel(int row)
{
    if (row < 0 || row >= m_varTable->rowCount())
        return;

    auto* nameItem = m_varTable->item(row, 0);
    if (!nameItem) return;

    const QString varId = nameItem->data(Qt::UserRole).toString();
    if (varId.isEmpty()) return;

    // 从数据库查找完整变量
    Variable var;
    bool found = false;
    for (const auto& v : DatabaseManager::instance().allVariables()) {
        if (v.id == varId) { var = v; found = true; break; }
    }
    if (!found) return;

    m_detailName->setText(var.name);
    m_detailDesc->setText(var.description.isEmpty() ? QStringLiteral("暂无描述") : var.description);
    m_detailValue->setText(var.defaultValue.isEmpty() ? QStringLiteral("—") : var.defaultValue);

    // 更新类型/作用域标签
    QList<QLabel*> labels = m_detailPanel->findChildren<QLabel*>();
    for (auto* l : labels) {
        const QString role = l->property("detailRole").toString();
        if (role == "type")
            l->setText(var.typeString());
        else if (role == "scope")
            l->setText(scopeDisplay(var.scope));
        else if (role == "refs")
            l->setText(QStringLiteral("引用次数：%1").arg(var.refCount));
    }
}

// ============================================================
//  槽函数
// ============================================================
void VariablesPage::onGroupChanged()
{
    populateTable();
}

void VariablesPage::onVariableSelected(int row, int /*column*/)
{
    updateDetailPanel(row);
}

void VariablesPage::onCreateVariable()
{
    Variable var;
    var.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    var.scope = QStringLiteral("global");
    var.type = Variable::String;
    var.createdAt = QDateTime::currentDateTime();

    if (!variableDialog(this, var, QStringLiteral("新建变量")))
        return;

    DatabaseManager::instance().insertVariable(var);
}

void VariablesPage::onImport()
{
    QMessageBox::information(this, QStringLiteral("导入"),
        QStringLiteral("导入功能暂未实现，请通过「新建变量」手动添加。"));
}
