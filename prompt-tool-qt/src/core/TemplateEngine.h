#pragma once

// ============================================================
//  TemplateEngine.h — 模板变量引擎
//  提供 {{variable}} 占位符的提取、渲染、校验、高亮、类型推断
// ============================================================

#include <QString>
#include <QStringList>
#include <QMap>
#include <QJsonObject>
#include <QList>
#include <QPair>

class TemplateEngine
{
public:
    // 提取模板中所有 {{varName}} 变量名 (去重)
    static QStringList extractVariables(const QString& templateStr);

    // 用变量值渲染模板 — QMap 版本
    static QString render(const QString& templateStr, const QMap<QString, QString>& variables);

    // 用变量值渲染模板 — QJsonObject 版本
    static QString render(const QString& templateStr, const QJsonObject& variables);

    // 校验模板语法，返回错误列表
    static bool validateTemplate(const QString& templateStr, QStringList& errors);

    // 将变量包裹在 HTML <span> 中用于语法高亮
    static QString highlightVariables(const QString& templateStr);

    // 推断变量类型 (基于命名启发式)
    static QList<QPair<QString, QString>> detectVariableTypes(const QString& templateStr);

private:
    TemplateEngine() = default;
};
