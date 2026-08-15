// ============================================================
//  DiffEngine.cpp — 文本差异比较引擎实现
//  基于 LCS（最长公共子序列）算法
// ============================================================

#include "core/DiffEngine.h"

#include <QVector>
#include <QStringBuilder>

// ============================================================
//  公共接口
// ============================================================

DiffResult DiffEngine::diff(const QString& oldText, const QString& newText)
{
    DiffResult result;

    // 按行拆分（保留空行）
    QStringList oldLines = oldText.split('\n', Qt::KeepEmptyParts);
    QStringList newLines = newText.split('\n', Qt::KeepEmptyParts);

    // 如果末尾有换行符，split 会产生一个空字符串末尾元素，移除它以保持自然行数
    if (oldText.endsWith('\n') && !oldLines.isEmpty() && oldLines.last().isEmpty())
        oldLines.removeLast();
    if (newText.endsWith('\n') && !newLines.isEmpty() && newLines.last().isEmpty())
        newLines.removeLast();

    // 构建 diff 行
    result.lines = buildDiff(oldLines, newLines);

    // 统计新增/删除行数
    for (const auto& line : result.lines) {
        if (line.type == DiffLine::Added)
            ++result.addedCount;
        else if (line.type == DiffLine::Removed)
            ++result.removedCount;
    }

    // 计算相似度
    int totalOld = oldLines.size();
    int totalNew = newLines.size();
    int maxLines = qMax(totalOld, totalNew);
    if (maxLines == 0) {
        result.similarity = 100.0;
    } else {
        int changed = result.addedCount + result.removedCount;
        result.similarity = qBound(0.0,
            (1.0 - static_cast<double>(changed) / (2.0 * maxLines)) * 100.0, 100.0);
    }

    return result;
}

QString DiffEngine::toHtml(const DiffResult& result)
{
    // 暗色主题样式
    static const QString sAddedBg    = QStringLiteral("rgba(34,197,94,0.15)");
    static const QString sRemovedBg  = QStringLiteral("rgba(239,68,68,0.15)");
    static const QString sContextBg  = QStringLiteral("transparent");
    static const QString sAddedFg    = QStringLiteral("#86efac");
    static const QString sRemovedFg  = QStringLiteral("#fca5a5");
    static const QString sContextFg  = QStringLiteral("#a1a1aa");
    static const QString sLineNumFg  = QStringLiteral("#52525b");

    QString html;
    html.reserve(4096);

    html += QStringLiteral(
        "<div style=\"font-family: 'JetBrains Mono', 'Cascadia Code', Consolas, monospace; "
        "font-size: 13px; line-height: 1.6; background-color: #0a0a0f; "
        "border-radius: 8px; padding: 12px; overflow-x: auto;\">");

    // 统计摘要
    html += QStringLiteral("<div style=\"margin-bottom: 12px; padding-bottom: 8px; "
        "border-bottom: 1px solid #27272a; color: #71717a; font-size: 12px;\">");
    html += QStringLiteral("+%1 行新增 &nbsp; ").arg(result.addedCount);
    html += QStringLiteral("-%1 行删除 &nbsp; ").arg(result.removedCount);
    html += QStringLiteral("相似度: %1%").arg(QString::number(result.similarity, 'f', 1));
    html += QStringLiteral("</div>");

    for (const auto& line : result.lines) {
        QString bg, fg, prefix;

        switch (line.type) {
        case DiffLine::Added:
            bg = sAddedBg;
            fg = sAddedFg;
            prefix = QStringLiteral("+");
            break;
        case DiffLine::Removed:
            bg = sRemovedBg;
            fg = sRemovedFg;
            prefix = QStringLiteral("-");
            break;
        default:
            bg = sContextBg;
            fg = sContextFg;
            prefix = QStringLiteral(" ");
            break;
        }

        // 行号显示
        QString oldNum = line.oldLineNumber > 0
            ? QString::number(line.oldLineNumber) : QStringLiteral("&nbsp;");
        QString newNum = line.newLineNumber > 0
            ? QString::number(line.newLineNumber) : QStringLiteral("&nbsp;");

        html += QStringLiteral(
            "<div style=\"display: flex; background-color: %1; border-radius: 2px; "
            "padding: 1px 8px; white-space: pre-wrap; word-break: break-all;\">"
            "<span style=\"color: %2; min-width: 3em; text-align: right; "
            "padding-right: 8px; user-select: none;\">%3</span>"
            "<span style=\"color: %2; min-width: 3em; text-align: right; "
            "padding-right: 8px; user-select: none;\">%4</span>"
            "<span style=\"color: %5; flex: 1;\">%6%7</span>"
            "</div>")
            .arg(bg, sLineNumFg, oldNum, newNum, fg, prefix, escapeHtml(line.text));
    }

    html += QStringLiteral("</div>");
    return html;
}

QString DiffEngine::toPlainText(const DiffResult& result)
{
    QString text;
    text.reserve(2048);

    for (const auto& line : result.lines) {
        QChar prefix;
        switch (line.type) {
        case DiffLine::Added:    prefix = '+'; break;
        case DiffLine::Removed:  prefix = '-'; break;
        default:                 prefix = ' '; break;
        }
        text += prefix % line.text % '\n';
    }

    return text;
}

double DiffEngine::similarity(const QString& oldText, const QString& newText)
{
    return diff(oldText, newText).similarity;
}

// ============================================================
//  内部实现
// ============================================================

QList<DiffLine> DiffEngine::buildDiff(const QStringList& oldLines, const QStringList& newLines)
{
    const int m = oldLines.size();
    const int n = newLines.size();

    // LCS 动态规划表
    QVector<QVector<int>> dp(m + 1, QVector<int>(n + 1, 0));

    for (int i = 1; i <= m; ++i) {
        for (int j = 1; j <= n; ++j) {
            if (oldLines[i - 1] == newLines[j - 1]) {
                dp[i][j] = dp[i - 1][j - 1] + 1;
            } else {
                dp[i][j] = qMax(dp[i - 1][j], dp[i][j - 1]);
            }
        }
    }

    // 回溯：从 (m, n) 开始构建 diff
    QList<DiffLine> lines;

    int i = m, j = n;
    while (i > 0 || j > 0) {
        if (i > 0 && j > 0 && oldLines[i - 1] == newLines[j - 1]) {
            // 共同行（上下文）
            DiffLine line;
            line.type = DiffLine::Context;
            line.text = oldLines[i - 1];
            line.oldLineNumber = i;
            line.newLineNumber = j;
            lines.prepend(line);
            --i;
            --j;
        } else if (j > 0 && (i == 0 || dp[i][j - 1] >= dp[i - 1][j])) {
            // 新增行（只存在于 newLines）
            DiffLine line;
            line.type = DiffLine::Added;
            line.text = newLines[j - 1];
            line.newLineNumber = j;
            lines.prepend(line);
            --j;
        } else {
            // 删除行（只存在于 oldLines）
            DiffLine line;
            line.type = DiffLine::Removed;
            line.text = oldLines[i - 1];
            line.oldLineNumber = i;
            lines.prepend(line);
            --i;
        }
    }

    return lines;
}

QString DiffEngine::escapeHtml(const QString& text)
{
    QString escaped;
    escaped.reserve(text.size());
    for (const QChar& ch : text) {
        switch (ch.unicode()) {
        case '<':  escaped += QStringLiteral("&lt;");   break;
        case '>':  escaped += QStringLiteral("&gt;");   break;
        case '&':  escaped += QStringLiteral("&amp;");  break;
        case '"':  escaped += QStringLiteral("&quot;"); break;
        case ' ':  escaped += QStringLiteral("&nbsp;"); break;
        case '\t': escaped += QStringLiteral("&nbsp;&nbsp;&nbsp;&nbsp;"); break;
        default:   escaped += ch; break;
        }
    }
    return escaped;
}