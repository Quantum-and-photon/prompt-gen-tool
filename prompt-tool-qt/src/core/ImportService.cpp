// ============================================================
//  ImportService.cpp — 数据导入服务实现 (C-03)
//  JSON / CSV / Markdown 解析 + 数据库写入 + 进度信号
// ============================================================

#include "ImportService.h"
#include "DatabaseManager.h"

#include <QFile>
#include <QTextStream>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonParseError>
#include <QUuid>
#include <QDateTime>
#include <QSqlDatabase>
#include <QRegularExpression>
#include <QDebug>

// ============================================================
//  单例
// ============================================================

ImportService& ImportService::instance()
{
    static ImportService s;
    return s;
}

ImportService::ImportService()
    : QObject()
{
}

// ============================================================
//  内部辅助：CSV 字段解析
// ============================================================

static QStringList parseCsvFields(const QString& line)
{
    QStringList fields;
    QString current;
    bool inQuotes = false;

    for (int i = 0; i < line.size(); ++i) {
        QChar ch = line[i];

        if (inQuotes) {
            if (ch == '"') {
                // 双引号转义
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    current += '"';
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                current += ch;
            }
        } else {
            if (ch == '"') {
                inQuotes = true;
            } else if (ch == ',') {
                fields.append(current);
                current.clear();
            } else {
                current += ch;
            }
        }
    }
    fields.append(current);
    return fields;
}

// ============================================================
//  批量导入（事务 + 信号 + 去重）
// ============================================================

int ImportService::importBatch(QList<Prompt> prompts)
{
    m_lastResult = ImportResult();
    m_lastResult.total = prompts.size();

    emit importStarted(m_lastResult.total);

    // 尝试使用数据库事务（DatabaseManager 未暴露事务方法，
    // 但可通过 QSqlDatabase 连接名 "promptool" 使用 Qt 事务）
    QSqlDatabase db = QSqlDatabase::database("promptool");
    bool useTransaction = db.isValid() && db.isOpen();
    if (useTransaction)
        db.transaction();

    int imported = 0;
    int current = 0;

    for (Prompt& p : prompts) {
        // 校验标题
        if (p.title.isEmpty()) {
            m_lastResult.failed++;
            m_lastResult.errors << QString("Item %1 has empty title, skipped").arg(current + 1);
            current++;
            emit importProgress(current, m_lastResult.total);
            continue;
        }

        // 去重检查
        if (promptExists(p.title, p.content)) {
            m_lastResult.skipped++;
            current++;
            emit importProgress(current, m_lastResult.total);
            continue;
        }

        // 分配新 UUID 和时间戳
        p.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        p.createdAt = QDateTime::currentDateTime();
        p.updatedAt = p.createdAt;

        // 写入数据库
        if (DatabaseManager::instance().insertPrompt(p)) {
            imported++;
            m_lastResult.imported++;
        } else {
            m_lastResult.failed++;
            m_lastResult.errors << QString("Failed to insert prompt: %1").arg(p.title);
        }

        current++;
        emit importProgress(current, m_lastResult.total);
    }

    // 提交事务（无论是否有个别失败，已成功的都保留）
    if (useTransaction)
        db.commit();

    emit importCompleted(m_lastResult);

    qDebug() << "[Import] Batch complete: total=" << m_lastResult.total
             << "imported=" << m_lastResult.imported
             << "skipped=" << m_lastResult.skipped
             << "failed=" << m_lastResult.failed;

    return imported;
}

// ============================================================
//  公共方法
// ============================================================

bool ImportService::importFromFile(const QString& filePath, QString& errorMessage)
{
    QFileInfo fi(filePath);
    QString ext = fi.suffix().toLower();

    int count = -1;

    if (ext == "json") {
        count = importFromJson(filePath, errorMessage);
    } else if (ext == "csv") {
        count = importFromCsv(filePath, errorMessage);
    } else if (ext == "md" || ext == "markdown") {
        count = importFromMarkdown(filePath, errorMessage);
    } else {
        errorMessage = QString("Unsupported file format: .%1 (supported: .json, .csv, .md)").arg(ext);
        return false;
    }

    return count >= 0;
}

int ImportService::importFromJson(const QString& filePath, QString& errorMessage)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        errorMessage = "Cannot open file: " + file.errorString();
        m_lastResult = ImportResult();
        m_lastResult.failed = 1;
        m_lastResult.errors << errorMessage;
        return -1;
    }

    QByteArray data = file.readAll();
    file.close();

    return importFromJsonString(QString::fromUtf8(data), errorMessage);
}

int ImportService::importFromJsonString(const QString& jsonString, QString& errorMessage)
{
    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(jsonString.toUtf8(), &parseError);

    if (parseError.error != QJsonParseError::NoError) {
        errorMessage = "JSON parse error: " + parseError.errorString();
        m_lastResult = ImportResult();
        m_lastResult.failed = 1;
        m_lastResult.errors << errorMessage;
        return -1;
    }

    QList<Prompt> prompts;

    if (doc.isArray()) {
        QJsonArray arr = doc.array();
        for (const QJsonValue& val : arr) {
            if (val.isObject())
                prompts.append(parseJsonToPrompt(val.toObject()));
        }
    } else if (doc.isObject()) {
        // 兼容单个对象
        prompts.append(parseJsonToPrompt(doc.object()));
    } else {
        errorMessage = "Expected a JSON array of prompt objects";
        m_lastResult = ImportResult();
        m_lastResult.failed = 1;
        m_lastResult.errors << errorMessage;
        return -1;
    }

    return importBatch(prompts);
}

int ImportService::importFromCsv(const QString& filePath, QString& errorMessage)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        errorMessage = "Cannot open file: " + file.errorString();
        m_lastResult = ImportResult();
        m_lastResult.failed = 1;
        m_lastResult.errors << errorMessage;
        return -1;
    }

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);

    // 读取表头
    QString headerLine = stream.readLine();
    if (headerLine.isEmpty()) {
        errorMessage = "CSV file is empty or has no header";
        file.close();
        m_lastResult = ImportResult();
        m_lastResult.failed = 1;
        m_lastResult.errors << errorMessage;
        return -1;
    }

    m_csvHeaders = parseCsvFields(headerLine);

    // 读取数据行并解析
    QList<Prompt> prompts;
    while (!stream.atEnd()) {
        QString line = stream.readLine();
        if (line.trimmed().isEmpty())
            continue;
        prompts.append(parseCsvRow(line));
    }
    file.close();

    if (prompts.isEmpty()) {
        errorMessage = "CSV file has no data rows";
        m_lastResult = ImportResult();
        m_lastResult.total = 0;
        emit importStarted(0);
        emit importCompleted(m_lastResult);
        return 0;
    }

    return importBatch(prompts);
}

int ImportService::importFromMarkdown(const QString& filePath, QString& errorMessage)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        errorMessage = "Cannot open file: " + file.errorString();
        m_lastResult = ImportResult();
        m_lastResult.failed = 1;
        m_lastResult.errors << errorMessage;
        return -1;
    }

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    QString content = stream.readAll();
    file.close();

    // 按 --- 分隔符拆分（行内只有 --- 的视为分隔符）
    QStringList sections;
    QString currentSection;
    QStringList lines = content.split('\n');

    for (const QString& line : lines) {
        if (line.trimmed() == "---") {
            if (!currentSection.trimmed().isEmpty()) {
                sections.append(currentSection);
                currentSection.clear();
            }
        } else {
            currentSection += line + "\n";
        }
    }
    if (!currentSection.trimmed().isEmpty())
        sections.append(currentSection);

    // 解析每个区块
    QList<Prompt> prompts;
    for (const QString& section : sections)
        prompts.append(parseMarkdownSection(section));

    if (prompts.isEmpty()) {
        errorMessage = "Markdown file has no valid prompt sections";
        m_lastResult = ImportResult();
        m_lastResult.total = 0;
        emit importStarted(0);
        emit importCompleted(m_lastResult);
        return 0;
    }

    return importBatch(prompts);
}

bool ImportService::exportAllToJson(const QString& filePath)
{
    QList<Prompt> prompts = DatabaseManager::instance().allPrompts();

    QJsonArray arr;
    for (const Prompt& p : prompts)
        arr.append(p.toJson());

    QJsonDocument doc(arr);

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qDebug() << "[Import] Failed to open file for export:" << filePath << file.errorString();
        return false;
    }

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream << doc.toJson(QJsonDocument::Indented);
    stream.flush();
    file.close();

    qDebug() << "[Import] Exported" << prompts.size() << "prompts to" << filePath;
    return true;
}

// ============================================================
//  解析方法
// ============================================================

Prompt ImportService::parseJsonToPrompt(const QJsonObject& obj)
{
    // 复用 Prompt::fromJson，保留所有字段
    Prompt p = Prompt::fromJson(obj);
    return p;
}

Prompt ImportService::parseCsvRow(const QString& line)
{
    QStringList fields = parseCsvFields(line);

    Prompt p;

    // 默认列顺序: title(0), description(1), content(2), category(3), tags(4)
    int titleIdx = 0;
    int descIdx = 1;
    int contentIdx = 2;
    int catIdx = 3;
    int tagsIdx = 4;

    // 根据表头映射列索引
    if (!m_csvHeaders.isEmpty()) {
        for (int i = 0; i < m_csvHeaders.size(); ++i) {
            QString h = m_csvHeaders[i].trimmed().toLower();
            if (h == "title")
                titleIdx = i;
            else if (h == "description")
                descIdx = i;
            else if (h == "content")
                contentIdx = i;
            else if (h == "category")
                catIdx = i;
            else if (h == "tags")
                tagsIdx = i;
        }
    }

    p.title = fields.value(titleIdx).trimmed();
    p.description = fields.value(descIdx).trimmed();
    p.content = fields.value(contentIdx);
    p.categoryId = fields.value(catIdx).trimmed();

    QString tagsStr = fields.value(tagsIdx);
    if (!tagsStr.isEmpty()) {
        p.tags = tagsStr.split(';', Qt::SkipEmptyParts);
        for (QString& t : p.tags)
            t = t.trimmed();
    }

    return p;
}

Prompt ImportService::parseMarkdownSection(const QString& section)
{
    Prompt p;
    QStringList lines = section.split('\n');

    bool titleFound = false;
    bool descFound = false;
    bool inCodeBlock = false;
    bool contentStarted = false;
    QStringList contentLines;

    for (const QString& rawLine : lines) {
        QString trimmed = rawLine.trimmed();

        // 代码块围栏
        if (trimmed.startsWith("```")) {
            inCodeBlock = !inCodeBlock;
            contentStarted = true;
            continue; // 不将 ``` 纳入内容
        }

        // 代码块内的行原样保留
        if (inCodeBlock) {
            contentLines.append(rawLine);
            continue;
        }

        // 标题：# Title
        if (!titleFound && trimmed.startsWith("# ")) {
            p.title = trimmed.mid(2).trimmed();
            titleFound = true;
            continue;
        }

        // 描述：> Description
        if (!descFound && trimmed.startsWith("> ")) {
            p.description = trimmed.mid(2).trimmed();
            descFound = true;
            continue;
        }

        // 标签：**Tags:** tag1, tag2
        if (trimmed.startsWith("**Tags:**", Qt::CaseInsensitive)) {
            // "**Tags:**" 为 9 个字符
            QString tagsStr = trimmed.mid(9).trimmed();
            p.tags = tagsStr.split(',', Qt::SkipEmptyParts);
            for (QString& t : p.tags)
                t = t.trimmed();
            continue;
        }

        // 内容（跳过内容前的空行，保留内容中的空行）
        if (!trimmed.isEmpty()) {
            contentStarted = true;
            contentLines.append(rawLine);
        } else if (contentStarted) {
            contentLines.append(rawLine);
        }
    }

    // 去除尾部空行
    while (!contentLines.isEmpty() && contentLines.last().trimmed().isEmpty())
        contentLines.removeLast();

    p.content = contentLines.join('\n');

    return p;
}

bool ImportService::promptExists(const QString& title, const QString& content)
{
    Q_UNUSED(content)

    // 按标题精确匹配（不区分大小写）
    QList<Prompt> existing = DatabaseManager::instance().allPrompts();
    for (const Prompt& p : existing) {
        if (p.title.compare(title, Qt::CaseInsensitive) == 0)
            return true;
    }
    return false;
}
