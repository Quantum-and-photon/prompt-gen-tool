#include "ExportService.h"

#include <QFile>
#include <QTextStream>
#include <QDir>
#include <QJsonDocument>
#include <QJsonArray>
#include <QDebug>

// ============================================================
//  ExportService.cpp — 多格式导出引擎实现
// ============================================================

ExportService& ExportService::instance()
{
    static ExportService s_instance;
    return s_instance;
}

ExportService::ExportService()
    : QObject()
{
}

// ---- 公共方法 ----

bool ExportService::exportToFile(const Prompt& p, const QString& filePath, const QString& format)
{
    QString content;
    QString fmt = format.toLower();

    if (fmt == "json")
        content = promptToJson(p);
    else if (fmt == "markdown" || fmt == "md")
        content = promptToMarkdown(p);
    else if (fmt == "txt" || fmt == "text")
        content = promptToText(p);
    else if (fmt == "html")
        content = promptToHtml(p);
    else {
        qDebug() << "[Export] Unknown format:" << format;
        emit exportCompleted(filePath, false);
        return false;
    }

    bool ok = writeFile(filePath, content);
    emit exportCompleted(filePath, ok);
    return ok;
}

bool ExportService::exportBatch(const QList<Prompt>& prompts, const QString& dirPath, const QString& format)
{
    QDir dir(dirPath);
    if (!dir.exists()) {
        if (!dir.mkpath(dirPath)) {
            qDebug() << "[Export] Failed to create directory:" << dirPath;
            emit exportCompleted(dirPath, false);
            return false;
        }
    }

    bool allOk = true;
    QString ext;
    QString fmt = format.toLower();
    if (fmt == "json") ext = "json";
    else if (fmt == "markdown" || fmt == "md") { ext = "md"; fmt = "markdown"; }
    else if (fmt == "txt" || fmt == "text") ext = "txt";
    else if (fmt == "html") ext = "html";
    else ext = "txt";

    for (const Prompt& p : prompts) {
        QString fileName = sanitizeFileName(p.title);
        if (fileName.isEmpty())
            fileName = p.id;
        QString filePath = dir.absoluteFilePath(fileName + "." + ext);

        QString content;
        if (fmt == "json")
            content = promptToJson(p);
        else if (fmt == "markdown")
            content = promptToMarkdown(p);
        else if (fmt == "txt")
            content = promptToText(p);
        else if (fmt == "html")
            content = promptToHtml(p);

        if (!writeFile(filePath, content)) {
            allOk = false;
            qDebug() << "[Export] Failed to export:" << p.title << "to" << filePath;
        }
    }

    qDebug() << "[Export] Batch export:" << prompts.size() << "prompts, success:" << allOk;
    emit exportCompleted(dirPath, allOk);
    return allOk;
}

bool ExportService::exportHistory(const QList<GenerationRecord>& records, const QString& filePath, const QString& format)
{
    QString content;
    QString fmt = format.toLower();

    if (fmt == "json")
        content = historyToJson(records);
    else if (fmt == "markdown" || fmt == "md")
        content = historyToMarkdown(records);
    else
        content = historyToText(records);

    bool ok = writeFile(filePath, content);
    emit exportCompleted(filePath, ok);
    return ok;
}

bool ExportService::exportReport(const SecurityReport& report, const QString& filePath)
{
    QStringList md;
    md << "# Security Report";
    md << "";
    md << QString("- **Report ID:** %1").arg(report.id);
    md << QString("- **Prompt ID:** %1").arg(report.promptId.isEmpty() ? "N/A" : report.promptId);
    md << QString("- **Total Score:** %1 / 100").arg(report.totalScore);
    md << QString("- **Generated:** %1").arg(report.createdAt.toString(Qt::ISODate));
    md << "";
    md << "---";
    md << "";
    md << "## Checked Content";
    md << "";
    md << "```";
    md << report.content;
    md << "```";
    md << "";
    md << "---";
    md << "";
    md << "## Check Results";
    md << "";

    for (const SecurityCheckItem& item : report.items) {
        md << QString("### %1").arg(item.name);
        md << "";
        md << QString("- **Description:** %1").arg(item.description);
        md << QString("- **Level:** %1").arg(levelString(item.level));
        md << QString("- **Score:** %1 / 100").arg(item.score);
        md << QString("- **Passed:** %1").arg(item.passed ? "Yes" : "No");
        md << QString("- **Detail:** %1").arg(item.detail);
        md << QString("- **Suggestion:** %1").arg(item.suggestion);
        md << "";
    }

    bool ok = writeFile(filePath, md.join("\n"));
    emit exportCompleted(filePath, ok);
    return ok;
}

// ---- 格式化方法 ----

QString ExportService::promptToJson(const Prompt& p)
{
    QJsonDocument doc(p.toJson());
    return doc.toJson(QJsonDocument::Indented);
}

QString ExportService::promptToMarkdown(const Prompt& p)
{
    QStringList md;
    md << QString("# %1").arg(p.title);
    md << "";

    if (!p.description.isEmpty()) {
        md << QString("> %1").arg(p.description);
        md << "";
    }

    if (!p.tags.isEmpty()) {
        md << QString("**Tags:** %1").arg(p.tags.join(", "));
        md << "";
    }

    md << "---";
    md << "";
    md << "## Content";
    md << "";
    md << "```";
    md << p.content;
    md << "```";
    md << "";
    md << "---";
    md << "";
    md << "## Metadata";
    md << "";
    md << QString("- **ID:** `%1`").arg(p.id);
    md << QString("- **Type:** %1").arg(typeString(p.type));
    md << QString("- **Status:** %1").arg(statusString(p.status));
    md << QString("- **Model:** %1").arg(p.modelId.isEmpty() ? "N/A" : p.modelId);
    md << QString("- **Security Score:** %1").arg(p.securityScore < 0 ? "Not checked" : QString::number(p.securityScore));
    md << QString("- **Temperature:** %1").arg(p.temperature);
    md << QString("- **Max Tokens:** %1").arg(p.maxTokens);
    md << QString("- **Version:** %1").arg(p.version);
    md << QString("- **Usage Count:** %1").arg(p.usageCount);
    md << QString("- **Favorited:** %1").arg(p.favorited ? "Yes" : "No");
    md << QString("- **Created:** %1").arg(p.createdAt.toString(Qt::ISODate));
    md << QString("- **Updated:** %1").arg(p.updatedAt.toString(Qt::ISODate));

    return md.join("\n");
}

QString ExportService::promptToText(const Prompt& p)
{
    QStringList lines;
    lines << QString("Title: %1").arg(p.title);
    lines << QString("Description: %1").arg(p.description);

    if (!p.tags.isEmpty())
        lines << QString("Tags: %1").arg(p.tags.join(", "));

    lines << "";
    lines << "----------------------------------------";
    lines << "";
    lines << p.content;
    lines << "";
    lines << "----------------------------------------";
    lines << "";
    lines << QString("ID: %1").arg(p.id);
    lines << QString("Type: %1").arg(typeString(p.type));
    lines << QString("Status: %1").arg(statusString(p.status));
    lines << QString("Model: %1").arg(p.modelId.isEmpty() ? "N/A" : p.modelId);
    lines << QString("Security Score: %1").arg(p.securityScore < 0 ? "Not checked" : QString::number(p.securityScore));
    lines << QString("Temperature: %1").arg(p.temperature);
    lines << QString("Max Tokens: %1").arg(p.maxTokens);
    lines << QString("Version: %1").arg(p.version);
    lines << QString("Usage Count: %1").arg(p.usageCount);
    lines << QString("Favorited: %1").arg(p.favorited ? "Yes" : "No");
    lines << QString("Created: %1").arg(p.createdAt.toString(Qt::ISODate));
    lines << QString("Updated: %1").arg(p.updatedAt.toString(Qt::ISODate));

    return lines.join("\n");
}

QString ExportService::promptToHtml(const Prompt& p)
{
    QStringList html;

    html << "<!DOCTYPE html>";
    html << "<html lang=\"zh\">";
    html << "<head>";
    html << "<meta charset=\"UTF-8\">";
    html << "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">";
    html << QString("<title>%1</title>").arg(escapeHtml(p.title));
    html << "<style>";
    html << "  * { margin: 0; padding: 0; box-sizing: border-box; }";
    html << "  body {";
    html << "    background: #0a0a0f;";
    html << "    color: #e4e4e7;";
    html << "    font-family: 'Inter', 'Microsoft YaHei UI', 'Segoe UI', sans-serif;";
    html << "    max-width: 820px;";
    html << "    margin: 0 auto;";
    html << "    padding: 48px 24px;";
    html << "    line-height: 1.6;";
    html << "  }";
    html << "  h1 {";
    html << "    color: #818cf8;";
    html << "    font-size: 28px;";
    html << "    font-weight: 700;";
    html << "    padding-bottom: 12px;";
    html << "    border-bottom: 1px solid #27272a;";
    html << "    margin-bottom: 16px;";
    html << "  }";
    html << "  .description {";
    html << "    color: #71717a;";
    html << "    font-size: 15px;";
    html << "    margin-bottom: 20px;";
    html << "  }";
    html << "  .tags {";
    html << "    display: flex;";
    html << "    flex-wrap: wrap;";
    html << "    gap: 8px;";
    html << "    margin-bottom: 24px;";
    html << "  }";
    html << "  .tag {";
    html << "    background: #1a1a26;";
    html << "    border: 1px solid #27272a;";
    html << "    color: #a5b4fc;";
    html << "    padding: 4px 12px;";
    html << "    border-radius: 4px;";
    html << "    font-size: 13px;";
    html << "  }";
    html << "  .content-box {";
    html << "    background: #14141c;";
    html << "    border: 1px solid #27272a;";
    html << "    border-radius: 8px;";
    html << "    padding: 20px;";
    html << "    margin-bottom: 24px;";
    html << "    overflow-x: auto;";
    html << "  }";
    html << "  .content-box pre {";
    html << "    font-family: 'JetBrains Mono', 'Cascadia Code', 'Consolas', monospace;";
    html << "    font-size: 14px;";
    html << "    white-space: pre-wrap;";
    html << "    word-wrap: break-word;";
    html << "    color: #e4e4e7;";
    html << "  }";
    html << "  .meta {";
    html << "    background: #14141c;";
    html << "    border: 1px solid #27272a;";
    html << "    border-radius: 8px;";
    html << "    padding: 16px 20px;";
    html << "  }";
    html << "  .meta-item {";
    html << "    display: flex;";
    html << "    justify-content: space-between;";
    html << "    padding: 6px 0;";
    html << "    border-bottom: 1px solid #1a1a26;";
    html << "    font-size: 14px;";
    html << "  }";
    html << "  .meta-item:last-child { border-bottom: none; }";
    html << "  .meta-label { color: #71717a; }";
    html << "  .meta-value { color: #e4e4e7; font-family: 'JetBrains Mono', monospace; }";
    html << "  .section-title {";
    html << "    color: #a5b4fc;";
    html << "    font-size: 14px;";
    html << "    text-transform: uppercase;";
    html << "    letter-spacing: 0.05em;";
    html << "    margin-bottom: 12px;";
    html << "  }";
    html << "</style>";
    html << "</head>";
    html << "<body>";

    html << QString("<h1>%1</h1>").arg(escapeHtml(p.title));

    if (!p.description.isEmpty())
        html << QString("<p class=\"description\">%1</p>").arg(escapeHtml(p.description));

    if (!p.tags.isEmpty()) {
        html << "<div class=\"tags\">";
        for (const QString& tag : p.tags)
            html << QString("<span class=\"tag\">%1</span>").arg(escapeHtml(tag));
        html << "</div>";
    }

    html << "<div class=\"section-title\">Content</div>";
    html << "<div class=\"content-box\">";
    html << QString("<pre>%1</pre>").arg(escapeHtml(p.content));
    html << "</div>";

    html << "<div class=\"section-title\">Metadata</div>";
    html << "<div class=\"meta\">";

    auto metaItem = [&](const QString& label, const QString& value) {
        html << QString("<div class=\"meta-item\"><span class=\"meta-label\">%1</span><span class=\"meta-value\">%2</span></div>")
                .arg(label, value);
    };

    metaItem("ID", escapeHtml(p.id));
    metaItem("Type", typeString(p.type));
    metaItem("Status", statusString(p.status));
    metaItem("Model", escapeHtml(p.modelId.isEmpty() ? "N/A" : p.modelId));
    metaItem("Security Score", p.securityScore < 0 ? "Not checked" : QString::number(p.securityScore));
    metaItem("Temperature", QString::number(p.temperature));
    metaItem("Max Tokens", QString::number(p.maxTokens));
    metaItem("Version", QString::number(p.version));
    metaItem("Usage Count", QString::number(p.usageCount));
    metaItem("Favorited", p.favorited ? "Yes" : "No");
    metaItem("Created", p.createdAt.toString(Qt::ISODate));
    metaItem("Updated", p.updatedAt.toString(Qt::ISODate));

    html << "</div>";
    html << "</body>";
    html << "</html>";

    return html.join("\n");
}

// ---- 私有辅助 ----

QString ExportService::escapeHtml(const QString& text)
{
    QString r = text;
    r.replace("&", "&amp;");
    r.replace("<", "&lt;");
    r.replace(">", "&gt;");
    r.replace("\"", "&quot;");
    r.replace("'", "&#39;");
    return r;
}

QString ExportService::typeString(PromptType type)
{
    switch (type) {
    case PromptType::Text:     return "Text";
    case PromptType::Image:    return "Image";
    case PromptType::Video:    return "Video";
    case PromptType::Audio:    return "Audio";
    case PromptType::Software: return "Software";
    }
    return "Unknown";
}

QString ExportService::statusString(PromptStatus status)
{
    switch (status) {
    case PromptStatus::Draft:   return "Draft";
    case PromptStatus::Active:  return "Active";
    case PromptStatus::Archived: return "Archived";
    case PromptStatus::Pending: return "Pending";
    }
    return "Unknown";
}

QString ExportService::levelString(SecurityLevel level)
{
    switch (level) {
    case SecurityLevel::Safe:    return "Safe";
    case SecurityLevel::Warning: return "Warning";
    case SecurityLevel::Danger:  return "Danger";
    }
    return "Unknown";
}

bool ExportService::writeFile(const QString& filePath, const QString& content)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qDebug() << "[Export] Failed to open file for writing:" << filePath << file.errorString();
        return false;
    }
    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream << content;
    stream.flush();
    file.close();

    qDebug() << "[Export] Written to:" << filePath << "size:" << content.size();
    return true;
}

QString ExportService::historyToJson(const QList<GenerationRecord>& records)
{
    QJsonArray arr;
    for (const auto& r : records)
        arr.append(r.toJson());
    QJsonDocument doc(arr);
    return doc.toJson(QJsonDocument::Indented);
}

QString ExportService::historyToMarkdown(const QList<GenerationRecord>& records)
{
    QStringList md;
    md << "# Generation History";
    md << "";
    md << QString("Total records: %1").arg(records.size());
    md << "";
    md << "---";
    md << "";

    for (const GenerationRecord& r : records) {
        md << QString("## %1").arg(r.id.left(8));
        md << "";
        md << QString("- **Prompt ID:** %1").arg(r.promptId);
        md << QString("- **Model:** %1").arg(r.modelId);
        md << QString("- **Status:** %1").arg(r.statusString());
        md << QString("- **Input Tokens:** %1").arg(r.inputTokens);
        md << QString("- **Output Tokens:** %1").arg(r.outputTokens);
        md << QString("- **Duration:** %1 ms").arg(r.durationMs);
        md << QString("- **Created:** %1").arg(r.createdAt.toString(Qt::ISODate));
        if (!r.errorMessage.isEmpty())
            md << QString("- **Error:** %1").arg(r.errorMessage);
        md << "";
        if (!r.output.isEmpty()) {
            md << "### Output";
            md << "";
            md << "```";
            md << r.output;
            md << "```";
            md << "";
        }
        md << "---";
        md << "";
    }

    return md.join("\n");
}

QString ExportService::historyToText(const QList<GenerationRecord>& records)
{
    QStringList lines;
    lines << "Generation History";
    lines << QString("Total: %1").arg(records.size());
    lines << "";

    for (const GenerationRecord& r : records) {
        lines << "========================================";
        lines << QString("ID: %1").arg(r.id);
        lines << QString("Prompt ID: %1").arg(r.promptId);
        lines << QString("Model: %1").arg(r.modelId);
        lines << QString("Status: %1").arg(r.statusString());
        lines << QString("Input Tokens: %1").arg(r.inputTokens);
        lines << QString("Output Tokens: %1").arg(r.outputTokens);
        lines << QString("Duration: %1 ms").arg(r.durationMs);
        lines << QString("Created: %1").arg(r.createdAt.toString(Qt::ISODate));
        if (!r.errorMessage.isEmpty())
            lines << QString("Error: %1").arg(r.errorMessage);
        lines << "";
        if (!r.output.isEmpty()) {
            lines << "Output:";
            lines << r.output;
            lines << "";
        }
    }

    return lines.join("\n");
}

QString ExportService::sanitizeFileName(const QString& name)
{
    QString result = name;
    result.replace(QRegularExpression("[<>:\"/\\\\|?*]"), "_");
    result = result.trimmed();
    if (result.size() > 100)
        result = result.left(100);
    return result;
}
