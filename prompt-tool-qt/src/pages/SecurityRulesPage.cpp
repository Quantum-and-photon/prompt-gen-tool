// SecurityRulesPage.cpp — 安全规则管理页面实现

#include "SecurityRulesPage.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/SecurityRuleManager.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QLabel>
#include <QFrame>
#include <QLineEdit>
#include <QComboBox>
#include <QTextEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QAbstractItemView>
#include <QDialog>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QFileDialog>
#include <QListWidget>
#include <QListWidgetItem>
#include <QDateTime>
#include <algorithm>

namespace {

// 类型 -> 显示文本
QString typeDisplay(CustomRule::PatternType type)
{
    switch (type) {
    case CustomRule::Keyword: return QStringLiteral("关键词");
    case CustomRule::Regex:   return QStringLiteral("正则表达式");
    }
    return QStringLiteral("关键词");
}

// 严重级别 -> 显示文本
QString severityDisplay(CustomRule::Severity severity)
{
    switch (severity) {
    case CustomRule::Info:    return QStringLiteral("信息");
    case CustomRule::Warning: return QStringLiteral("警告");
    case CustomRule::Danger:  return QStringLiteral("危险");
    }
    return QStringLiteral("信息");
}

// 严重级别 -> 颜色
QColor severityColor(CustomRule::Severity severity)
{
    switch (severity) {
    case CustomRule::Info:    return QColor(Brand::MutedForeground);
    case CustomRule::Warning: return QColor(Brand::Warning);
    case CustomRule::Danger:  return QColor(Brand::Error);
    }
    return QColor(Brand::MutedForeground);
}

// 严重级别 (int) -> 颜色 (用于匹配结果)
QColor severityColorFromInt(int severity)
{
    if (severity == static_cast<int>(CustomRule::Danger))  return QColor(Brand::Error);
    if (severity == static_cast<int>(CustomRule::Warning)) return QColor(Brand::Warning);
    return QColor(Brand::MutedForeground);
}

// 规则编辑对话框（新增 / 编辑共用）
bool ruleDialog(QWidget* parent, CustomRule& rule, const QString& title)
{
    QDialog dlg(parent);
    dlg.setWindowTitle(title);
    dlg.setMinimumWidth(460);

    auto* form = new QFormLayout(&dlg);
    form->setSpacing(12);
    form->setContentsMargins(20, 20, 20, 20);

    auto* nameEdit = new QLineEdit(rule.name, &dlg);
    nameEdit->setPlaceholderText(QStringLiteral("如：敏感词检测"));

    auto* descEdit = new QLineEdit(rule.description, &dlg);
    descEdit->setPlaceholderText(QStringLiteral("规则用途描述"));

    auto* patternEdit = new QTextEdit(&dlg);
    patternEdit->setPlainText(rule.pattern);
    patternEdit->setPlaceholderText(QStringLiteral("输入关键词或正则表达式"));
    patternEdit->setMinimumHeight(80);

    auto* typeCombo = new QComboBox(&dlg);
    typeCombo->addItem(QStringLiteral("关键词"),     static_cast<int>(CustomRule::Keyword));
    typeCombo->addItem(QStringLiteral("正则表达式"), static_cast<int>(CustomRule::Regex));
    typeCombo->setCurrentIndex(static_cast<int>(rule.type));

    auto* severityCombo = new QComboBox(&dlg);
    severityCombo->addItem(QStringLiteral("信息"), static_cast<int>(CustomRule::Info));
    severityCombo->addItem(QStringLiteral("警告"), static_cast<int>(CustomRule::Warning));
    severityCombo->addItem(QStringLiteral("危险"), static_cast<int>(CustomRule::Danger));
    severityCombo->setCurrentIndex(static_cast<int>(rule.severity));

    auto* suggestionEdit = new QLineEdit(rule.suggestion, &dlg);
    suggestionEdit->setPlaceholderText(QStringLiteral("修复建议"));

    form->addRow(QStringLiteral("规则名称："), nameEdit);
    form->addRow(QStringLiteral("描述："), descEdit);
    form->addRow(QStringLiteral("匹配模式："), patternEdit);
    form->addRow(QStringLiteral("类型："), typeCombo);
    form->addRow(QStringLiteral("严重级别："), severityCombo);
    form->addRow(QStringLiteral("修复建议："), suggestionEdit);

    auto* btnBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, &dlg);
    form->addRow(btnBox);

    QObject::connect(btnBox, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(btnBox, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() != QDialog::Accepted)
        return false;

    const QString name = nameEdit->text().trimmed();
    if (name.isEmpty()) return false;

    rule.name        = name;
    rule.description = descEdit->text().trimmed();
    rule.pattern     = patternEdit->toPlainText().trimmed();
    rule.type        = static_cast<CustomRule::PatternType>(typeCombo->currentData().toInt());
    rule.severity    = static_cast<CustomRule::Severity>(severityCombo->currentData().toInt());
    rule.suggestion  = suggestionEdit->text().trimmed();
    return true;
}

} // namespace

// ============================================================
//  SecurityRulesPage
// ============================================================

SecurityRulesPage::SecurityRulesPage(QWidget* parent)
    : BasePage(QStringLiteral("安全规则"), parent)
{
    buildUI();
    refreshData();

    // 规则变更后自动刷新
    connect(SecurityRuleManager::instance(), &SecurityRuleManager::rulesChanged,
            this, [this]() { populateTable(); });
}

void SecurityRulesPage::buildUI()
{
    buildToolBar();
    buildRulesTable();
    buildTestSection();
    contentLayout()->addStretch();
}

// ------------------------------------------------------------
//  顶部工具条：标题 + 新建 / 导入 / 导出
// ------------------------------------------------------------

void SecurityRulesPage::buildToolBar()
{
    auto* header = createHeaderRow(QStringLiteral("管理自定义安全检测规则"));

    auto* importBtn = createSecondaryButton(QStringLiteral("导入规则"), QStringLiteral("upload"));
    auto* exportBtn = createSecondaryButton(QStringLiteral("导出规则"), QStringLiteral("download"));
    auto* createBtn = createPrimaryButton(QStringLiteral("新建规则"), QStringLiteral("plus"));

    importBtn->setMinimumHeight(36);
    exportBtn->setMinimumHeight(36);
    createBtn->setMinimumHeight(36);

    header->addWidget(importBtn);
    header->addWidget(exportBtn);
    header->addWidget(createBtn);

    contentLayout()->addLayout(header);

    connect(createBtn, &QPushButton::clicked, this, &SecurityRulesPage::onNewRule);
    connect(importBtn, &QPushButton::clicked, this, &SecurityRulesPage::onImportRules);
    connect(exportBtn, &QPushButton::clicked, this, &SecurityRulesPage::onExportRules);
}

// ------------------------------------------------------------
//  规则表格
// ------------------------------------------------------------

void SecurityRulesPage::buildRulesTable()
{
    m_rulesTable = new QTableWidget(0, 6);
    m_rulesTable->setObjectName(QStringLiteral("RulesTable"));
    m_rulesTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_rulesTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_rulesTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_rulesTable->setAlternatingRowColors(true);
    m_rulesTable->verticalHeader()->setVisible(false);
    m_rulesTable->setStyleSheet(QString(
        "QTableWidget { background-color: %1; border: 1px solid %2; border-radius: %3px; "
        "gridline-color: %2; color: %4; font-size: 13px; }"
        "QTableWidget::item { padding: 8px 6px; border: none; }"
        "QTableWidget::item:selected { background-color: rgba(129,140,248,0.18); color: %5; }"
        "QHeaderView::section { background-color: %6; color: %4; padding: 8px 6px; "
        "border: none; border-bottom: 1px solid %2; font-weight: 600; }")
        .arg(Brand::Card)
        .arg(Brand::Border)
        .arg(Brand::RadiusSmall)
        .arg(Brand::Foreground)
        .arg(Brand::PrimaryLight)
        .arg(Brand::Popover));

    m_rulesTable->setHorizontalHeaderLabels(
        {QStringLiteral("规则名称"), QStringLiteral("描述"),
         QStringLiteral("类型"), QStringLiteral("严重级别"),
         QStringLiteral("状态"), QStringLiteral("操作")});
    m_rulesTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_rulesTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_rulesTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_rulesTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_rulesTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_rulesTable->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    m_rulesTable->horizontalHeader()->setHighlightSections(false);

    contentLayout()->addWidget(m_rulesTable);
}

void SecurityRulesPage::populateTable()
{
    m_rulesTable->setRowCount(0);

    QList<CustomRule> rules = SecurityRuleManager::instance()->allRules();
    std::sort(rules.begin(), rules.end(),
              [](const CustomRule& a, const CustomRule& b) {
                  return a.createdAt > b.createdAt;
              });

    int row = 0;
    for (const auto& r : rules) {
        m_rulesTable->insertRow(row);

        // 规则名称
        auto* nameItem = new QTableWidgetItem(r.name);
        nameItem->setForeground(QColor(Brand::Foreground));
        nameItem->setData(Qt::UserRole, r.id);
        m_rulesTable->setItem(row, 0, nameItem);

        // 描述
        auto* descItem = new QTableWidgetItem(
            r.description.isEmpty() ? QStringLiteral("—") : r.description);
        descItem->setForeground(QColor(Brand::MutedForeground));
        m_rulesTable->setItem(row, 1, descItem);

        // 类型
        auto* typeItem = new QTableWidgetItem(typeDisplay(r.type));
        typeItem->setTextAlignment(Qt::AlignCenter);
        typeItem->setForeground(QColor(Brand::Primary));
        m_rulesTable->setItem(row, 2, typeItem);

        // 严重级别
        auto* sevItem = new QTableWidgetItem(severityDisplay(r.severity));
        sevItem->setTextAlignment(Qt::AlignCenter);
        sevItem->setForeground(severityColor(r.severity));
        m_rulesTable->setItem(row, 3, sevItem);

        // 状态
        auto* statusItem = new QTableWidgetItem(
            r.enabled ? QStringLiteral("启用") : QStringLiteral("禁用"));
        statusItem->setTextAlignment(Qt::AlignCenter);
        statusItem->setForeground(r.enabled ? QColor(Brand::Success)
                                            : QColor(Brand::MutedForeground));
        m_rulesTable->setItem(row, 4, statusItem);

        // 操作按钮：启用/禁用 + 编辑 + 删除
        auto* actions = new QWidget;
        auto* actLayout = new QHBoxLayout(actions);
        actLayout->setContentsMargins(4, 0, 4, 0);
        actLayout->setSpacing(6);

        auto* toggleBtn = new QPushButton;
        toggleBtn->setObjectName(QStringLiteral("IconButton"));
        toggleBtn->setText(r.enabled ? QStringLiteral("禁用") : QStringLiteral("启用"));
        toggleBtn->setCursor(Qt::PointingHandCursor);
        toggleBtn->setToolTip(r.enabled ? QStringLiteral("禁用规则")
                                        : QStringLiteral("启用规则"));
        toggleBtn->setStyleSheet(QString(
            "QPushButton { padding: 2px 8px; border-radius: %1px; font-size: 12px; }")
            .arg(Brand::RadiusSmall));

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

        actLayout->addWidget(toggleBtn);
        actLayout->addWidget(editBtn);
        actLayout->addWidget(delBtn);
        m_rulesTable->setCellWidget(row, 5, actions);

        const QString ruleId = r.id;
        const bool wasEnabled = r.enabled;
        connect(toggleBtn, &QPushButton::clicked, this, [ruleId, wasEnabled]() {
            if (wasEnabled)
                SecurityRuleManager::instance()->disableRule(ruleId);
            else
                SecurityRuleManager::instance()->enableRule(ruleId);
        });
        connect(editBtn, &QPushButton::clicked, this, [this, ruleId]() {
            CustomRule current;
            bool found = false;
            for (const auto& r : SecurityRuleManager::instance()->allRules()) {
                if (r.id == ruleId) { current = r; found = true; break; }
            }
            if (!found) return;
            if (!ruleDialog(this, current, QStringLiteral("编辑规则")))
                return;
            SecurityRuleManager::instance()->updateRule(current);
        });
        connect(delBtn, &QPushButton::clicked, this, [this, ruleId]() {
            CustomRule current;
            bool found = false;
            for (const auto& r : SecurityRuleManager::instance()->allRules()) {
                if (r.id == ruleId) { current = r; found = true; break; }
            }
            if (!found) return;
            const auto ret = QMessageBox::question(this, QStringLiteral("删除规则"),
                QStringLiteral("确认删除规则「%1」？此操作不可撤销。").arg(current.name),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
            if (ret != QMessageBox::Yes) return;
            SecurityRuleManager::instance()->removeRule(ruleId);
        });

        m_rulesTable->setRowHeight(row, 44);
        ++row;
    }

    if (row == 0) {
        m_rulesTable->insertRow(0);
        auto* empty = new QTableWidgetItem(QStringLiteral("暂无规则，点击「新建规则」添加"));
        empty->setTextAlignment(Qt::AlignCenter);
        empty->setFlags(Qt::NoItemFlags);
        empty->setForeground(QColor(Brand::MutedForeground));
        m_rulesTable->setItem(0, 0, empty);
        m_rulesTable->setRowHeight(0, 48);
        m_rulesTable->setSpan(0, 0, 1, 6);
    }
}

// ------------------------------------------------------------
//  测试规则区域
// ------------------------------------------------------------

void SecurityRulesPage::buildTestSection()
{
    QVBoxLayout* cardLayout = nullptr;
    QFrame* card = createCard(cardLayout);
    card->setStyleSheet(QString(
        "QFrame#Card { background-color: %1; border: 1px solid %2; border-radius: 12px; }")
        .arg(Brand::Card, Brand::Border));

    // 标题行
    auto* titleRow = new QHBoxLayout;
    titleRow->setSpacing(8);
    auto* iconLbl = new QLabel;
    iconLbl->setPixmap(IconLoader::load(QStringLiteral("shield-check"), 16, Brand::Primary)
                           .pixmap(16, 16));
    auto* title = new QLabel(QStringLiteral("测试规则"));
    title->setObjectName(QStringLiteral("CardTitle"));
    titleRow->addWidget(iconLbl);
    titleRow->addWidget(title);
    titleRow->addStretch();
    cardLayout->addLayout(titleRow);

    auto* desc = new QLabel(QStringLiteral("输入文本并点击「检测」按钮，查看匹配的安全规则结果"));
    desc->setObjectName(QStringLiteral("CardDescription"));
    cardLayout->addWidget(desc);

    // 输入框
    m_testInput = new QTextEdit;
    m_testInput->setPlaceholderText(QStringLiteral("在此输入要检测的文本..."));
    m_testInput->setMinimumHeight(80);
    m_testInput->setMaximumHeight(120);
    cardLayout->addWidget(m_testInput);

    // 检测按钮
    auto* btnRow = new QHBoxLayout;
    btnRow->addStretch();
    auto* checkBtn = createPrimaryButton(QStringLiteral("检测"), QStringLiteral("play"));
    btnRow->addWidget(checkBtn);
    cardLayout->addLayout(btnRow);

    // 结果列表标题
    auto* resultTitle = new QLabel(QStringLiteral("检测结果"));
    resultTitle->setObjectName(QStringLiteral("SectionHeader"));
    cardLayout->addWidget(resultTitle);

    // 结果列表
    m_testResults = new QListWidget;
    m_testResults->setObjectName(QStringLiteral("TestResults"));
    m_testResults->setMinimumHeight(120);
    m_testResults->setStyleSheet(QString(
        "QListWidget { background-color: %1; border: 1px solid %2; border-radius: %3px; "
        "padding: 4px; color: %4; font-size: 13px; }"
        "QListWidget::item { border-bottom: 1px solid %2; padding: 6px 4px; }"
        "QListWidget::item:selected { background-color: rgba(129,140,248,0.10); }")
        .arg(Brand::Card)
        .arg(Brand::Border)
        .arg(Brand::RadiusSmall)
        .arg(Brand::Foreground));
    cardLayout->addWidget(m_testResults);

    contentLayout()->addWidget(card);

    connect(checkBtn, &QPushButton::clicked, this, &SecurityRulesPage::onCheckText);
}

// ------------------------------------------------------------
//  数据刷新
// ------------------------------------------------------------

void SecurityRulesPage::refreshData()
{
    populateTable();
}

// ------------------------------------------------------------
//  槽函数
// ------------------------------------------------------------

void SecurityRulesPage::onNewRule()
{
    CustomRule rule;
    rule.type = CustomRule::Keyword;
    rule.severity = CustomRule::Warning;
    rule.enabled = true;
    rule.createdAt = QDateTime::currentDateTime();

    if (!ruleDialog(this, rule, QStringLiteral("新建规则")))
        return;

    SecurityRuleManager::instance()->addRule(rule);
}

void SecurityRulesPage::onImportRules()
{
    const QString filePath = QFileDialog::getOpenFileName(this,
        QStringLiteral("导入规则"),
        QString(),
        QStringLiteral("JSON 文件 (*.json)"));
    if (filePath.isEmpty()) return;

    if (SecurityRuleManager::instance()->importRules(filePath))
        QMessageBox::information(this, QStringLiteral("导入成功"),
            QStringLiteral("规则已成功导入：%1").arg(filePath));
    else
        QMessageBox::warning(this, QStringLiteral("导入失败"),
            QStringLiteral("无法导入规则文件，请检查文件格式是否正确。"));
}

void SecurityRulesPage::onExportRules()
{
    const QString filePath = QFileDialog::getSaveFileName(this,
        QStringLiteral("导出规则"),
        QStringLiteral("security_rules.json"),
        QStringLiteral("JSON 文件 (*.json)"));
    if (filePath.isEmpty()) return;

    if (SecurityRuleManager::instance()->exportRules(filePath))
        QMessageBox::information(this, QStringLiteral("导出成功"),
            QStringLiteral("规则已成功导出到：%1").arg(filePath));
    else
        QMessageBox::warning(this, QStringLiteral("导出失败"),
            QStringLiteral("导出规则失败，请检查文件路径是否可写。"));
}

void SecurityRulesPage::onCheckText()
{
    const QString inputText = m_testInput->toPlainText();
    if (inputText.trimmed().isEmpty()) {
        m_testResults->clear();
        auto* item = new QListWidgetItem(QStringLiteral("请输入要检测的文本"));
        item->setForeground(QColor(Brand::MutedForeground));
        m_testResults->addItem(item);
        return;
    }

    QList<RuleMatchResult> results = SecurityRuleManager::instance()->checkText(inputText);

    m_testResults->clear();
    if (results.isEmpty()) {
        auto* item = new QListWidgetItem(QStringLiteral("未发现匹配项"));
        item->setForeground(QColor(Brand::Success));
        m_testResults->addItem(item);
        return;
    }

    for (const auto& r : results) {
        const QString display = QStringLiteral("[%1] %2\n匹配: %3\n建议: %4")
            .arg(severityDisplay(static_cast<CustomRule::Severity>(r.severity)),
                 r.ruleName,
                 r.matchedText,
                 r.suggestion.isEmpty() ? QStringLiteral("无") : r.suggestion);
        auto* item = new QListWidgetItem(display);
        item->setForeground(severityColorFromInt(r.severity));
        m_testResults->addItem(item);
    }
}
