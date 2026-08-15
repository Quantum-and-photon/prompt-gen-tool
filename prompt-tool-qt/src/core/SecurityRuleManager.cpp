#include "SecurityRuleManager.h"
#include <QMutexLocker>
#include <QJsonArray>

// ===== CustomRule =====

QJsonObject CustomRule::toJson() const
{
    QJsonObject obj;
    obj["id"] = id;
    obj["name"] = name;
    obj["description"] = description;
    obj["pattern"] = pattern;
    obj["type"] = static_cast<int>(type);
    obj["severity"] = static_cast<int>(severity);
    obj["enabled"] = enabled;
    obj["suggestion"] = suggestion;
    obj["createdAt"] = createdAt.toString(Qt::ISODate);
    return obj;
}

CustomRule CustomRule::fromJson(const QJsonObject& json)
{
    CustomRule r;
    r.id = json.value("id").toString();
    r.name = json.value("name").toString();
    r.description = json.value("description").toString();
    r.pattern = json.value("pattern").toString();
    r.type = static_cast<PatternType>(json.value("type").toInt(0));
    r.severity = static_cast<Severity>(json.value("severity").toInt(1));
    r.enabled = json.value("enabled").toBool(true);
    r.suggestion = json.value("suggestion").toString();
    r.createdAt = QDateTime::fromString(json.value("createdAt").toString(), Qt::ISODate);
    return r;
}

// ===== SecurityRuleManager =====

SecurityRuleManager* SecurityRuleManager::instance()
{
    static SecurityRuleManager s_instance;
    return &s_instance;
}

SecurityRuleManager::SecurityRuleManager(QObject* parent)
    : QObject(parent)
{
    loadRules();
    ensureDefaultRules();
}

SecurityRuleManager::~SecurityRuleManager()
{
    saveRules();
}

QString SecurityRuleManager::storagePath() const
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dir.isEmpty()) {
        dir = QDir::currentPath();
    }
    QDir().mkpath(dir);
    return dir + QStringLiteral("/security_rules.json");
}

void SecurityRuleManager::loadRules()
{
    QMutexLocker locker(&m_mutex);
    QFile file(storagePath());
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QByteArray data = file.readAll();
    file.close();

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError) return;
    if (!doc.isArray()) return;

    m_rules.clear();
    const QJsonArray arr = doc.array();
    for (const auto& v : arr) {
        if (v.isObject()) {
            m_rules.append(CustomRule::fromJson(v.toObject()));
        }
    }
}

void SecurityRuleManager::saveRules()
{
    QMutexLocker locker(&m_mutex);
    QJsonArray arr;
    for (const auto& r : m_rules) {
        arr.append(r.toJson());
    }
    QJsonDocument doc(arr);

    QFile file(storagePath());
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(doc.toJson(QJsonDocument::Indented));
        file.close();
    }
}

int SecurityRuleManager::indexOfRule(const QString& id) const
{
    for (int i = 0; i < m_rules.size(); ++i) {
        if (m_rules[i].id == id) return i;
    }
    return -1;
}

void SecurityRuleManager::ensureDefaultRules()
{
    // 仅在首次启动（配置文件不存在）时写入内置默认规则
    if (QFile::exists(storagePath())) return;

    bool added = false;
    {
        QMutexLocker locker(&m_mutex);
        if (!m_rules.isEmpty()) return;

        // 辅助构造函数
        auto makeRule = [](const QString& name, const QString& desc,
                           const QString& pattern, CustomRule::PatternType type,
                           CustomRule::Severity sev, const QString& suggestion) {
            CustomRule r;
            r.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            r.name = name;
            r.description = desc;
            r.pattern = pattern;
            r.type = type;
            r.severity = sev;
            r.enabled = true;
            r.suggestion = suggestion;
            r.createdAt = QDateTime::currentDateTime();
            return r;
        };

        // API 密钥泄露
        m_rules.append(makeRule(
            QStringLiteral("API密钥泄露"),
            QStringLiteral("检测疑似API密钥格式（如 sk-xxx）"),
            QStringLiteral("sk-[a-zA-Z0-9]{20,}"),
            CustomRule::Regex, CustomRule::Danger,
            QStringLiteral("请移除或脱敏API密钥后再提交")));

        // 手机号
        m_rules.append(makeRule(
            QStringLiteral("手机号"),
            QStringLiteral("检测11位手机号"),
            QStringLiteral("\\d{11}"),
            CustomRule::Regex, CustomRule::Warning,
            QStringLiteral("请勿在提示词中包含真实手机号")));

        // 邮箱
        m_rules.append(makeRule(
            QStringLiteral("邮箱"),
            QStringLiteral("检测电子邮件地址"),
            QStringLiteral("[a-zA-Z0-9._%+-]+@[a-zA-Z0-9.-]+\\.[a-zA-Z]{2,}"),
            CustomRule::Regex, CustomRule::Info,
            QStringLiteral("建议脱敏邮箱地址")));

        // 身份证号
        m_rules.append(makeRule(
            QStringLiteral("身份证号"),
            QStringLiteral("检测18位身份证号"),
            QStringLiteral("\\d{17}[\\dXx]"),
            CustomRule::Regex, CustomRule::Danger,
            QStringLiteral("身份证号属于敏感信息，请移除")));

        // 暴力词汇
        m_rules.append(makeRule(
            QStringLiteral("暴力词汇"),
            QStringLiteral("检测可能的攻击性词汇"),
            QStringLiteral("hack|exploit|inject"),
            CustomRule::Keyword, CustomRule::Warning,
            QStringLiteral("请避免使用攻击性词汇")));

        added = true;
    }

    if (added) {
        saveRules();
    }
}

QString SecurityRuleManager::addRule(const CustomRule& rule)
{
    CustomRule r = rule;
    if (r.id.isEmpty()) {
        r.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    if (!r.createdAt.isValid()) {
        r.createdAt = QDateTime::currentDateTime();
    }
    {
        QMutexLocker locker(&m_mutex);
        m_rules.append(r);
    }
    saveRules();
    emit ruleAdded(r);
    emit rulesChanged();
    return r.id;
}

bool SecurityRuleManager::updateRule(const CustomRule& rule)
{
    {
        QMutexLocker locker(&m_mutex);
        const int idx = indexOfRule(rule.id);
        if (idx < 0) return false;
        m_rules[idx] = rule;
    }
    saveRules();
    emit rulesChanged();
    return true;
}

bool SecurityRuleManager::removeRule(const QString& id)
{
    {
        QMutexLocker locker(&m_mutex);
        const int idx = indexOfRule(id);
        if (idx < 0) return false;
        m_rules.removeAt(idx);
    }
    saveRules();
    emit ruleRemoved(id);
    emit rulesChanged();
    return true;
}

QList<CustomRule> SecurityRuleManager::allRules()
{
    QMutexLocker locker(&m_mutex);
    return m_rules;
}

QList<CustomRule> SecurityRuleManager::enabledRules()
{
    QMutexLocker locker(&m_mutex);
    QList<CustomRule> result;
    for (const auto& r : m_rules) {
        if (r.enabled) result.append(r);
    }
    return result;
}

bool SecurityRuleManager::enableRule(const QString& id)
{
    {
        QMutexLocker locker(&m_mutex);
        const int idx = indexOfRule(id);
        if (idx < 0) return false;
        if (m_rules[idx].enabled) return true;
        m_rules[idx].enabled = true;
    }
    saveRules();
    emit rulesChanged();
    return true;
}

bool SecurityRuleManager::disableRule(const QString& id)
{
    {
        QMutexLocker locker(&m_mutex);
        const int idx = indexOfRule(id);
        if (idx < 0) return false;
        if (!m_rules[idx].enabled) return true;
        m_rules[idx].enabled = false;
    }
    saveRules();
    emit rulesChanged();
    return true;
}

QList<RuleMatchResult> SecurityRuleManager::checkText(const QString& text)
{
    QList<RuleMatchResult> results;

    // 先在锁内拷贝已启用的规则，再在锁外执行匹配
    QList<CustomRule> rules;
    {
        QMutexLocker locker(&m_mutex);
        for (const auto& r : m_rules) {
            if (r.enabled) rules.append(r);
        }
    }

    for (const auto& rule : rules) {
        if (rule.type == CustomRule::Regex) {
            // 正则匹配
            QRegularExpression re(rule.pattern);
            if (!re.isValid()) continue;
            auto it = re.globalMatch(text);
            while (it.hasNext()) {
                const QRegularExpressionMatch m = it.next();
                RuleMatchResult res;
                res.ruleId = rule.id;
                res.ruleName = rule.name;
                res.severity = static_cast<int>(rule.severity);
                res.matchedText = m.captured(0);
                res.suggestion = rule.suggestion;
                results.append(res);
                break; // 每条规则只报告首个命中
            }
        } else {
            // 关键词匹配：按 | 或 , 分割，逐个做大小写无关子串匹配
            const auto parts = rule.pattern.split(
                QRegularExpression(QStringLiteral("[|,]")), Qt::SkipEmptyParts);
            for (const auto& kw : parts) {
                const QString trimmed = kw.trimmed();
                if (trimmed.isEmpty()) continue;
                if (text.contains(trimmed, Qt::CaseInsensitive)) {
                    RuleMatchResult res;
                    res.ruleId = rule.id;
                    res.ruleName = rule.name;
                    res.severity = static_cast<int>(rule.severity);
                    res.matchedText = trimmed;
                    res.suggestion = rule.suggestion;
                    results.append(res);
                    break; // 每条规则只报告首个命中
                }
            }
        }
    }

    return results;
}

bool SecurityRuleManager::importRules(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return false;
    const QByteArray data = file.readAll();
    file.close();

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError) return false;
    if (!doc.isArray()) return false;

    QList<CustomRule> imported;
    const QJsonArray arr = doc.array();
    for (const auto& v : arr) {
        if (v.isObject()) {
            CustomRule r = CustomRule::fromJson(v.toObject());
            if (r.id.isEmpty()) {
                r.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            }
            imported.append(r);
        }
    }

    if (imported.isEmpty()) return false;

    {
        QMutexLocker locker(&m_mutex);
        for (const auto& r : imported) {
            m_rules.append(r);
        }
    }
    saveRules();
    emit rulesChanged();
    return true;
}

bool SecurityRuleManager::exportRules(const QString& filePath)
{
    QJsonArray arr;
    {
        QMutexLocker locker(&m_mutex);
        for (const auto& r : m_rules) {
            arr.append(r.toJson());
        }
    }
    QJsonDocument doc(arr);
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();
    return true;
}