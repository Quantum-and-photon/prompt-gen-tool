#pragma once

// ============================================================
//  ExportService.h — 多格式导出引擎
//  单例：支持 JSON / Markdown / TXT / HTML 导出
//  支持单条/批量导出、历史导出、安全报告导出
// ============================================================

#include <QObject>
#include <QString>
#include <QList>
#include "DataModels.h"

class ExportService : public QObject
{
    Q_OBJECT
public:
    static ExportService& instance();

    // 导出单条提示词到文件 (format: json/markdown/txt/html)
    bool exportToFile(const Prompt& p, const QString& filePath, const QString& format);

    // 批量导出到目录
    bool exportBatch(const QList<Prompt>& prompts, const QString& dirPath, const QString& format);

    // 导出生成历史
    bool exportHistory(const QList<GenerationRecord>& records, const QString& filePath, const QString& format);

    // 导出安全报告 (Markdown 格式)
    bool exportReport(const SecurityReport& report, const QString& filePath);

    // 格式化方法
    QString promptToJson(const Prompt& p);
    QString promptToMarkdown(const Prompt& p);
    QString promptToText(const Prompt& p);
    QString promptToHtml(const Prompt& p);

signals:
    void exportCompleted(const QString& filePath, bool success);

private:
    ExportService();
    ExportService(const ExportService&) = delete;
    ExportService& operator=(const ExportService&) = delete;

    QString escapeHtml(const QString& text);
    QString typeString(PromptType type);
    QString statusString(PromptStatus status);
    QString levelString(SecurityLevel level);

    bool writeFile(const QString& filePath, const QString& content);
    QString historyToJson(const QList<GenerationRecord>& records);
    QString historyToMarkdown(const QList<GenerationRecord>& records);
    QString historyToText(const QList<GenerationRecord>& records);

    QString sanitizeFileName(const QString& name);
};
