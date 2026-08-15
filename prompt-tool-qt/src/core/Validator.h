#pragma once

// ============================================================
//  Validator.h — 统一数据验证层 (D-04)
//  提供各数据实体的校验逻辑
// ============================================================

#include <QString>
#include <QStringList>
#include <QRegularExpression>
#include <QJsonObject>
#include <QJsonDocument>

#include "DataModels.h"

class Validator
{
public:
    // 校验结果
    struct ValidationResult
    {
        bool valid = true;
        QStringList errors;

        // 合并校验错误为可读字符串
        QString toString() const
        {
            if (valid) {
                return QStringLiteral("校验通过");
            }
            return QStringLiteral("校验失败: ") + errors.join(QStringLiteral("; "));
        }
    };

    // 校验提示词
    // - 标题非空且 <= 200 字符
    // - 内容非空且 <= 50000 字符
    // - temperature 在 0-2 范围
    // - maxTokens 在 1-100000 范围
    static ValidationResult validatePrompt(const Prompt& p);

    // 校验变量值是否符合 Variable.type
    static ValidationResult validateVariable(const Variable& v, const QString& value);

    // API Key 格式校验（非空、长度 >= 20、无空格）
    static ValidationResult validateApiKey(const QString& key);

    // 文件路径校验（无非法字符、可写）
    static ValidationResult validateFilePath(const QString& path);

    // 标签校验（名称非空、颜色格式 #RRGGBB）
    static ValidationResult validateTag(const Tag& t);

    // 邮箱格式校验
    static ValidationResult validateEmail(const QString& email);

    // JSON 格式校验
    static bool isValidJson(const QString& text);

    // 数值范围限制
    static int clampInt(int value, int min, int max);
    static double clampDouble(double value, double min, double max);

private:
    Validator() = default;
};
