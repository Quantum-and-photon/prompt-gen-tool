#pragma once

// ============================================================
//  TextStatsBar.h — 实时文本统计栏 (S-08 修复)
//  显示：字符数 | 行数 | 词数 | 预估 Token 数
//  高度 28px，背景 Brand::Card，顶部 1px 边框 Brand::Border
// ============================================================

#include <QWidget>
#include <QString>

class QLabel;
class QTextEdit;
class QPlainTextEdit;

class TextStatsBar : public QWidget
{
    Q_OBJECT
public:
    explicit TextStatsBar(QWidget* parent = nullptr);

    // 设置文本并更新统计
    void setText(const QString& text);

    // 连接到 QTextEdit 的 textChanged 信号
    void connectToTextEdit(QTextEdit* editor);
    // 连接到 QPlainTextEdit 的 textChanged 信号
    void connectToQPlainTextEdit(QPlainTextEdit* editor);

private:
    void setupUi();
    void applyStyle();
    void refresh(const QString& text);
    // 预估 Token 数：英文按 字符/4，含中文按 字符/1.5
    int estimateTokens(const QString& text) const;
    // 是否包含 CJK 字符
    bool containsCjk(const QString& text) const;

    QLabel* m_summaryLabel;
};