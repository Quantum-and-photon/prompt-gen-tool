#pragma once

// ============================================================
//  DataModels.h — 核心数据模型定义
//  覆盖提示词全生命周期：创建/版本/安全/历史/收藏/标签
// ============================================================

#include <QString>
#include <QDateTime>
#include <QJsonObject>
#include <QJsonArray>
#include <QList>
#include <QUuid>
#include <QDebug>

// ---- 枚举 ----

enum class PromptType { Text = 0, Image = 1, Video = 2, Audio = 3, Software = 4 };
enum class PromptStatus { Draft = 0, Active = 1, Archived = 2, Pending = 3 };
enum class SecurityLevel { Safe = 0, Warning = 1, Danger = 2 };
enum class GenerationStatus { Pending = 0, Running = 1, Success = 2, Failed = 3, Cancelled = 4 };

// ---- 提示词 ----

struct Prompt
{
    QString id;
    QString title;
    QString content;           // 提示词正文
    QString description;
    QString categoryId;
    QString roleId;
    QString modelId;           // 默认使用的模型
    PromptType type = PromptType::Text;
    PromptStatus status = PromptStatus::Draft;
    int securityScore = -1;    // -1 = 未检测
    double temperature = 0.7;
    int maxTokens = 2048;
    int version = 1;
    int usageCount = 0;
    bool favorited = false;
    QStringList tags;
    QDateTime createdAt;
    QDateTime updatedAt;

    QString generateId() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }

    QJsonObject toJson() const
    {
        QJsonObject o;
        o["id"] = id;
        o["title"] = title;
        o["content"] = content;
        o["description"] = description;
        o["categoryId"] = categoryId;
        o["roleId"] = roleId;
        o["modelId"] = modelId;
        o["type"] = static_cast<int>(type);
        o["status"] = static_cast<int>(status);
        o["securityScore"] = securityScore;
        o["temperature"] = temperature;
        o["maxTokens"] = maxTokens;
        o["version"] = version;
        o["usageCount"] = usageCount;
        o["favorited"] = favorited;
        QJsonArray tagArr;
        for (const auto& t : tags) tagArr.append(t);
        o["tags"] = tagArr;
        o["createdAt"] = createdAt.toString(Qt::ISODate);
        o["updatedAt"] = updatedAt.toString(Qt::ISODate);
        return o;
    }

    static Prompt fromJson(const QJsonObject& o)
    {
        Prompt p;
        p.id = o["id"].toString();
        p.title = o["title"].toString();
        p.content = o["content"].toString();
        p.description = o["description"].toString();
        p.categoryId = o["categoryId"].toString();
        p.roleId = o["roleId"].toString();
        p.modelId = o["modelId"].toString();
        p.type = static_cast<PromptType>(o["type"].toInt(0));
        p.status = static_cast<PromptStatus>(o["status"].toInt(0));
        p.securityScore = o["securityScore"].toInt(-1);
        p.temperature = o["temperature"].toDouble(0.7);
        p.maxTokens = o["maxTokens"].toInt(2048);
        p.version = o["version"].toInt(1);
        p.usageCount = o["usageCount"].toInt(0);
        p.favorited = o["favorited"].toBool(false);
        QJsonArray tagArr = o["tags"].toArray();
        for (const auto& t : tagArr) p.tags.append(t.toString());
        p.createdAt = QDateTime::fromString(o["createdAt"].toString(), Qt::ISODate);
        p.updatedAt = QDateTime::fromString(o["updatedAt"].toString(), Qt::ISODate);
        return p;
    }
};

// ---- 版本快照 ----

struct PromptVersion
{
    QString id;
    QString promptId;
    int versionNumber = 0;
    QString content;
    QString changeNote;
    QString createdBy;
    QDateTime createdAt;

    QJsonObject toJson() const
    {
        QJsonObject o;
        o["id"] = id;
        o["promptId"] = promptId;
        o["versionNumber"] = versionNumber;
        o["content"] = content;
        o["changeNote"] = changeNote;
        o["createdBy"] = createdBy;
        o["createdAt"] = createdAt.toString(Qt::ISODate);
        return o;
    }

    static PromptVersion fromJson(const QJsonObject& o)
    {
        PromptVersion v;
        v.id = o["id"].toString();
        v.promptId = o["promptId"].toString();
        v.versionNumber = o["versionNumber"].toInt();
        v.content = o["content"].toString();
        v.changeNote = o["changeNote"].toString();
        v.createdBy = o["createdBy"].toString();
        v.createdAt = QDateTime::fromString(o["createdAt"].toString(), Qt::ISODate);
        return v;
    }
};

// ---- 角色 ----

struct Role
{
    QString id;
    QString name;
    QString description;
    QString systemPrompt;    // 角色对应的系统提示词
    QString icon;
    QString outputStyle;     // 输出风格描述
    QStringList capabilities;
    int usageCount = 0;
    QDateTime createdAt;

    QJsonObject toJson() const
    {
        QJsonObject o;
        o["id"] = id;
        o["name"] = name;
        o["description"] = description;
        o["systemPrompt"] = systemPrompt;
        o["icon"] = icon;
        o["outputStyle"] = outputStyle;
        QJsonArray capArr;
        for (const auto& c : capabilities) capArr.append(c);
        o["capabilities"] = capArr;
        o["usageCount"] = usageCount;
        o["createdAt"] = createdAt.toString(Qt::ISODate);
        return o;
    }

    static Role fromJson(const QJsonObject& o)
    {
        Role r;
        r.id = o["id"].toString();
        r.name = o["name"].toString();
        r.description = o["description"].toString();
        r.systemPrompt = o["systemPrompt"].toString();
        r.icon = o["icon"].toString();
        r.outputStyle = o["outputStyle"].toString();
        QJsonArray capArr = o["capabilities"].toArray();
        for (const auto& c : capArr) r.capabilities.append(c.toString());
        r.usageCount = o["usageCount"].toInt(0);
        r.createdAt = QDateTime::fromString(o["createdAt"].toString(), Qt::ISODate);
        return r;
    }
};

// ---- 标签 ----

struct Tag
{
    QString id;
    QString name;
    QString color;        // hex color
    QString parentId;     // 层级标签
    int promptCount = 0;
    QDateTime createdAt;

    QJsonObject toJson() const
    {
        QJsonObject o;
        o["id"] = id;
        o["name"] = name;
        o["color"] = color;
        o["parentId"] = parentId;
        o["promptCount"] = promptCount;
        o["createdAt"] = createdAt.toString(Qt::ISODate);
        return o;
    }

    static Tag fromJson(const QJsonObject& o)
    {
        Tag t;
        t.id = o["id"].toString();
        t.name = o["name"].toString();
        t.color = o["color"].toString();
        t.parentId = o["parentId"].toString();
        t.promptCount = o["promptCount"].toInt(0);
        t.createdAt = QDateTime::fromString(o["createdAt"].toString(), Qt::ISODate);
        return t;
    }
};

// ---- 分类 ----

struct Category
{
    QString id;
    QString name;
    QString description;
    QString parentId;     // 支持层级分类
    QString color;        // 显示颜色 (hex)
    QString icon;         // 图标名称
    int sortOrder = 0;    // 排序权重
    int promptCount = 0;  // 关联提示词数量
    QDateTime createdAt;

    QString generateId() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }

    QJsonObject toJson() const
    {
        QJsonObject o;
        o["id"] = id;
        o["name"] = name;
        o["description"] = description;
        o["parentId"] = parentId;
        o["color"] = color;
        o["icon"] = icon;
        o["sortOrder"] = sortOrder;
        o["promptCount"] = promptCount;
        o["createdAt"] = createdAt.toString(Qt::ISODate);
        return o;
    }

    static Category fromJson(const QJsonObject& o)
    {
        Category c;
        c.id = o["id"].toString();
        c.name = o["name"].toString();
        c.description = o["description"].toString();
        c.parentId = o["parentId"].toString();
        c.color = o["color"].toString();
        c.icon = o["icon"].toString();
        c.sortOrder = o["sortOrder"].toInt(0);
        c.promptCount = o["promptCount"].toInt(0);
        c.createdAt = QDateTime::fromString(o["createdAt"].toString(), Qt::ISODate);
        return c;
    }
};

// ---- 模板 ----

struct Template
{
    QString id;
    QString name;
    QString description;
    QString content;       // 模板正文，含 {{variable}} 占位符
    QString category;
    QStringList variables; // 变量名列表
    int usageCount = 0;
    QDateTime createdAt;
    QDateTime updatedAt;

    QJsonObject toJson() const
    {
        QJsonObject o;
        o["id"] = id;
        o["name"] = name;
        o["description"] = description;
        o["content"] = content;
        o["category"] = category;
        QJsonArray varArr;
        for (const auto& v : variables) varArr.append(v);
        o["variables"] = varArr;
        o["usageCount"] = usageCount;
        o["createdAt"] = createdAt.toString(Qt::ISODate);
        o["updatedAt"] = updatedAt.toString(Qt::ISODate);
        return o;
    }

    static Template fromJson(const QJsonObject& o)
    {
        Template t;
        t.id = o["id"].toString();
        t.name = o["name"].toString();
        t.description = o["description"].toString();
        t.content = o["content"].toString();
        t.category = o["category"].toString();
        QJsonArray varArr = o["variables"].toArray();
        for (const auto& v : varArr) t.variables.append(v.toString());
        t.usageCount = o["usageCount"].toInt(0);
        t.createdAt = QDateTime::fromString(o["createdAt"].toString(), Qt::ISODate);
        t.updatedAt = QDateTime::fromString(o["updatedAt"].toString(), Qt::ISODate);
        return t;
    }
};

// ---- 变量 ----

struct Variable
{
    enum Type { String = 0, Number = 1, Boolean = 2, Date = 3, List = 4, Json = 5 };

    QString id;
    QString name;
    QString description;
    Type type = String;
    QString scope;         // global / project / role
    QString defaultValue;
    QStringList allowedValues; // 枚举值列表
    int refCount = 0;
    QDateTime createdAt;

    QJsonObject toJson() const
    {
        QJsonObject o;
        o["id"] = id;
        o["name"] = name;
        o["description"] = description;
        o["type"] = static_cast<int>(type);
        o["scope"] = scope;
        o["defaultValue"] = defaultValue;
        QJsonArray valArr;
        for (const auto& v : allowedValues) valArr.append(v);
        o["allowedValues"] = valArr;
        o["refCount"] = refCount;
        o["createdAt"] = createdAt.toString(Qt::ISODate);
        return o;
    }

    static Variable fromJson(const QJsonObject& o)
    {
        Variable v;
        v.id = o["id"].toString();
        v.name = o["name"].toString();
        v.description = o["description"].toString();
        v.type = static_cast<Type>(o["type"].toInt(0));
        v.scope = o["scope"].toString();
        v.defaultValue = o["defaultValue"].toString();
        QJsonArray valArr = o["allowedValues"].toArray();
        for (const auto& val : valArr) v.allowedValues.append(val.toString());
        v.refCount = o["refCount"].toInt(0);
        v.createdAt = QDateTime::fromString(o["createdAt"].toString(), Qt::ISODate);
        return v;
    }

    QString typeString() const
    {
        switch (type) {
        case String: return "文本";
        case Number: return "数字";
        case Boolean: return "布尔";
        case Date: return "日期";
        case List: return "列表";
        case Json: return "JSON";
        }
        return "文本";
    }
};

// ---- 生成记录 ----

struct GenerationRecord
{
    QString id;
    QString promptId;
    QString modelId;
    QString systemPrompt;
    QString userInput;
    QString output;
    double temperature = 0.7;
    int maxTokens = 2048;
    int inputTokens = 0;
    int outputTokens = 0;
    double cost = 0.0;
    int durationMs = 0;
    GenerationStatus status = GenerationStatus::Pending;
    QString errorMessage;
    QDateTime createdAt;

    QString generateId() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }

    QJsonObject toJson() const
    {
        QJsonObject o;
        o["id"] = id;
        o["promptId"] = promptId;
        o["modelId"] = modelId;
        o["systemPrompt"] = systemPrompt;
        o["userInput"] = userInput;
        o["output"] = output;
        o["temperature"] = temperature;
        o["maxTokens"] = maxTokens;
        o["inputTokens"] = inputTokens;
        o["outputTokens"] = outputTokens;
        o["cost"] = cost;
        o["durationMs"] = durationMs;
        o["status"] = static_cast<int>(status);
        o["errorMessage"] = errorMessage;
        o["createdAt"] = createdAt.toString(Qt::ISODate);
        return o;
    }

    static GenerationRecord fromJson(const QJsonObject& o)
    {
        GenerationRecord r;
        r.id = o["id"].toString();
        r.promptId = o["promptId"].toString();
        r.modelId = o["modelId"].toString();
        r.systemPrompt = o["systemPrompt"].toString();
        r.userInput = o["userInput"].toString();
        r.output = o["output"].toString();
        r.temperature = o["temperature"].toDouble(0.7);
        r.maxTokens = o["maxTokens"].toInt(2048);
        r.inputTokens = o["inputTokens"].toInt(0);
        r.outputTokens = o["outputTokens"].toInt(0);
        r.cost = o["cost"].toDouble(0.0);
        r.durationMs = o["durationMs"].toInt(0);
        r.status = static_cast<GenerationStatus>(o["status"].toInt(0));
        r.errorMessage = o["errorMessage"].toString();
        r.createdAt = QDateTime::fromString(o["createdAt"].toString(), Qt::ISODate);
        return r;
    }

    QString statusString() const
    {
        switch (status) {
        case GenerationStatus::Pending: return "待处理";
        case GenerationStatus::Running: return "生成中";
        case GenerationStatus::Success: return "已完成";
        case GenerationStatus::Failed: return "失败";
        case GenerationStatus::Cancelled: return "已取消";
        }
        return "未知";
    }
};

// ---- 安全检测项 ----

struct SecurityCheckItem
{
    QString id;
    QString name;          // 检测项名称
    QString description;
    SecurityLevel level = SecurityLevel::Safe;
    int score = 100;
    QString detail;        // 详细说明
    QString suggestion;    // 修复建议
    bool passed = true;
};

struct SecurityReport
{
    QString id;
    QString promptId;
    QString content;       // 被检测的提示词内容
    int totalScore = 100;
    QList<SecurityCheckItem> items;
    QDateTime createdAt;

    QJsonObject toJson() const
    {
        QJsonObject o;
        o["id"] = id;
        o["promptId"] = promptId;
        o["content"] = content;
        o["totalScore"] = totalScore;
        o["createdAt"] = createdAt.toString(Qt::ISODate);
        QJsonArray itemArr;
        for (const auto& item : items) {
            QJsonObject io;
            io["id"] = item.id;
            io["name"] = item.name;
            io["description"] = item.description;
            io["level"] = static_cast<int>(item.level);
            io["score"] = item.score;
            io["detail"] = item.detail;
            io["suggestion"] = item.suggestion;
            io["passed"] = item.passed;
            itemArr.append(io);
        }
        o["items"] = itemArr;
        return o;
    }
};

// ---- LLM 模型定义 ----

struct LlmModel
{
    QString id;
    QString name;
    QString provider;      // openai / anthropic / google / custom
    int contextLength = 0;
    double inputPricePer1M = 0.0;   // 每百万 token 输入价格（美元）
    double outputPricePer1M = 0.0;
    QStringList capabilities;       // text / vision / code / function-calling
    QString description;
    bool isAvailable = true;

    QJsonObject toJson() const
    {
        QJsonObject o;
        o["id"] = id;
        o["name"] = name;
        o["provider"] = provider;
        o["contextLength"] = contextLength;
        o["inputPricePer1M"] = inputPricePer1M;
        o["outputPricePer1M"] = outputPricePer1M;
        QJsonArray capArr;
        for (const auto& c : capabilities) capArr.append(c);
        o["capabilities"] = capArr;
        o["description"] = description;
        o["isAvailable"] = isAvailable;
        return o;
    }

    static LlmModel fromJson(const QJsonObject& o)
    {
        LlmModel m;
        m.id = o["id"].toString();
        m.name = o["name"].toString();
        m.provider = o["provider"].toString();
        m.contextLength = o["contextLength"].toInt();
        m.inputPricePer1M = o["inputPricePer1M"].toDouble();
        m.outputPricePer1M = o["outputPricePer1M"].toDouble();
        QJsonArray capArr = o["capabilities"].toArray();
        for (const auto& c : capArr) m.capabilities.append(c.toString());
        m.description = o["description"].toString();
        m.isAvailable = o["isAvailable"].toBool(true);
        return m;
    }
};
