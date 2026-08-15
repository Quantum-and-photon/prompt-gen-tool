#pragma once

// ============================================================
//  DiffEngine.h — 文本差异比较引擎
//  基于 LCS（最长公共子序列）算法实现行级 diff
//  支持: diff / toHtml / toPlainText / similarity
// ============================================================

#include <QString>
#include <QList>
#include <QStringList>
#include <QHash>

// 单行差异信息
struct DiffLine
{
    enum Type { Context, Added, Removed };
    Type type = Context;
    QString text;
    int oldLineNumber = -1;   // 旧文件行号（从 1 开始，Context/Removed 有值）
    int newLineNumber = -1;   // 新文件行号（从 1 开始，Context/Added 有值）
};

// 差异比较结果
struct DiffResult
{
    QList<DiffLine> lines;
    int addedCount = 0;
    int removedCount = 0;
    double similarity = 0.0;  // 相似度百分比 0-100
};

// 文本差异比较引擎（纯静态工具类）
class DiffEngine
{
public:
    // 比较两段文本，返回行级 diff 结果
    static DiffResult diff(const QString& oldText, const QString& newText);

    // 将 diff 结果转为 HTML（暗色主题：绿色背景=新增，红色背景=删除，灰色=上下文）
    static QString toHtml(const DiffResult& result);

    // 将 diff 结果转为纯文本（+/- 前缀）
    static QString toPlainText(const DiffResult& result);

    // 计算两段文本的相似度百分比（0-100）
    static double similarity(const QString& oldText, const QString& newText);

private:
    // LCS 回溯，生成 diff 行列表
    static QList<DiffLine> buildDiff(const QStringList& oldLines, const QStringList& newLines);

    // HTML 转义
    static QString escapeHtml(const QString& text);
};