// TemplatesPage.cpp — 格式模板编辑页面实现

#include "TemplatesPage.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"
#include "core/TemplateEngine.h"
#include "core/NavigationManager.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QFrame>
#include <QFont>
#include <QTextEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QSplitter>
#include <QPushButton>
#include <QInputDialog>
#include <QMessageBox>
#include <QFileDialog>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QUuid>
#include <QDateTime>
#include <QMap>
#include <QFile>

TemplatesPage::TemplatesPage(QWidget* parent)
    : BasePage("格式模板编辑", parent)
{
    buildUI();

    // 数据变更后刷新列表
    connect(&AppContext::instance(), &AppContext::templatesChanged, this, [this]() {
        // 保存当前选中 ID
        QString currentId;
        if (m_templatesList->currentItem())
            currentId = m_templatesList->currentItem()->data(Qt::UserRole).toString();

        // 重新加载列表
        QList<Template> templates = DatabaseManager::instance().allTemplates();
        m_templatesList->clear();
        for (const auto& t : templates) {
            auto* item = new QListWidgetItem(t.name.isEmpty() ? QStringLiteral("(未命名)") : t.name);
            item->setData(Qt::UserRole, t.id);
            m_templatesList->addItem(item);
            if (t.id == currentId) m_templatesList->setCurrentItem(item);
        }

        // 更新计数
        if (auto* cnt = m_templatesList->parent()->findChild<QLabel*>("TemplateCountLabel"))
            cnt->setText(QStringLiteral("共 %1 个模板").arg(templates.size()));

        if (templates.isEmpty()) {
            m_templateEditor->clear();
            m_variablesTable->setRowCount(0);
        }
    });
}

void TemplatesPage::buildUI()
{
    buildTopBar(contentLayout());

    auto* mainLayout = new QHBoxLayout;
    mainLayout->setSpacing(16);
    contentLayout()->addLayout(mainLayout, 1);

    buildLeftList(mainLayout);
    buildRightEditor(mainLayout);

    buildBottomBar(contentLayout());
}

void TemplatesPage::buildTopBar(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(12);

    auto* backBtn = createSecondaryButton("返回", "arrow-left");

    auto* titleLbl = new QLabel("格式模板编辑");
    titleLbl->setObjectName("H1Label");

    bar->addWidget(backBtn);
    bar->addSpacing(4);
    bar->addWidget(titleLbl);
    bar->addStretch();

    auto* saveBtn = createPrimaryButton("保存模板", "save");
    auto* previewBtn = createSecondaryButton("预览", "eye");

    bar->addWidget(saveBtn);
    bar->addWidget(previewBtn);

    parent->addLayout(bar);

    connect(backBtn, &QPushButton::clicked, this, &TemplatesPage::onBack);
    connect(saveBtn, &QPushButton::clicked, this, &TemplatesPage::onSave);
    connect(previewBtn, &QPushButton::clicked, this, &TemplatesPage::onPreview);
}

void TemplatesPage::buildLeftList(QHBoxLayout* root)
{
    auto* leftFrame = new QFrame;
    leftFrame->setObjectName("Card");
    leftFrame->setFixedWidth(240);
    auto* leftLayout = new QVBoxLayout(leftFrame);
    leftLayout->setContentsMargins(16, 16, 16, 16);
    leftLayout->setSpacing(12);

    auto* listTitle = new QLabel("模板列表");
    listTitle->setObjectName("SectionHeader");
    leftLayout->addWidget(listTitle);

    QList<Template> templates = DatabaseManager::instance().allTemplates();
    auto* countLbl = new QLabel(QStringLiteral("共 %1 个模板").arg(templates.size()));
    countLbl->setObjectName("TemplateCountLabel");
    countLbl->setStyleSheet("color: #71717a; font-size: 12px;");
    leftLayout->addWidget(countLbl);

    // 新建 / 删除 按钮
    auto* btnRow = new QHBoxLayout;
    btnRow->setSpacing(8);
    auto* newBtn = createPrimaryButton("新建", "plus");
    newBtn->setFixedHeight(30);
    auto* delBtn = createSecondaryButton("删除", "trash-2");
    delBtn->setFixedHeight(30);
    btnRow->addWidget(newBtn);
    btnRow->addWidget(delBtn);
    leftLayout->addLayout(btnRow);

    m_templatesList = new QListWidget;
    m_templatesList->setObjectName("TemplatesList");
    for (const auto& t : templates) {
        auto* item = new QListWidgetItem(t.name.isEmpty() ? QStringLiteral("(未命名)") : t.name);
        item->setData(Qt::UserRole, t.id);
        m_templatesList->addItem(item);
    }
    if (m_templatesList->count() > 0)
        m_templatesList->setCurrentRow(0);
    leftLayout->addWidget(m_templatesList, 1);

    root->addWidget(leftFrame);

    connect(m_templatesList, &QListWidget::currentRowChanged, this, &TemplatesPage::onTemplateSelected);

    // 新建模板
    connect(newBtn, &QPushButton::clicked, this, [this]() {
        m_templateEditor->clear();
        m_variablesTable->setRowCount(0);
        m_templateEditor->setProperty("templateId", QString());
        m_templatesList->clearSelection();
        m_templateEditor->setFocus();
    });

    // 删除模板
    connect(delBtn, &QPushButton::clicked, this, [this]() {
        if (!m_templatesList->currentItem()) return;
        const QString tplId = m_templatesList->currentItem()->data(Qt::UserRole).toString();
        if (tplId.isEmpty()) return;

        const auto ret = QMessageBox::question(this, QStringLiteral("删除模板"),
            QStringLiteral("确认删除当前模板？此操作不可撤销。"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (ret != QMessageBox::Yes) return;

        DatabaseManager::instance().deleteTemplate(tplId);
    });
}

void TemplatesPage::buildRightEditor(QHBoxLayout* root)
{
    auto* splitter = new QSplitter(Qt::Vertical);
    splitter->setHandleWidth(8);
    splitter->setChildrenCollapsible(false);
    root->addWidget(splitter, 1);

    // ---- 上方：模板编辑器卡片 ----
    QVBoxLayout* editorLayout;
    auto* editorCard = createCard(editorLayout);
    splitter->addWidget(editorCard);

    auto* editorTitle = new QLabel("模板编辑器");
    editorTitle->setObjectName("SectionHeader");
    editorLayout->addWidget(editorTitle);

    auto* editorDesc = new QLabel("使用 {{变量名}} 占位符定义动态内容");
    editorDesc->setObjectName("MutedLabel");
    editorLayout->addWidget(editorDesc);

    m_templateEditor = new QTextEdit;
    m_templateEditor->setObjectName("TemplateEditor");
    QFont monoFont;
    QStringList monoFamilies = Brand::FontMono.split(',', Qt::SkipEmptyParts);
    for (auto& f : monoFamilies) f = f.trimmed();
    monoFont.setFamilies(monoFamilies);
    monoFont.setPointSize(11);
    monoFont.setStyleHint(QFont::Monospace);
    m_templateEditor->setFont(monoFont);

    // 加载第一个模板
    if (m_templatesList->count() > 0)
        loadTemplate(0);
    else
        m_templateEditor->setPlaceholderText(QStringLiteral("选择左侧模板或点击「新建」开始编辑..."));

    editorLayout->addWidget(m_templateEditor, 1);

    // ---- 下方：变量列表卡片 ----
    QVBoxLayout* varLayout;
    auto* varCard = createCard(varLayout);
    splitter->addWidget(varCard);

    auto* varTitle = new QLabel("变量列表");
    varTitle->setObjectName("SectionHeader");
    varLayout->addWidget(varTitle);

    auto* varDesc = new QLabel("模板中引用的变量定义与默认值");
    varDesc->setObjectName("MutedLabel");
    varLayout->addWidget(varDesc);

    m_variablesTable = new QTableWidget(0, 4);
    m_variablesTable->setObjectName("VariablesTable");
    m_variablesTable->setHorizontalHeaderLabels({"变量名", "类型", "默认值", "描述"});
    m_variablesTable->verticalHeader()->setVisible(false);
    m_variablesTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_variablesTable->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    m_variablesTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_variablesTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_variablesTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_variablesTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_variablesTable->setMinimumHeight(180);

    varLayout->addWidget(m_variablesTable, 1);

    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    splitter->setSizes(QList<int>{420, 280});
}

void TemplatesPage::buildBottomBar(QVBoxLayout* parent)
{
    auto* bar = new QHBoxLayout;
    bar->setSpacing(12);

    auto* newVarBtn = createSecondaryButton("新建变量", "plus");
    auto* validateBtn = createSecondaryButton("验证模板", "check");
    auto* exportBtn = createSecondaryButton("导出模板", "download");

    bar->addWidget(newVarBtn);
    bar->addWidget(validateBtn);
    bar->addStretch();
    bar->addWidget(exportBtn);

    parent->addLayout(bar);

    connect(newVarBtn, &QPushButton::clicked, this, &TemplatesPage::onNewVariable);
    connect(validateBtn, &QPushButton::clicked, this, &TemplatesPage::onValidate);
    connect(exportBtn, &QPushButton::clicked, this, &TemplatesPage::onExport);
}

void TemplatesPage::loadTemplate(int row)
{
    if (!m_templateEditor)
        return;

    if (row < 0 || row >= m_templatesList->count()) {
        m_templateEditor->clear();
        m_variablesTable->setRowCount(0);
        return;
    }

    const QString tplId = m_templatesList->item(row)->data(Qt::UserRole).toString();
    m_templateEditor->setProperty("templateId", tplId);

    // 从数据库加载
    Template tpl;
    bool found = false;
    for (const auto& t : DatabaseManager::instance().allTemplates()) {
        if (t.id == tplId) { tpl = t; found = true; break; }
    }

    if (!found) {
        m_templateEditor->clear();
        m_variablesTable->setRowCount(0);
        return;
    }

    m_templateEditor->setPlainText(tpl.content);

    // 使用 TemplateEngine 提取变量
    const QStringList varNames = TemplateEngine::extractVariables(tpl.content);
    const QList<QPair<QString, QString>> detectedTypes = TemplateEngine::detectVariableTypes(tpl.content);

    m_variablesTable->setRowCount(0);
    for (int i = 0; i < varNames.size(); ++i) {
        m_variablesTable->insertRow(i);
        m_variablesTable->setItem(i, 0, new QTableWidgetItem(QStringLiteral("{{%1}}").arg(varNames[i])));

        // 查找推断类型
        QString typeStr = "string";
        for (const auto& dt : detectedTypes) {
            if (dt.first == varNames[i]) { typeStr = dt.second; break; }
        }
        m_variablesTable->setItem(i, 1, new QTableWidgetItem(typeStr));

        // 默认值/描述：从 Template 自带的 variables 列表中查找
        QString defVal;
        for (const auto& v : tpl.variables) {
            if (v == varNames[i]) { defVal = v; break; }
        }
        m_variablesTable->setItem(i, 2, new QTableWidgetItem(defVal));
        m_variablesTable->setItem(i, 3, new QTableWidgetItem(QString()));
    }
}

// ============================================================
//  槽函数
// ============================================================

void TemplatesPage::onBack()
{
    NavigationManager::instance().navigateTo("page-workspace");
}

void TemplatesPage::onSave()
{
    const QString content = m_templateEditor->toPlainText();
    if (content.trimmed().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("保存失败"), QStringLiteral("模板内容不能为空。"));
        return;
    }

    // 获取当前模板 ID
    const QString currentId = m_templateEditor->property("templateId").toString();

    // 查找现有模板
    Template tpl;
    bool editing = false;
    if (!currentId.isEmpty()) {
        for (const auto& t : DatabaseManager::instance().allTemplates()) {
            if (t.id == currentId) { tpl = t; editing = true; break; }
        }
    }

    // 输入模板名称
    bool ok = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("保存模板"),
        QStringLiteral("模板名称："), QLineEdit::Normal,
        editing ? tpl.name : QStringLiteral("新模板"), &ok);
    if (!ok || name.trimmed().isEmpty()) return;

    if (!editing) {
        tpl.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        tpl.createdAt = QDateTime::currentDateTime();
    }

    tpl.name = name.trimmed();
    tpl.content = content;
    tpl.updatedAt = QDateTime::currentDateTime();

    // 提取变量
    const QStringList vars = TemplateEngine::extractVariables(content);
    tpl.variables = vars;

    // 输入分类
    const QString category = QInputDialog::getText(this, QStringLiteral("保存模板"),
        QStringLiteral("分类（可选）："), QLineEdit::Normal, tpl.category, &ok);
    if (ok) tpl.category = category.trimmed();

    if (editing)
        DatabaseManager::instance().updateTemplate(tpl);
    else
        DatabaseManager::instance().insertTemplate(tpl);

    // 更新编辑器属性
    m_templateEditor->setProperty("templateId", tpl.id);

    QMessageBox::information(this, QStringLiteral("保存成功"),
        QStringLiteral("模板「%1」已保存。").arg(tpl.name));
}

void TemplatesPage::onPreview()
{
    const QString content = m_templateEditor->toPlainText();
    if (content.trimmed().isEmpty()) {
        QMessageBox::information(this, QStringLiteral("预览"), QStringLiteral("模板内容为空。"));
        return;
    }

    // 使用 TemplateEngine 提取变量
    const QStringList varNames = TemplateEngine::extractVariables(content);

    if (varNames.isEmpty()) {
        // 无变量，直接显示内容
        QDialog dlg(this);
        dlg.setWindowTitle(QStringLiteral("模板预览"));
        dlg.setMinimumSize(500, 400);
        auto* layout = new QVBoxLayout(&dlg);
        auto* browser = new QTextEdit(&dlg);
        browser->setReadOnly(true);
        browser->setPlainText(content);
        layout->addWidget(browser);
        auto* closeBtn = new QPushButton(QStringLiteral("关闭"), &dlg);
        layout->addWidget(closeBtn);
        connect(closeBtn, &QPushButton::clicked, &dlg, &QDialog::accept);
        dlg.exec();
        return;
    }

    // 有变量，显示输入对话框
    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("模板预览 — 填写变量"));
    dlg.setMinimumWidth(450);
    auto* form = new QFormLayout(&dlg);
    form->setSpacing(10);
    form->setContentsMargins(20, 20, 20, 20);

    QMap<QString, QLineEdit*> inputs;
    for (const auto& varName : varNames) {
        auto* edit = new QLineEdit(&dlg);
        edit->setPlaceholderText(QStringLiteral("输入 %1 的值...").arg(varName));
        form->addRow(QStringLiteral("{{%1}}:").arg(varName), edit);
        inputs[varName] = edit;
    }

    auto* btnBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, &dlg);
    form->addRow(btnBox);
    connect(btnBox, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btnBox, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() != QDialog::Accepted)
        return;

    // 构建变量值映射
    QMap<QString, QString> varMap;
    for (auto it = inputs.begin(); it != inputs.end(); ++it) {
        varMap[it.key()] = it.value()->text();
    }

    // 使用 TemplateEngine::render() 渲染
    const QString rendered = TemplateEngine::render(content, varMap);

    // 显示渲染结果
    QDialog resultDlg(this);
    resultDlg.setWindowTitle(QStringLiteral("模板预览结果"));
    resultDlg.setMinimumSize(500, 400);
    auto* layout = new QVBoxLayout(&resultDlg);
    auto* browser = new QTextEdit(&resultDlg);
    browser->setReadOnly(true);
    browser->setPlainText(rendered);
    layout->addWidget(browser);
    auto* closeBtn = new QPushButton(QStringLiteral("关闭"), &resultDlg);
    layout->addWidget(closeBtn);
    connect(closeBtn, &QPushButton::clicked, &resultDlg, &QDialog::accept);
    resultDlg.exec();
}

void TemplatesPage::onNewVariable()
{
    int row = m_variablesTable->rowCount();
    m_variablesTable->insertRow(row);
    m_variablesTable->setItem(row, 0, new QTableWidgetItem(QStringLiteral("{{新变量}}")));
    m_variablesTable->setItem(row, 1, new QTableWidgetItem("string"));
    m_variablesTable->setItem(row, 2, new QTableWidgetItem(QString()));
    m_variablesTable->setItem(row, 3, new QTableWidgetItem(QString()));
    m_variablesTable->editItem(m_variablesTable->item(row, 0));
}

void TemplatesPage::onValidate()
{
    const QString content = m_templateEditor->toPlainText();
    if (content.trimmed().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("验证"), QStringLiteral("模板内容为空。"));
        return;
    }

    QStringList errors;
    const bool valid = TemplateEngine::validateTemplate(content, errors);

    if (valid) {
        const QStringList vars = TemplateEngine::extractVariables(content);
        QMessageBox::information(this, QStringLiteral("验证通过"),
            QStringLiteral("模板语法正确，共检测到 %1 个变量。").arg(vars.size()));
    } else {
        QMessageBox::warning(this, QStringLiteral("验证失败"),
            QStringLiteral("模板存在以下问题：\n%1").arg(errors.join("\n")));
    }
}

void TemplatesPage::onExport()
{
    const QString content = m_templateEditor->toPlainText();
    if (content.trimmed().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("导出"), QStringLiteral("模板内容为空。"));
        return;
    }

    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("导出模板"),
        QStringLiteral("template.txt"), QStringLiteral("文本文件 (*.txt);;所有文件 (*.*)"));
    if (path.isEmpty()) return;

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, QStringLiteral("导出失败"), QStringLiteral("无法写入文件。"));
        return;
    }
    file.write(content.toUtf8());
    file.close();

    QMessageBox::information(this, QStringLiteral("导出成功"),
        QStringLiteral("模板已导出到：%1").arg(path));
}

void TemplatesPage::onTemplateSelected(int row)
{
    loadTemplate(row);
}
