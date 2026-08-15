#pragma once

// ============================================================
//  PdfExporter.h — PDF 导出器
//  单例：使用 QPrinter + QTextDocument 将提示词与生成记录
//  导出为 PDF，白底黑字适合打印，标题使用品牌主色。
// ============================================================

#include <QObject>
#include <QString>
#include <QList>
#include "DataModels.h"

class PdfExporter : public QObject
{
    Q_OBJECT
public:
    static PdfExporter& instance();

    // 导出单个提示词为 PDF
    bool exportPrompt(const Prompt& p, const QString& filePath);

    // 导出多个提示词为 PDF
    bool exportPrompts(const QList<Prompt>& prompts, const QString& filePath);

    // 导出生成记录为 PDF
    bool exportGenerationRecord(const GenerationRecord& record, const QString& filePath);

    // 最近一次错误信息
    QString lastError() const;

private:
    PdfExporter();
    PdfExporter(const PdfExporter&) = delete;
    PdfExporter& operator=(const PdfExporter&) = delete;

    QString m_lastError;

    void setError(const QString& msg);
    QString escapeHtml(const QString& text) const;
    QString typeString(PromptType type) const;
    QString statusString(PromptStatus status) const;
    QString promptDetailHtml(const Prompt& p) const;
    QString promptToHtml(const Prompt& p) const;
    QString recordToHtml(const GenerationRecord& r) const;
    bool writePdf(const QString& html, const QString& filePath);
};