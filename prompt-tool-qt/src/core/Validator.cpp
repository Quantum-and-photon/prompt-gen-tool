#include "Validator.h"
#include <QDebug>
#include <QFileInfo>
#include <QDir>
#include <QFile>
#include <QDateTime>

// ============================================================
//  Validator 实现
// ============================================================

Validator::ValidationResult Validator::validatePrompt(const Prompt& p)
{
    ValidationResult result;

    // 标题校验
    if (p.title.trimmed().isEmpty()) {
        result.valid = false;
        result.errors.append(QStringLiteral("标题不能为空"));
    } else if (p.title.length() > 200) {
        result.valid = false;
        result.errors.append(QStringLiteral("标题长度不能超过 200 字符"));
    }

    // 内容校验
    if (p.content.trimmed().isEmpty()) {
        result.valid = false;
        result.errors.append(QStringLiteral("内容不能为空"));
    } else if (p.content.length() > 50000) {
        result.valid = false;
        result.errors.append(QStringLiteral("内容长度不能超过 50000 字符"));
    }

    // temperature 校验
    if (p.temperature < 0.0 || p.temperature > 2.0) {
        result.valid = false;
        result.errors.append(QStringLiteral("temperature 必须在 0-2 范围内"));
    }

    // maxTokens 校验
    if (p.maxTokens < 1 || p.maxTokens > 100000) {
        result.valid = false;
        result.errors.append(QStringLiteral("maxTokens 必须在 1-100000 范围内"));
    }

    return result;
}

Validator::ValidationResult Validator::validateVariable(const Variable& v, const QString& value)
{
    ValidationResult result;

    // 空值但有默认值，视为有效
    if (value.isEmpty() && !v.defaultValue.isEmpty()) {
        return result;
    }

    if (value.isEmpty()) {
        result.valid = false;
        result.errors.append(QStringLiteral("变量值不能为空"));
        return result;
    }

    switch (v.type) {
    case Variable::String:
        // 字符串类型始终有效
        break;

    case Variable::Number: {
        bool ok = false;
        value.toDouble(&ok);
        if (!ok) {
            result.valid = false;
            result.errors.append(QStringLiteral("变量值不是有效的数字"));
        }
        break;
    }

    case Variable::Boolean: {
        QString lower = value.toLower().trimmed();
        if (lower != "true" && lower != "false" &&
            lower != "1" && lower != "0" &&
            lower != "yes" && lower != "no") {
            result.valid = false;
            result.errors.append(QStringLiteral("变量值不是有效的布尔值 (true/false)"));
        }
        break;
    }

    case Variable::Date: {
        QDateTime dt = QDateTime::fromString(value, Qt::ISODate);
        if (!dt.isValid()) {
            result.valid = false;
            result.errors.append(QStringLiteral("变量值不是有效的日期 (ISO 8601)"));
        }
        break;
    }

    case Variable::List: {
        // 列表类型：如果指定了 allowedValues，检查每项是否在范围内
        if (!v.allowedValues.isEmpty()) {
            QStringList items = value.split(',');
            for (const auto& item : items) {
                if (!v.allowedValues.contains(item.trimmed())) {
                    result.valid = false;
                    result.errors.append(
                        QStringLiteral("列表项不在允许的值范围内: ") + item.trimmed());
                }
            }
        }
        break;
    }

    case Variable::Json: {
        if (!isValidJson(value)) {
            result.valid = false;
            result.errors.append(QStringLiteral("变量值不是有效的 JSON"));
        }
        break;
    }
    }

    // 如果指定了枚举值列表且类型不是 List，检查值是否在范围内
    if (result.valid && !v.allowedValues.isEmpty() && v.type != Variable::List) {
        if (!v.allowedValues.contains(value)) {
            result.valid = false;
            result.errors.append(
                QStringLiteral("变量值不在允许的值范围内: ") + value);
        }
    }

    return result;
}

Validator::ValidationResult Validator::validateApiKey(const QString& key)
{
    ValidationResult result;

    if (key.trimmed().isEmpty()) {
        result.valid = false;
        result.errors.append(QStringLiteral("API Key 不能为空"));
    }

    if (key.length() < 20) {
        result.valid = false;
        result.errors.append(QStringLiteral("API Key 长度不能少于 20 字符"));
    }

    if (key.contains(' ') || key.contains('\t') || key.contains('\n')) {
        result.valid = false;
        result.errors.append(QStringLiteral("API Key 不能包含空格字符"));
    }

    return result;
}

Validator::ValidationResult Validator::validateFilePath(const QString& path)
{
    ValidationResult result;

    if (path.trimmed().isEmpty()) {
        result.valid = false;
        result.errors.append(QStringLiteral("文件路径不能为空"));
        return result;
    }

    // 检查非法字符（Windows 路径）
    static const QRegularExpression illegalChars(
        QStringLiteral("[<>:\"|?*]"));
    if (illegalChars.match(path).hasMatch()) {
        result.valid = false;
        result.errors.append(QStringLiteral("文件路径包含非法字符"));
        return result;
    }

    // 检查目录是否可写
    QFileInfo fi(path);
    QString dirPath = fi.absolutePath();
    QDir dir(dirPath);
    if (!dir.exists()) {
        // 尝试创建目录
        if (!dir.mkpath(dirPath)) {
            result.valid = false;
            result.errors.append(QStringLiteral("无法创建目录: ") + dirPath);
            return result;
        }
    }

    // 测试写入权限
    QFile testFile(path);
    if (testFile.exists()) {
        if (!testFile.open(QIODevice::WriteOnly)) {
            result.valid = false;
            result.errors.append(QStringLiteral("文件不可写: ") + path);
        } else {
            testFile.close();
        }
    }

    return result;
}

Validator::ValidationResult Validator::validateTag(const Tag& t)
{
    ValidationResult result;

    if (t.name.trimmed().isEmpty()) {
        result.valid = false;
        result.errors.append(QStringLiteral("标签名称不能为空"));
    }

    // 颜色格式校验 #RRGGBB
    if (!t.color.isEmpty()) {
        static const QRegularExpression colorRegex(
            QStringLiteral("^#[0-9A-Fa-f]{6}$"));
        if (!colorRegex.match(t.color).hasMatch()) {
            result.valid = false;
            result.errors.append(QStringLiteral("标签颜色格式无效，应为 #RRGGBB"));
        }
    }

    return result;
}

Validator::ValidationResult Validator::validateEmail(const QString& email)
{
    ValidationResult result;

    if (email.trimmed().isEmpty()) {
        result.valid = false;
        result.errors.append(QStringLiteral("邮箱地址不能为空"));
        return result;
    }

    // RFC 5322 简化版正则
    static const QRegularExpression emailRegex(
        QStringLiteral("^[a-zA-Z0-9._%+-]+@[a-zA-Z0-9.-]+\\.[a-zA-Z]{2,}$"));
    if (!emailRegex.match(email).hasMatch()) {
        result.valid = false;
        result.errors.append(QStringLiteral("邮箱格式无效"));
    }

    return result;
}

bool Validator::isValidJson(const QString& text)
{
    if (text.trimmed().isEmpty()) {
        return false;
    }

    QJsonParseError error;
    QJsonDocument::fromJson(text.toUtf8(), &error);
    return error.error == QJsonParseError::NoError;
}

int Validator::clampInt(int value, int min, int max)
{
    if (value < min) return min;
    if (value > max) return max;
    return value;
}

double Validator::clampDouble(double value, double min, double max)
{
    if (value < min) return min;
    if (value > max) return max;
    return value;
}