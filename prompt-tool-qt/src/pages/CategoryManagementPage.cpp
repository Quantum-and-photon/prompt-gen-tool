// ============================================================
//  CategoryManagementPage.cpp — 分类管理页面实现
//  管理提示词分类体系：新增 / 编辑 / 删除分类，查看关联提示词数
// ============================================================

#include "CategoryManagementPage.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/DatabaseManager.h"

#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QAbstractItemView>
#include <QSpinBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QColorDialog>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QDateTime>
#include <algorithm>

// ============================================================
//  文件内辅助 — 分类编辑对话框（新增 / 编辑共用）
// ============================================================
namespace {

// 新增 / 编辑分类对话框。返回 true 表示用户确认并已写入 cat。
bool categoryDialog(QWidget* parent, Category& cat, const QString& title)
{
    QDialog dlg(parent);
    dlg.setWindowTitle(title);
    dlg.setMinimumWidth(440);

    auto* form = new QFormLayout(&dlg);
    form->setSpacing(12);
    form->setContentsMargins(20, 20, 20, 20);

    // 名称
    auto* nameEdit = new QLineEdit(cat.name, &dlg);
    nameEdit->setPlaceholderText(QStringLiteral("如：写作助手"));

    // 描述
    auto* descEdit = new QLineEdit(cat.description, &dlg);
    descEdit->setPlaceholderText(QStringLiteral("分类用途描述"));

    // 颜色：行编辑 + 色块预览 + 选择按钮
    auto* colorWidget = new QWidget(&dlg);
    auto* colorLayout = new QHBoxLayout(colorWidget);
    colorLayout->setContentsMargins(0, 0, 0, 0);
    colorLayout->setSpacing(8);

    const QString initialColor = cat.color.isEmpty() ? Brand::Primary : cat.color;
    auto* colorEdit = new QLineEdit(initialColor, &dlg);
    colorEdit->setPlaceholderText(QStringLiteral("#818cf8"));

    auto* swatch = new QLabel(&dlg);
    swatch->setFixedSize(28, 28);
    auto applySwatch = [swatch](const QString& text) {
        const QColor c(text);
        swatch->setStyleSheet(
            QStringLiteral("background-color: %1; border: 1px solid %2; border-radius: %3px;")
                .arg(c.isValid() ? c.name() : QStringLiteral("transparent"),
                     Brand::Border)
                .arg(Brand::RadiusSmall));
    };
    applySwatch(initialColor);

    auto* pickBtn = new QPushButton(QStringLiteral("选择..."), &dlg);
    pickBtn->setCursor(Qt::PointingHandCursor);

    colorLayout->addWidget(colorEdit, 1);
    colorLayout->addWidget(swatch);
    colorLayout->addWidget(pickBtn);

    QObject::connect(colorEdit, &QLineEdit::textChanged, &dlg, applySwatch);
    QObject::connect(pickBtn, &QPushButton::clicked, &dlg, [parent, colorEdit]() {
        const QColor chosen = QColorDialog::getColor(
            QColor(colorEdit->text().isEmpty() ? Brand::Primary : colorEdit->text()),
            parent, QStringLiteral("选择分类颜色"));
        if (chosen.isValid())
            colorEdit->setText(chosen.name());
    });

    // 图标
    auto* iconEdit = new QLineEdit(cat.icon, &dlg);
    iconEdit->setPlaceholderText(QStringLiteral("图标名称，如 folder"));

    // 排序
    auto* sortSpin = new QSpinBox(&dlg);
    sortSpin->setRange(0, 9999);
    sortSpin->setValue(cat.sortOrder);

    form->addRow(QStringLiteral("名称："), nameEdit);
    form->addRow(QStringLiteral("描述："), descEdit);
    form->addRow(QStringLiteral("颜色："), colorWidget);
    form->addRow(QStringLiteral("图标："), iconEdit);
    form->addRow(QStringLiteral("排序："), sortSpin);

    auto* btnBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, &dlg);
    form->addRow(btnBox);

    QObject::connect(btnBox, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(btnBox, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() != QDialog::Accepted)
        return false;

    const QString name = nameEdit->text().trimmed();
    if (name.isEmpty()) {
        QMessageBox::warning(parent, QStringLiteral("提示"),
                             QStringLiteral("分类名称不能为空。"));
        return false;
    }

    cat.name        = name;
    cat.description = descEdit->text().trimmed();
    cat.color       = colorEdit->text().trimmed();
    cat.icon        = iconEdit->text().trimmed();
    cat.sortOrder   = sortSpin->value();
    return true;
}

} // namespace

// ============================================================
//  CategoryManagementPage
// ============================================================

CategoryManagementPage::CategoryManagementPage(QWidget* parent)
    : BasePage(QStringLiteral("分类管理"), parent)
{
    buildUI();
    refreshData();

    // 数据变更后自动刷新（insert/update/delete 均会发射 dataChanged）
    connect(&DatabaseManager::instance(), &DatabaseManager::dataChanged,
            this, [this]() { refreshData(); });
}

void CategoryManagementPage::buildUI()
{
    // ---- 头部行：标题 + 描述 + 新建 / 刷新 ----
    auto* header = createHeaderRow(QStringLiteral("管理提示词分类体系"));
    auto* newBtn = createPrimaryButton(QStringLiteral("新建分类"), QStringLiteral("plus"));
    auto* refreshBtn = createSecondaryButton(QStringLiteral("刷新"), QStringLiteral("refresh"));
    newBtn->setMinimumHeight(36);
    refreshBtn->setMinimumHeight(36);
    header->addWidget(newBtn);
    header->addWidget(refreshBtn);
    contentLayout()->addLayout(header);

    connect(newBtn, &QPushButton::clicked, this, &CategoryManagementPage::onNewCategory);
    connect(refreshBtn, &QPushButton::clicked, this, &CategoryManagementPage::onRefresh);

    // ---- 表格 ----
    m_table = new QTableWidget(0, 7);
    m_table->setObjectName(QStringLiteral("CategoryTable"));
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->verticalHeader()->setVisible(false);
    m_table->setStyleSheet(QStringLiteral(
        "QTableWidget { background-color: %1; border: 1px solid %2; border-radius: 8px; "
        "gridline-color: %2; color: %3; font-size: 13px; }"
        "QTableWidget::item { padding: 8px 6px; border: none; }"
        "QTableWidget::item:selected { background-color: rgba(129,140,248,0.18); color: %4; }"
        "QHeaderView::section { background-color: %5; color: %3; padding: 8px 6px; "
        "border: none; border-bottom: 1px solid %2; font-weight: 600; }")
        .arg(Brand::Card, Brand::Border, Brand::Foreground, Brand::PrimaryLight, Brand::Popover));

    m_table->setHorizontalHeaderLabels(
        {QStringLiteral("分类名称"), QStringLiteral("描述"), QStringLiteral("颜色"),
         QStringLiteral("排序"),   QStringLiteral("关联提示词数"),
         QStringLiteral("创建时间"), QStringLiteral("操作")});
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(6, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setHighlightSections(false);

    contentLayout()->addWidget(m_table, 1);
}

void CategoryManagementPage::refreshData()
{
    populateTable();
}

void CategoryManagementPage::populateTable()
{
    m_table->setRowCount(0);

    QList<Category> categories = DatabaseManager::instance().allCategories();
    std::sort(categories.begin(), categories.end(),
              [](const Category& a, const Category& b) {
                  if (a.sortOrder != b.sortOrder)
                      return a.sortOrder < b.sortOrder;
                  return a.name.toLower() < b.name.toLower();
              });

    int row = 0;
    for (const auto& cat : categories) {
        m_table->insertRow(row);

        // 分类名称
        auto* nameItem = new QTableWidgetItem(cat.name);
        nameItem->setForeground(QColor(Brand::PrimaryLight));
        nameItem->setData(Qt::UserRole, cat.id);
        m_table->setItem(row, 0, nameItem);

        // 描述
        const QString desc = cat.description.isEmpty()
                ? QStringLiteral("—") : cat.description;
        auto* descItem = new QTableWidgetItem(desc);
        descItem->setForeground(QColor(Brand::MutedForeground));
        m_table->setItem(row, 1, descItem);

        // 颜色：QLabel 色块
        const QString hex = cat.color.isEmpty() ? Brand::Primary : cat.color;
        auto* swatch = new QLabel;
        swatch->setFixedSize(20, 20);
        swatch->setAlignment(Qt::AlignCenter);
        swatch->setStyleSheet(
            QStringLiteral("background-color: %1; border: 1px solid %2; border-radius: %3px;")
                .arg(hex, Brand::Border).arg(Brand::RadiusSmall));
        m_table->setCellWidget(row, 2, swatch);

        // 排序
        auto* sortItem = new QTableWidgetItem(QString::number(cat.sortOrder));
        sortItem->setTextAlignment(Qt::AlignCenter);
        sortItem->setForeground(QColor(Brand::Foreground));
        m_table->setItem(row, 3, sortItem);

        // 关联提示词数（实时统计）
        const int count = DatabaseManager::instance().promptsByCategory(cat.id).size();
        auto* countItem = new QTableWidgetItem(QString::number(count));
        countItem->setTextAlignment(Qt::AlignCenter);
        countItem->setForeground(QColor(count > 0 ? Brand::Success.name() : Brand::MutedForeground));
        m_table->setItem(row, 4, countItem);

        // 创建时间
        const QString created = cat.createdAt.isValid()
                ? cat.createdAt.toString(QStringLiteral("yyyy-MM-dd HH:mm"))
                : QStringLiteral("—");
        auto* createdItem = new QTableWidgetItem(created);
        createdItem->setTextAlignment(Qt::AlignCenter);
        createdItem->setForeground(QColor(Brand::MutedForeground));
        m_table->setItem(row, 5, createdItem);

        // 操作按钮
        m_table->setCellWidget(row, 6, createActionButtons(cat.id));

        m_table->setRowHeight(row, 44);
        ++row;
    }

    if (row == 0) {
        m_table->insertRow(0);
        auto* empty = new QTableWidgetItem(QStringLiteral("暂无分类数据"));
        empty->setTextAlignment(Qt::AlignCenter);
        empty->setFlags(Qt::NoItemFlags);
        empty->setForeground(QColor(Brand::MutedForeground));
        m_table->setItem(0, 0, empty);
        m_table->setSpan(0, 0, 1, 7);
        m_table->setRowHeight(0, 56);
    }

    m_table->resizeColumnsToContents();
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
}

QWidget* CategoryManagementPage::createActionButtons(const QString& categoryId)
{
    auto* actions = new QWidget;
    auto* layout = new QHBoxLayout(actions);
    layout->setContentsMargins(4, 0, 4, 0);
    layout->setSpacing(6);

    auto* editBtn = new QPushButton;
    editBtn->setObjectName(QStringLiteral("IconButton"));
    editBtn->setIcon(IconLoader::load(QStringLiteral("pencil"), 14, Brand::MutedForeground));
    editBtn->setFixedSize(28, 28);
    editBtn->setCursor(Qt::PointingHandCursor);
    editBtn->setToolTip(QStringLiteral("编辑"));

    auto* delBtn = new QPushButton;
    delBtn->setObjectName(QStringLiteral("IconButton"));
    delBtn->setIcon(IconLoader::load(QStringLiteral("trash-2"), 14, Brand::Error.name()));
    delBtn->setFixedSize(28, 28);
    delBtn->setCursor(Qt::PointingHandCursor);
    delBtn->setToolTip(QStringLiteral("删除"));

    layout->addWidget(editBtn);
    layout->addWidget(delBtn);

    connect(editBtn, &QPushButton::clicked, this, [this, categoryId]() {
        onEditCategory(categoryId);
    });
    connect(delBtn, &QPushButton::clicked, this, [this, categoryId]() {
        onDeleteCategory(categoryId);
    });

    return actions;
}

// ============================================================
//  槽函数
// ============================================================

void CategoryManagementPage::onNewCategory()
{
    Category cat;
    cat.id = cat.generateId();
    cat.color = Brand::Primary;
    cat.sortOrder = 0;
    cat.createdAt = QDateTime::currentDateTime();

    if (!categoryDialog(this, cat, QStringLiteral("新建分类")))
        return;

    if (!DatabaseManager::instance().insertCategory(cat)) {
        QMessageBox::warning(this, QStringLiteral("错误"),
                             QStringLiteral("添加分类失败，请重试。"));
    }
    // dataChanged 信号会触发 refreshData()
}

void CategoryManagementPage::onEditCategory(const QString& id)
{
    Category cat = DatabaseManager::instance().getCategory(id);
    if (cat.id.isEmpty())
        return;

    if (!categoryDialog(this, cat, QStringLiteral("编辑分类")))
        return;

    if (!DatabaseManager::instance().updateCategory(cat)) {
        QMessageBox::warning(this, QStringLiteral("错误"),
                             QStringLiteral("更新分类失败，请重试。"));
    }
    // dataChanged 信号会触发 refreshData()
}

void CategoryManagementPage::onDeleteCategory(const QString& id)
{
    Category cat = DatabaseManager::instance().getCategory(id);
    if (cat.id.isEmpty())
        return;

    const int count = DatabaseManager::instance().promptsByCategory(id).size();

    const auto ret = (count > 0)
        ? QMessageBox::warning(this, QStringLiteral("删除分类"),
            QStringLiteral("分类「%1」当前关联 %2 个提示词。\n"
                           "删除后这些提示词仍会保留，但不再归属该分类。\n\n"
                           "确认删除该分类？此操作不可撤销。").arg(cat.name).arg(count),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
        : QMessageBox::question(this, QStringLiteral("删除分类"),
            QStringLiteral("确认删除分类「%1」？此操作不可撤销。").arg(cat.name),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);

    if (ret != QMessageBox::Yes)
        return;

    if (!DatabaseManager::instance().deleteCategory(id)) {
        QMessageBox::warning(this, QStringLiteral("错误"),
                             QStringLiteral("删除分类失败，请重试。"));
    }
    // dataChanged 信号会触发 refreshData()
}

void CategoryManagementPage::onRefresh()
{
    refreshData();
}
