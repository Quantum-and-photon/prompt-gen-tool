#pragma once

// ============================================================
//  ImportService.h — 数据导入服务 (C-03)
//  单例：支持 JSON / CSV / Markdown 导入，JSON 备份导出
// ============================================================

#include <QObject>
#include <QString>
#include <QList>
#include <QStringList>
#include "DataModels.h"

class QJsonObject;

class ImportService : public QObject
{
    Q_OBJECT
public:
    static ImportService& instance();

    // Import from file (auto-detect format by extension)
    bool importFromFile(const QString& filePath, QString& errorMessage);

    // Import from JSON file (array of prompt objects)
    int importFromJson(const QString& filePath, QString& errorMessage);

    // Import from CSV file (columns: title,description,content,category,tags)
    int importFromCsv(const QString& filePath, QString& errorMessage);

    // Import from Markdown file (each prompt separated by ---, title from # heading)
    int importFromMarkdown(const QString& filePath, QString& errorMessage);

    // Import from JSON string
    int importFromJsonString(const QString& jsonString, QString& errorMessage);

    // Export all prompts to JSON (for backup)
    bool exportAllToJson(const QString& filePath);

    struct ImportResult {
        int total = 0;
        int imported = 0;
        int skipped = 0;
        int failed = 0;
        QStringList errors;
    };

    ImportResult lastResult() const { return m_lastResult; }

signals:
    void importStarted(int estimatedCount);
    void importProgress(int current, int total);
    void importCompleted(const ImportResult& result);

private:
    ImportService();
    ImportService(const ImportService&) = delete;
    ImportService& operator=(const ImportService&) = delete;

    ImportResult m_lastResult;
    QStringList m_csvHeaders; // CSV 列头映射

    Prompt parseJsonToPrompt(const QJsonObject& obj);
    Prompt parseCsvRow(const QString& line);
    Prompt parseMarkdownSection(const QString& section);
    bool promptExists(const QString& title, const QString& content);

    // 批量导入已解析的提示词（含事务、信号、去重）
    int importBatch(QList<Prompt> prompts);
};
