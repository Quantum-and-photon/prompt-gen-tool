#include "TemplateEngine.h"

#include <QRegularExpression>
#include <QDebug>

// ============================================================
//  TemplateEngine.cpp — 模板变量引擎实现
// ============================================================

QStringList TemplateEngine::extractVariables(const QString& templateStr)
{
    QStringList vars;
    QRegularExpression re("\\{\\{(\\w+)\\}\\}");
    auto it = re.globalMatch(templateStr);
    while (it.hasNext()) {
        QRegularExpressionMatch match = it.next();
        QString var = match.captured(1);
        if (!vars.contains(var))
            vars.append(var);
    }
    return vars;
}

QString TemplateEngine::render(const QString& templateStr, const QMap<QString, QString>& variables)
{
    QString result = templateStr;
    for (auto it = variables.begin(); it != variables.end(); ++it) {
        result.replace("{{" + it.key() + "}}", it.value());
    }
    return result;
}

QString TemplateEngine::render(const QString& templateStr, const QJsonObject& variables)
{
    QString result = templateStr;
    for (auto it = variables.begin(); it != variables.end(); ++it) {
        result.replace("{{" + it.key() + "}}", it.value().toString());
    }
    return result;
}

bool TemplateEngine::validateTemplate(const QString& templateStr, QStringList& errors)
{
    bool valid = true;

    // 检查花括号配对
    int openCount = templateStr.count("{{");
    int closeCount = templateStr.count("}}");
    if (openCount != closeCount) {
        errors << QString("Mismatched braces: %1 opening {{, %2 closing }}")
                  .arg(openCount).arg(closeCount);
        valid = false;
    }

    // 检查空变量名 {{}} 或 {{ }}
    QRegularExpression emptyRe("\\{\\{\\s*\\}\\}");
    if (emptyRe.match(templateStr).hasMatch()) {
        errors << "Empty variable name found: {{}}";
        valid = false;
    }

    // 检查非法变量名 (仅允许 \w)
    QRegularExpression varRe("\\{\\{([^}]+)\\}\\}");
    auto it = varRe.globalMatch(templateStr);
    while (it.hasNext()) {
        QString varName = it.next().captured(1).trimmed();
        QRegularExpression validNameRe("^\\w+$");
        if (!validNameRe.match(varName).hasMatch()) {
            errors << QString("Invalid variable name: '%1' (only alphanumeric and underscore allowed)")
                      .arg(varName);
            valid = false;
        }
    }

    // 检查嵌套花括号
    QRegularExpression nestedRe("\\{\\{[^}]*\\{\\{");
    if (nestedRe.match(templateStr).hasMatch()) {
        errors << "Nested variable braces detected";
        valid = false;
    }

    // 检查未闭合的单花括号
    int singleOpen = 0;
    int singleClose = 0;
    for (int i = 0; i < templateStr.size(); ++i) {
        if (i + 1 < templateStr.size() && templateStr[i] == '{' && templateStr[i+1] == '{') {
            ++i; // skip double brace
        } else if (i + 1 < templateStr.size() && templateStr[i] == '}' && templateStr[i+1] == '}') {
            ++i;
        } else if (templateStr[i] == '{') {
            singleOpen++;
        } else if (templateStr[i] == '}') {
            singleClose++;
        }
    }
    if (singleOpen != singleClose) {
        errors << QString("Unmatched single braces: %1 '{', %2 '}'").arg(singleOpen).arg(singleClose);
        valid = false;
    }

    return valid;
}

QString TemplateEngine::highlightVariables(const QString& templateStr)
{
    // 先转义 HTML 特殊字符
    QString escaped = templateStr;
    escaped.replace("&", "&amp;");
    escaped.replace("<", "&lt;");
    escaped.replace(">", "&gt;");

    // 用 span 包裹变量
    QRegularExpression re("\\{\\{(\\w+)\\}\\}");
    escaped.replace(re, "<span style=\"color:#818cf8\">{{\\1}}</span>");
    return escaped;
}

QList<QPair<QString, QString>> TemplateEngine::detectVariableTypes(const QString& templateStr)
{
    QList<QPair<QString, QString>> result;
    QStringList vars = extractVariables(templateStr);

    for (const QString& var : vars) {
        QString lower = var.toLower();
        QString type;

        if (lower.contains("count") || lower.contains("num") || lower.contains("size") ||
            lower.contains("index") || lower.contains("amount") || lower.contains("quantity") ||
            lower.contains("age") || lower.contains("limit") || lower.contains("total") ||
            lower.contains("price") || lower.contains("cost") || lower.contains("rate")) {
            type = "Number";
        } else if (lower.contains("date") || lower.contains("time") || lower.contains("day") ||
                   lower.contains("month") || lower.contains("year") || lower.contains("timestamp") ||
                   lower.contains("deadline") || lower.contains("schedule")) {
            type = "Date";
        } else if (lower.startsWith("is") || lower.startsWith("has") || lower.startsWith("can") ||
                   lower.startsWith("should") || lower.startsWith("will") || lower.startsWith("do") ||
                   lower.contains("enable") || lower.contains("active") || lower.contains("flag") ||
                   lower.contains("bool") || lower.contains("verified") || lower.contains("confirmed")) {
            type = "Boolean";
        } else if (lower.contains("list") || lower.contains("items") || lower.contains("array") ||
                   lower.contains("options") || lower.contains("choices") || lower.contains("tags") ||
                   lower.contains("keywords") || lower.contains("steps")) {
            type = "List";
        } else if (lower.contains("json") || lower.contains("data") || lower.contains("config") ||
                   lower.contains("object") || lower.contains("payload") || lower.contains("schema") ||
                   lower.contains("metadata")) {
            type = "Json";
        } else {
            type = "String";
        }

        result.append(qMakePair(var, type));
    }

    return result;
}
