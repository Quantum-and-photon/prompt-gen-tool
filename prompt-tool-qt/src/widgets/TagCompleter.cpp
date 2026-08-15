// ============================================================
//  TagCompleter.cpp — L-12 标签自动补全组件实现
// ============================================================

#include "TagCompleter.h"

#include <QStringListModel>
#include <QRegularExpression>
#include <QLayout>
#include <QListView>

TagCompleter::TagCompleter(QWidget* parent)
    : QWidget(parent)
{
    m_flowLayout = new QHBoxLayout(this);
    m_flowLayout->setContentsMargins(0, 0, 0, 0);
    m_flowLayout->setSpacing(6);

    // 输入框
    m_input = new QLineEdit(this);
    m_input->setPlaceholderText(QStringLiteral("输入标签后回车或逗号确认..."));
    m_input->setFixedHeight(32);

    const QString r = QString::number(Brand::RadiusSmall);
    m_input->setStyleSheet(
        QStringLiteral("QLineEdit { background: %1; border: 1px solid %2; border-radius: %3px; "
                       "padding: 0 10px; color: %4; font-size: 13px; "
                       "selection-background-color: rgba(129,140,248,0.3); }"
                       "QLineEdit:focus { border-color: %5; }")
            .arg(Brand::Card, Brand::Border, r, Brand::Foreground, Brand::Primary));

    // 补全器
    m_completer = new QCompleter(this);
    m_completer->setCaseSensitivity(Qt::CaseInsensitive);
    m_completer->setFilterMode(Qt::MatchContains);
    m_completer->setCompletionMode(QCompleter::PopupCompletion);
    m_input->setCompleter(m_completer);

    // 补全弹窗暗色样式
    m_completer->popup()->setStyleSheet(
        QStringLiteral("QListView { background: %1; border: 1px solid %2; color: %3; "
                       "selection-background-color: rgba(129,140,248,0.3); "
                       "selection-color: %3; outline: none; }")
            .arg(Brand::Popover, Brand::Border, Brand::Foreground));

    m_flowLayout->addWidget(m_input, 1);

    connect(m_input, &QLineEdit::returnPressed, this, &TagCompleter::onReturnPressed);
    connect(m_input, &QLineEdit::textChanged, this, &TagCompleter::onTextChanged);
    // 从下拉列表选中条目时直接添加
    connect(m_completer, QOverload<const QString&>::of(&QCompleter::activated),
            this, [this](const QString& text) {
                addTag(text);
                m_input->clear();
            });
}

void TagCompleter::setTags(const QStringList& tags)
{
    m_availableTags = tags;
    m_availableTags.removeDuplicates();
    auto* model = new QStringListModel(m_availableTags, this);
    m_completer->setModel(model);
}

void TagCompleter::setCurrentTags(const QStringList& tags)
{
    m_currentTags.clear();
    for (const QString& t : tags) {
        const QString trimmed = t.trimmed();
        if (!trimmed.isEmpty())
            m_currentTags.append(trimmed);
    }
    m_currentTags.removeDuplicates();
    rebuildPills();
    emit tagsChanged(m_currentTags);
}

QStringList TagCompleter::currentTags() const
{
    return m_currentTags;
}

void TagCompleter::setPlaceholder(const QString& text)
{
    m_input->setPlaceholderText(text);
}

void TagCompleter::onReturnPressed()
{
    const QString text = m_input->text().trimmed();
    if (text.isEmpty())
        return;
    addTag(text);
    m_input->clear();
}

void TagCompleter::onTextChanged(const QString& text)
{
    // 半角/全角逗号触发添加
    if (!text.contains(QLatin1Char(',')) && !text.contains(QStringLiteral("\uFF0C")))
        return;

    m_input->blockSignals(true);
    m_input->clear();
    m_input->blockSignals(false);

    const QStringList parts =
        text.split(QRegularExpression(QStringLiteral("[,\uFF0C]")), Qt::SkipEmptyParts);
    for (const QString& p : parts)
        addTag(p.trimmed());
}

void TagCompleter::addTag(const QString& rawTag)
{
    const QString tag = rawTag.trimmed();
    if (tag.isEmpty())
        return;

    // 大小写不敏感去重
    for (const QString& t : m_currentTags) {
        if (t.compare(tag, Qt::CaseInsensitive) == 0)
            return;
    }

    m_currentTags.append(tag);
    rebuildPills();
    emit tagAdded(tag);
    emit tagsChanged(m_currentTags);
}

void TagCompleter::removeTag(const QString& tag)
{
    m_currentTags.removeAll(tag);
    rebuildPills();
    emit tagRemoved(tag);
    emit tagsChanged(m_currentTags);
}

void TagCompleter::rebuildPills()
{
    // 移除布局中所有控件（输入框稍后重新添加）
    while (m_flowLayout->count() > 0) {
        QLayoutItem* item = m_flowLayout->takeAt(0);
        if (!item)
            continue;
        QWidget* w = item->widget();
        if (w && w != m_input)
            w->deleteLater();
        delete item;
    }

    // 重新添加已选标签 pill
    for (const QString& tag : m_currentTags)
        m_flowLayout->addWidget(createPill(tag));

    // 输入框占剩余空间
    m_flowLayout->addWidget(m_input, 1);
}

QFrame* TagCompleter::createPill(const QString& tag)
{
    auto* pill = new QFrame;
    pill->setObjectName(QStringLiteral("TagPillItem"));
    pill->setStyleSheet(
        QStringLiteral("QFrame#TagPillItem { background: rgba(129,140,248,0.15); "
                       "border-radius: %1px; }")
            .arg(QString::number(Brand::RadiusSmall)));

    auto* lay = new QHBoxLayout(pill);
    lay->setContentsMargins(8, 4, 6, 4);
    lay->setSpacing(4);

    auto* lbl = new QLabel(tag, pill);
    lbl->setStyleSheet(
        QStringLiteral("color: %1; font-size: 12px; border: none; background: transparent;")
            .arg(Brand::PrimaryLight));

    auto* btn = new QPushButton(QStringLiteral("\u00D7"), pill);
    btn->setFixedSize(16, 16);
    btn->setCursor(Qt::PointingHandCursor);
    btn->setFocusPolicy(Qt::NoFocus);
    btn->setStyleSheet(
        QStringLiteral("QPushButton { color: #71717a; border: none; background: transparent; "
                       "font-size: 13px; }"
                       "QPushButton:hover { color: #ef4444; }"));

    connect(btn, &QPushButton::clicked, this, [this, tag]() { removeTag(tag); });

    lay->addWidget(lbl);
    lay->addWidget(btn);
    return pill;
}