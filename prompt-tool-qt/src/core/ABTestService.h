#pragma once

#include <QObject>
#include <QString>
#include <QList>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QDateTime>
#include <QUuid>

/**
 * @brief A/B 测试变体结构体
 */
struct ABTestVariant {
    QString id;             // 变体ID
    QString label;          // 标签
    QString modelId;        // 模型ID
    double temperature;     // 温度
    int maxTokens;          // 最大token数
    QString output;         // 生成输出
    int inputTokens;        // 输入token数
    int outputTokens;       // 输出token数
    double cost;            // 花费
    int durationMs;         // 耗时（毫秒）
    bool success;           // 是否成功
    QString errorMessage;   // 错误信息

    QJsonObject toJson() const;
    static ABTestVariant fromJson(const QJsonObject& json);
};

/**
 * @brief A/B 测试结构体
 */
struct ABTest {
    QString id;                 // 测试ID
    QString promptId;           // 关联提示词ID
    QString title;              // 测试标题
    QString userInput;          // 用户输入
    QList<ABTestVariant> variants; // 变体列表
    QDateTime createdAt;        // 创建时间
    QString winnerVariantId;    // 获胜变体ID
    QString notes;              // 备注

    QJsonObject toJson() const;
    static ABTest fromJson(const QJsonObject& json);
};

/**
 * @brief C-08 A/B 测试服务
 *
 * 同一提示词用不同参数/模型生成并排对比。
 * 测试数据持久化到 JSON 文件：AppDataLocation/ab_tests.json
 */
class ABTestService : public QObject
{
    Q_OBJECT
public:
    /**
     * @brief 获取单例实例
     */
    static ABTestService* instance();

    /**
     * @brief 创建 A/B 测试
     * @param promptId 关联提示词ID
     * @param title 测试标题
     * @param userInput 用户输入
     * @param variants 变体列表
     * @return 生成的测试ID
     */
    QString createTest(const QString& promptId, const QString& title,
                       const QString& userInput, const QList<ABTestVariant>& variants);

    /**
     * @brief 更新测试
     */
    bool updateTest(const ABTest& test);

    /**
     * @brief 删除测试
     */
    bool deleteTest(const QString& id);

    /**
     * @brief 获取测试
     */
    ABTest getTest(const QString& id);

    /**
     * @brief 获取所有测试
     */
    QList<ABTest> allTests();

    /**
     * @brief 获取指定提示词的所有测试
     */
    QList<ABTest> testsOf(const QString& promptId);

    /**
     * @brief 设置获胜变体
     */
    bool setWinner(const QString& testId, const QString& variantId);

    /**
     * @brief 更新变体的生成结果
     */
    bool updateVariantResult(const QString& testId, const QString& variantId,
                             const ABTestVariant& result);

signals:
    void testCreated(const ABTest& test);
    void testUpdated(const ABTest& test);
    void testDeleted(const QString& id);
    void winnerSet(const QString& testId, const QString& variantId);

private:
    explicit ABTestService(QObject* parent = nullptr);
    ~ABTestService() override;
    ABTestService(const ABTestService&) = delete;
    ABTestService& operator=(const ABTestService&) = delete;

    void loadTests();
    void saveTests();
    QString storagePath() const;
    int indexOfTest(const QString& id) const;

    QList<ABTest> m_tests;
    mutable QMutex m_mutex;
};