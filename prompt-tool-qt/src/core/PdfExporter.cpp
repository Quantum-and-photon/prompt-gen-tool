#include "PdfExporter.h"
#include "BrandTokens.h"

#include <QPrinter>
#include <QTextDocument>
#include <QFont>
#include <QPageSize>
#include <QPageLayout>
#include <QMarginsF>
#include <QDateTime>
#include <QDebug>

// ============================================================
//  PdfExporter.cpp — PDF 导出器实现
// ============================================================

PdfExporter& PdfExporter::instance()
{
    static PdfExporter s_instance;
    return s_instance;
}

PdfExporter::PdfExporter()
    : QObject()
{
}

bool PdfExporter::exportPrompt(const Prompt& p, const QString& filePath)
{
    if (filePath.isEmpty()) {
        setError(QStringLiteral("导出路径不能为空"));
        return false;
    }

    QString html;
    html += QStringLiteral("<html><head><style>");
    html += QStringLiteral("body{font-family:'Microsoft YaHei UI','Segoe UI',sans-serif;color:#1a1a1a;}");
    html += QStringLiteral("h1{color:") + Brand::Primary + QStringLiteral(";font-size:22pt;border-bottom:2px solid #e0e0e0;padding-bottom:6px;}");
    html += QStringLiteral("pre{font-family:'JetBrains Mono','Consolas',monospace;font-size:10pt;background:#f5f5f7;padding:12px;border-radius:6px;white-space:pre-wrap;word-wrap:break-word;}");
    html += QStringLiteral(".meta{color:#666;font-size:9pt;}");
    html += QStringLiteral("</style></head><body>");

    html += QStringLiteral("<h1>") + escapeHtml(p.title) + QStringLiteral("</h1>");
    html += promptDetailHtml(p);
    html += QStringLiteral("</body></html>");

    return writePdf(html, filePath);
}

bool PdfExporter::exportPrompts(const QList<Prompt>& prompts, const QString& filePath)
{
    if (filePath.isEmpty()) {
        setError(QStringLiteral("导出路径不能为空"));
        return false;
    }

    QString html;
    html += QStringLiteral("<html><head><style>");
    html += QStringLiteral("body{font-family:'Microsoft YaHei UI','Segoe UI',sans-serif;color:#1a1a1a;}");
    html += QStringLiteral("h1{color:") + Brand::Primary + QStringLiteral(";font-size:22pt;border-bottom:2px solid #e0e0e0;padding-bottom:6px;}");
    html += QStringLiteral("h2{color:") + Brand::PrimaryDark + QStringLiteral(";font-size:14pt;margin-top:24px;}");
    html += QStringLiteral("pre{font-family:'JetBrains Mono','Consolas',monospace;font-size:10pt;background:#f5f5f7;padding:12px;border-radius:6px;white-space:pre-wrap;word-wrap:break-word;}");
    html += QStringLiteral(".meta{color:#666;font-size:9pt;}");
    html += QStringLiteral("</style></head><body>");

    html += QStringLiteral("<h1>提示词合集导出</h1>");
    html += QStringLiteral("<p class=\"meta\">共 %1 条提示词 · 导出时间：%2</p>")
                .arg(prompts.size())
                .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));

    for (const auto& p : prompts) {
        html += promptToHtml(p);
        html += QStringLiteral("<hr style=\"border:none;border-top:1px dashed #ccc;margin:24px 0;\"/>");
    }

    html += QStringLiteral("</body></html>");

    return writePdf(html, filePath);
}

bool PdfExporter::exportGenerationRecord(const GenerationRecord& record, const QString& filePath)
{
    if (filePath.isEmpty()) {
        setError(QStringLiteral("导出路径不能为空"));
        return false;
    }

    const QString html = recordToHtml(record);
    return writePdf(html, filePath);
}

QString PdfExporter::lastError() const
{
    return m_lastError;
}

// ---- 私有方法 ----

void PdfExporter::setError(const QString& msg)
{
    m_lastError = msg;
    qWarning() << "[PdfExport]" << msg;
}

QString PdfExporter::escapeHtml(const QString& text) const
{
    QString s = text;
    s.replace(QStringLiteral("&"), QStringLiteral("&amp;"));
    s.replace(QStringLiteral("<"), QStringLiteral("&lt;"));
    s.replace(QStringLiteral(">"), QStringLiteral("&gt;"));
    s.replace(QStringLiteral("\""), QStringLiteral("&quot;"));
    s.replace(QStringLiteral("\n"), QStringLiteral("<br/>"));
    return s;
}

QString PdfExporter::typeString(PromptType type) const
{
    switch (type) {
    case PromptType::Text:     return QStringLiteral("文本");
    case PromptType::Image:    return QStringLiteral("图像");
    case PromptType::Video:    return QStringLiteral("视频");
    case PromptType::Audio:    return QStringLiteral("音频");
    case PromptType::Software: return QStringLiteral("软件");
    }
    return QStringLiteral("未知");
}

QString PdfExporter::statusString(PromptStatus status) const
{
    switch (status) {
    case PromptStatus::Draft:    return QStringLiteral("草稿");
    case PromptStatus::Active:   return QStringLiteral("活跃");
    case PromptStatus::Archived: return QStringLiteral("已归档");
    case PromptStatus::Pending:  return QStringLiteral("待处理");
    }
    return QStringLiteral("未知");
}

QString PdfExporter::promptDetailHtml(const Prompt& p) const
{
    QString html;

    // 元信息
    html += QStringLiteral("<p class=\"meta\">");
    html += QStringLiteral("类型：") + typeString(p.type);
    html += QStringLiteral(" · 状态：") + statusString(p.status);
    html += QStringLiteral(" · 版本：v%1").arg(p.version);
    html += QStringLiteral(" · 使用次数：%1").arg(p.usageCount);
    if (!p.tags.isEmpty()) {
        html += QStringLiteral(" · 标签：") + p.tags.join(QStringLiteral(", "));
    }
    html += QStringLiteral("</p>");

    // 描述
    if (!p.description.isEmpty()) {
        html += QStringLiteral("<p><strong>描述：</strong>") + escapeHtml(p.description) + QStringLiteral("</p>");
    }

    // 正文（等宽字体）
    html += QStringLiteral("<pre>") + escapeHtml(p.content) + QStringLiteral("</pre>");

    // 时间信息
    html += QStringLiteral("<p class=\"meta\">创建时间：") + p.createdAt.toString(QStringLiteral("yyyy-MM-dd HH:mm"));
    html += QStringLiteral(" · 更新时间：") + p.updatedAt.toString(QStringLiteral("yyyy-MM-dd HH:mm")) + QStringLiteral("</p>");

    return html;
}

QString PdfExporter::promptToHtml(const Prompt& p) const
{
    // 批量导出时用 h2 作为每条提示词的标题
    return QStringLiteral("<h2>") + escapeHtml(p.title) + QStringLiteral("</h2>") + promptDetailHtml(p);
}

QString PdfExporter::recordToHtml(const GenerationRecord& r) const
{
    QString html;
    html += QStringLiteral("<html><head><style>");
    html += QStringLiteral("body{font-family:'Microsoft YaHei UI','Segoe UI',sans-serif;color:#1a1a1a;}");
    html += QStringLiteral("h1{color:") + Brand::Primary + QStringLiteral(";font-size:22pt;border-bottom:2px solid #e0e0e0;padding-bottom:6px;}");
    html += QStringLiteral("h2{color:") + Brand::PrimaryDark + QStringLiteral(";font-size:13pt;margin-top:20px;}");
    html += QStringLiteral("pre{font-family:'JetBrains Mono','Consolas',monospace;font-size:10pt;background:#f5f5f7;padding:12px;border-radius:6px;white-space:pre-wrap;word-wrap:break-word;}");
    html += QStringLiteral(".meta{color:#666;font-size:9pt;}");
    html += QStringLiteral("</style></head><body>");

    html += QStringLiteral("<h1>生成记录导出</h1>");
    html += QStringLiteral("<p class=\"meta\">记录 ID：") + escapeHtml(r.id) + QStringLiteral(" · 模型：") + escapeHtml(r.modelId) + QStringLiteral("</p>");

    html += QStringLiteral("<h2>系统提示词</h2>");
    html += QStringLiteral("<pre>") + escapeHtml(r.systemPrompt) + QStringLiteral("</pre>");

    html += QStringLiteral("<h2>用户输入</h2>");
    html += QStringLiteral("<pre>") + escapeHtml(r.userInput) + QStringLiteral("</pre>");

    html += QStringLiteral("<h2>输出结果</h2>");
    html += QStringLiteral("<pre>") + escapeHtml(r.output) + QStringLiteral("</pre>");

    html += QStringLiteral("<p class=\"meta\">状态：") + r.statusString();
    html += QStringLiteral(" · 输入 Token：%1").arg(r.inputTokens);
    html += QStringLiteral(" · 输出 Token：%1").arg(r.outputTokens);
    html += QStringLiteral(" · 费用：$%1").arg(r.cost, 0, 'f', 4);
    html += QStringLiteral(" · 耗时：%1 ms").arg(r.durationMs);
    html += QStringLiteral(" · 时间：") + r.createdAt.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    html += QStringLiteral("</p>");

    if (!r.errorMessage.isEmpty()) {
        html += QStringLiteral("<p style=\"color:#ef4444;\"><strong>错误信息：</strong>") + escapeHtml(r.errorMessage) + QStringLiteral("</p>");
    }

    html += QStringLiteral("</body></html>");
    return html;
}

bool PdfExporter::writePdf(const QString& html, const QString& filePath)
{
    QPrinter printer(QPrinter::PrinterMode::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(filePath);
    printer.setPageSize(QPageSize(QPageSize::A4));
    printer.setPageMargins(QMarginsF(20, 20, 20, 20), QPageLayout::Millimeter);

    QTextDocument doc;
    doc.setHtml(html);
    doc.setDefaultFont(QFont(QStringLiteral("Microsoft YaHei UI"), 10));
    doc.print(&printer);

    qDebug() << "[PdfExport] PDF 已导出 ->" << filePath;
    return true;
}