// ============================================================
//  ShortcutSettingsPage.cpp — P-05 快捷键设置页面实现
// ============================================================

#include "ShortcutSettingsPage.h"

#include <QTableWidgetItem>
#include <QAbstractItemView>
#include <QKeySequenceEdit>
#include <QPointer>
#include <QTimer>
#include <QList>
#include <QStringList>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFrame>
#include <memory>

namespace {
    // 快捷键定义（保持页面展示顺序）
    struct ShortcutDef { const char* id; const char* label; const char* def; };
    const QList<ShortcutDef> kShortcutDefs = {
        {"new",        "新建提示词", "Ctrl+N"},
        {"save",       "保存",       "Ctrl+S"},
        {"search",     "搜索",       "Ctrl+K"},
        {"generate",   "生成",       "Ctrl+Enter"},
        {"cancel",     "取消",       "Esc"},
        {"dashboard",  "仪表盘",     "Ctrl+1"},
        {"workspace",  "主工作台",   "Ctrl+2"},
        {"management", "提示词管理", "Ctrl+3"},
        {"security",   "安全检查",   "Ctrl+4"},
        {"settings",   "设置",       "Ctrl+5"},
    };

    // 根据 actionId 取展示名称
    QString labelForId(const QString& id)
    {
        for (const auto& d : kShortcutDefs)
            if (QString::fromLatin1(d.id) == id)
                return QString::fromLatin1(d.label);
        return id;
    }

    // 与 ConfigManager 一致的 QSettings
    QSettings appSettings()
    {
        return QSettings(QSettings::IniFormat, QSettings::UserScope,
                         QStringLiteral("PromptGen"), QStringLiteral("PromptGenTool"));
    }
}

ShortcutSettingsPage::ShortcutSettingsPage(QWidget* parent)
    : BasePage(QStringLiteral("快捷键设置"), parent)
{
    m_defaults = defaultShortcuts();
    buildUI();
    refreshData();
}

void ShortcutSettingsPage::buildUI()
{
    // 头部行
    auto* header = createHeaderRow(QStringLiteral("自定义快捷键绑定，自动检测冲突"));
    contentLayout()->addLayout(header);

    // 快捷键表格卡片
    QVBoxLayout* cardLayout = nullptr;
    auto* card = createCard(cardLayout);

    m_table = new QTableWidget(static_cast<int>(kShortcutDefs.size()), 3);
    m_table->setHorizontalHeaderLabels(
        {QStringLiteral("功能"), QStringLiteral("快捷键"), QStringLiteral("状态")});
    m_table->verticalHeader()->setVisible(false);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers); // 双击自定义捕获
    m_table->setAlternatingRowColors(true);
    m_table->setStyleSheet(tableStyleSheet());

    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setHighlightSections(false);

    cardLayout->addWidget(m_table);
    contentLayout()->addWidget(card);

    connect(m_table, &QTableWidget::cellDoubleClicked,
            this, &ShortcutSettingsPage::onCellDoubleClicked);

    // 冲突检测区
    m_conflictLabel = new QLabel;
    m_conflictLabel->setWordWrap(true);
    contentLayout()->addWidget(m_conflictLabel);

    // 底部操作栏
    auto* footer = new QHBoxLayout;
    footer->setSpacing(12);
    footer->addStretch();
    m_restoreBtn = createSecondaryButton(QStringLiteral("恢复默认"), "refresh-cw");
    m_saveBtn = createPrimaryButton(QStringLiteral("保存"), "save");
    footer->addWidget(m_restoreBtn);
    footer->addWidget(m_saveBtn);
    contentLayout()->addLayout(footer);

    connect(m_restoreBtn, &QPushButton::clicked, this, &ShortcutSettingsPage::onRestoreDefaults);
    connect(m_saveBtn, &QPushButton::clicked, this, &ShortcutSettingsPage::onSave);
}

QString ShortcutSettingsPage::tableStyleSheet() const
{
    return QStringLiteral(
        "QTableWidget { background-color: %1; alternate-background-color: #181820; "
        "border: 1px solid %2; border-radius: %3px; gridline-color: %2; color: %4; outline: none; }"
        "QTableWidget::item { padding: 8px 10px; border: none; }"
        "QTableWidget::item:selected { background-color: rgba(129,140,248,0.18); color: %4; }"
        "QHeaderView::section { background-color: %5; color: %6; padding: 8px 10px; "
        "border: none; border-right: 1px solid %2; font-weight: 600; }"
        "QTableCornerButton::section { background-color: %5; border: none; }"
    ).arg(Brand::Card, Brand::Border, QString::number(Brand::RadiusSmall),
          Brand::Foreground, Brand::Popover, Brand::MutedForeground);
}

QMap<QString, QString> ShortcutSettingsPage::defaultShortcuts() const
{
    QMap<QString, QString> m;
    for (const auto& d : kShortcutDefs)
        m.insert(QString::fromLatin1(d.id), QString::fromLatin1(d.def));
    return m;
}

void ShortcutSettingsPage::loadShortcuts()
{
    QSettings s = appSettings();
    m_shortcuts.clear();
    for (const auto& d : kShortcutDefs) {
        const QString id = QString::fromLatin1(d.id);
        m_shortcuts[id] =
            s.value(settingsKey(id), QString::fromLatin1(d.def)).toString();
    }
}

void ShortcutSettingsPage::populateTable()
{
    m_table->setRowCount(static_cast<int>(kShortcutDefs.size()));
    int row = 0;
    for (const auto& d : kShortcutDefs) {
        const QString id = QString::fromLatin1(d.id);

        auto* funcItem = new QTableWidgetItem(QString::fromLatin1(d.label));
        funcItem->setData(Qt::UserRole, id);
        funcItem->setFlags(funcItem->flags() & ~Qt::ItemIsEditable);
        m_table->setItem(row, 0, funcItem);

        auto* keyItem = new QTableWidgetItem(m_shortcuts.value(id, QString::fromLatin1(d.def)));
        keyItem->setFlags(keyItem->flags() & ~Qt::ItemIsEditable);
        keyItem->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(row, 1, keyItem);

        auto* statusItem = new QTableWidgetItem(QStringLiteral("正常"));
        statusItem->setFlags(statusItem->flags() & ~Qt::ItemIsEditable);
        statusItem->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(row, 2, statusItem);

        ++row;
    }
    detectConflicts();
}

void ShortcutSettingsPage::detectConflicts()
{
    // 按快捷键分组
    QMap<QString, QStringList> bySeq;
    for (auto it = m_shortcuts.constBegin(); it != m_shortcuts.constEnd(); ++it)
        bySeq[it.value()].append(it.key());

    // 更新状态列
    for (int r = 0; r < m_table->rowCount(); ++r) {
        auto* funcItem = m_table->item(r, 0);
        auto* statusItem = m_table->item(r, 2);
        if (!funcItem || !statusItem)
            continue;
        const QString id = funcItem->data(Qt::UserRole).toString();
        const QString seq = m_shortcuts.value(id);
        const bool conflict = bySeq.value(seq).size() > 1;
        if (conflict) {
            statusItem->setText(QStringLiteral("冲突"));
            statusItem->setForeground(Brand::Error);
        } else {
            statusItem->setText(QStringLiteral("正常"));
            statusItem->setForeground(Brand::Success);
        }
    }

    // 冲突汇总
    QStringList conflictDescs;
    for (auto it = bySeq.constBegin(); it != bySeq.constEnd(); ++it) {
        if (it.value().size() > 1) {
            QStringList labels;
            for (const QString& id : it.value())
                labels << labelForId(id);
            conflictDescs << QStringLiteral("%1 \u2192 %2")
                                 .arg(it.key(), labels.join(QStringLiteral("\u3001")));
        }
    }

    if (conflictDescs.isEmpty()) {
        m_conflictLabel->setText(QStringLiteral("\u2714 无快捷键冲突"));
        m_conflictLabel->setStyleSheet(
            QStringLiteral("color: %1; font-size: 12px;").arg(Brand::Success.name()));
    } else {
        m_conflictLabel->setText(
            QStringLiteral("\u26A0 检测到冲突：%1").arg(conflictDescs.join(QStringLiteral("\uFF1B"))));
        m_conflictLabel->setStyleSheet(
            QStringLiteral("color: %1; font-size: 12px; font-weight: 600;")
                .arg(Brand::Error.name()));
    }
}

void ShortcutSettingsPage::onCellDoubleClicked(int row, int column)
{
    if (column != 1)
        return;
    auto* funcItem = m_table->item(row, 0);
    if (!funcItem)
        return;
    const QString id = funcItem->data(Qt::UserRole).toString();

    auto* edit = new QKeySequenceEdit(this);
    edit->setStyleSheet(
        QStringLiteral("QKeySequenceEdit { background: %1; border: 1px solid %2; "
                       "border-radius: %3px; color: %4; padding: 4px 8px; }")
            .arg(Brand::Popover, Brand::Primary,
                 QString::number(Brand::RadiusSmall), Brand::Foreground));
    // 先设置当前值（在连接信号之前，避免立即提交）
    edit->setKeySequence(QKeySequence(m_shortcuts.value(id)));

    m_table->setCellWidget(row, column, edit);
    edit->setFocus();

    auto committed = std::make_shared<bool>(false);
    QPointer<QKeySequenceEdit> editGuard(edit);
    QPointer<ShortcutSettingsPage> pageGuard(this);

    auto doCommit = [this, id, row, editGuard, pageGuard, committed]() {
        if (*committed)
            return;
        *committed = true;
        if (!pageGuard || !editGuard)
            return;

        QKeySequence seq = editGuard->keySequence();
        // 空序列视为取消，保持当前值
        const QString seqStr = seq.isEmpty() ? m_shortcuts.value(id) : seq.toString();
        m_shortcuts[id] = seqStr;

        if (auto* cell = m_table->item(row, 1))
            cell->setText(seqStr);
        detectConflicts();

        // 延迟移除控件，避免在信号槽中删除 sender
        QPointer<QTableWidget> tableGuard(m_table);
        QTimer::singleShot(0, this, [tableGuard, editGuard, row]() {
            if (tableGuard && editGuard)
                tableGuard->removeCellWidget(row, 1);
        });
    };

    // 按下新的快捷键组合立即绑定
    connect(edit, &QKeySequenceEdit::keySequenceChanged, this,
            [doCommit](const QKeySequence& seq) {
                if (!seq.isEmpty())
                    doCommit();
            });
    // 失去焦点或回车时提交（取消则保持原值）
    connect(edit, &QKeySequenceEdit::editingFinished, this, [doCommit]() { doCommit(); });
}

void ShortcutSettingsPage::onRestoreDefaults()
{
    m_shortcuts = m_defaults;
    populateTable();
    QMessageBox::information(this, QStringLiteral("快捷键"),
                             QStringLiteral("已恢复为默认快捷键，点击「保存」以持久化。"));
}

void ShortcutSettingsPage::onSave()
{
    // 冲突确认
    QMap<QString, QStringList> bySeq;
    for (auto it = m_shortcuts.constBegin(); it != m_shortcuts.constEnd(); ++it)
        bySeq[it.value()].append(it.key());
    bool hasConflict = false;
    for (auto it = bySeq.constBegin(); it != bySeq.constEnd(); ++it) {
        if (it.value().size() > 1) { hasConflict = true; break; }
    }
    if (hasConflict) {
        const auto ret = QMessageBox::warning(
            this, QStringLiteral("存在冲突"),
            QStringLiteral("当前快捷键存在冲突，仍要保存吗？"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (ret != QMessageBox::Yes)
            return;
    }
    saveShortcuts();
    QMessageBox::information(this, QStringLiteral("快捷键"), QStringLiteral("快捷键已保存。"));
}

void ShortcutSettingsPage::saveShortcuts()
{
    QSettings s = appSettings();
    for (auto it = m_shortcuts.constBegin(); it != m_shortcuts.constEnd(); ++it)
        s.setValue(settingsKey(it.key()), it.value());
    s.sync();
}

QString ShortcutSettingsPage::settingsKey(const QString& actionName) const
{
    return QStringLiteral("shortcuts/") + actionName;
}

void ShortcutSettingsPage::refreshData()
{
    loadShortcuts();
    populateTable();
}