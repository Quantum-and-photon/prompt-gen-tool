#include "widgets/TextStatsBar.h"
#include "core/BrandTokens.h"

#include <QLabel>
#include <QHBoxLayout>
#include <QTextEdit>
#include <QPlainTextEdit>
#include <QRegularExpression>

TextStatsBar::TextStatsBar(QWidget* parent)
    : QWidget(parent)
    , m_summaryLabel(new QLabel(this))
{
    setupUi();
    applyStyle();
    setText(QString());
}

void TextStatsBar::setupUi()
{
    setFixedHeight(28);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(12, 0, 12, 0);
    layout->setSpacing(0);

    // 等宽字体
    QFont mono(Brand::FontMono);
    mono.setPixelSize(12);
    m_summaryLabel->setFont(mono);
    m_summaryLabel->setTextFormat(Qt::RichText);

    layout->addWidget(m_summaryLabel);
    layout->addStretch(1);
}

void TextStatsBar::applyStyle()
{
    // 背景 Card，顶部 1px 边框 Border
    setStyleSheet(
        QStringLiteral("TextStatsBar{background:%1;border-top:1px solid %2;}")
            .arg(Brand::Card, Brand::Border));
}

void TextStatsBar::setText(const QString& text)
{
    refresh(text);
}

void TextStatsBar::refresh(const QString& text)
{
    const int chars = text.length();
    const int lines = text.isEmpty() ? 0 : text.count(QChar('\n')) + 1;

    // 词数：按空白拆分
    int words = 0;
    if (!text.isEmpty()) {
        const auto parts = text.split(
            QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        words = parts.size();
    }

    const int tokens = estimateTokens(text);

    // 格式：字符: 1234 | 行: 56 | 词: 789 | ~Token: 312
    // 文字 MutedForeground，数字 PrimaryLight 高亮
    m_summaryLabel->setText(
        QStringLiteral(
            "<span style='color:%1'>字符:</span> "
            "<span style='color:%2; font-weight:600;'>%3</span>"
            "<span style='color:%1'> | 行:</span> "
            "<span style='color:%2; font-weight:600;'>%4</span>"
            "<span style='color:%1'> | 词:</span> "
            "<span style='color:%2; font-weight:600;'>%5</span>"
            "<span style='color:%1'> | ~Token:</span> "
            "<span style='color:%2; font-weight:600;'>%6</span>")
            .arg(Brand::MutedForeground, Brand::PrimaryLight)
            .arg(chars).arg(lines).arg(words).arg(tokens));
}

int TextStatsBar::estimateTokens(const QString& text) const
{
    if (text.isEmpty()) return 0;
    const int chars = text.length();
    // 含 CJK 字符按 1.5 估算，纯英文按 4 估算
    const double divisor = containsCjk(text) ? 1.5 : 4.0;
    return qRound(chars / divisor);
}

bool TextStatsBar::containsCjk(const QString& text) const
{
    for (const QChar& ch : text) {
        const ushort ucs = ch.unicode();
        // CJK 统一表意文字 / 扩展A / 平假名 / 片假名
        if ((ucs >= 0x4E00 && ucs <= 0x9FFF) ||
            (ucs >= 0x3400 && ucs <= 0x4DBF) ||
            (ucs >= 0x3040 && ucs <= 0x30FF)) {
            return true;
        }
    }
    return false;
}

void TextStatsBar::connectToTextEdit(QTextEdit* editor)
{
    if (!editor) return;
    connect(editor, &QTextEdit::textChanged, this,
            [this, editor]() { refresh(editor->toPlainText()); });
    refresh(editor->toPlainText());
}

void TextStatsBar::connectToQPlainTextEdit(QPlainTextEdit* editor)
{
    if (!editor) return;
    connect(editor, &QPlainTextEdit::textChanged, this,
            [this, editor]() { refresh(editor->toPlainText()); });
    refresh(editor->toPlainText());
}