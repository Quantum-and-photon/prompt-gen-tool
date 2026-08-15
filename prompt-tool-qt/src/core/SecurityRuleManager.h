#pragma once

#include <QObject>
#include <QString>
#include <QList>
#include <QJsonObject>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QDateTime>
#include <QUuid>

/**
 * @brief 自定义安全检测规则结构体
 */
struct CustomRule {
    /** 模式类型 */
    enum PatternType { Keyword = 0, Regex = 1 };
    /** 严重级别 */
    enum Severity { Info = 0, Warning = 1, Danger = 2 };

    QString id;             // 规则ID
    QString name;           // 规则名称
    QString description;    // 描述
    QString pattern;        // 匹配模式（关键词或正则表达式）
    PatternType type;       // 模式类型
    Severity severity;      // 严重级别
    bool enabled;           // 是否启用
    QString suggestion;     // 修复建议
    QDateTime createdAt;    // 创建时间

    QJsonObject toJson() const;
    static CustomRule fromJson(const QJsonObject& json);
};

/**
 * @brief 规则匹配结果结构体
 */
struct RuleMatchResult {
    QString ruleId;         // 规则ID
    QString ruleName;       // 规则名称
    int severity;           // 严重级别
    QString matchedText;    // 匹配到的文本
    QString suggestion;     // 修复建议
};

/**
 * @brief S-15 自定义安全检测规则管理器
 *
 * 允许用户添加自定义关键词/正则检测规则。
 * 规则持久化到 JSON 文件：AppDataLocation/security_rules.json
 * 首次启动时写入内置默认规则。
 */
class SecurityRuleManager : public QObject
{
    Q_OBJECT
public:
    /**
     * @brief 获取单例实例
     */
    static SecurityRuleManager* instance();

    /**
     * @brief 添加规则
     * @param rule 规则数据
     * @return 生成的规则ID
     */
    QString addRule(const CustomRule& rule);

    /**
     * @brief 更新规则
     */
    bool updateRule(const CustomRule& rule);

    /**
     * @brief 删除规则
     */
    bool removeRule(const QString& id);

    /**
     * @brief 获取所有规则
     */
    QList<CustomRule> allRules();

    /**
     * @brief 获取已启用的规则
     */
    QList<CustomRule> enabledRules();

    /**
     * @brief 启用规则
     */
    bool enableRule(const QString& id);

    /**
     * @brief 禁用规则
     */
    bool disableRule(const QString& id);

    /**
     * @brief 用所有启用的规则检查文本
     * @param text 待检查文本
     * @return 匹配结果列表
     */
    QList<RuleMatchResult> checkText(const QString& text);

    /**
     * @brief 从 JSON 文件导入规则
     */
    bool importRules(const QString& filePath);

    /**
     * @brief 导出规则为 JSON 文件
     */
    bool exportRules(const QString& filePath);

signals:
    void ruleAdded(const CustomRule& rule);
    void ruleRemoved(const QString& id);
    void rulesChanged();

private:
    explicit SecurityRuleManager(QObject* parent = nullptr);
    ~SecurityRuleManager() override;
    SecurityRuleManager(const SecurityRuleManager&) = delete;
    SecurityRuleManager& operator=(const SecurityRuleManager&) = delete;

    void loadRules();
    void saveRules();
    QString storagePath() const;
    int indexOfRule(const QString& id) const;
    void ensureDefaultRules();

    QList<CustomRule> m_rules;
    mutable QMutex m_mutex;
};