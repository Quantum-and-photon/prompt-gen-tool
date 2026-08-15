#pragma once

#include <QObject>
#include <QString>
#include <QList>
#include <QMap>
#include <QSet>
#include "DataModels.h"

/**
 * @brief 推荐结果结构体
 */
struct Recommendation {
    QString promptId;   // 提示词ID（或模板/角色ID）
    QString title;      // 标题
    QString reason;     // 推荐理由
    int score;          // 推荐分数
    QString type;       // 类型："prompt"/"template"/"role"
};

/**
 * @brief C-10 智能推荐引擎
 *
 * 基于用户使用历史推荐相关提示词/模板/角色。
 * 通过分析生成记录频次、标签重叠度、内容关键词重叠度等计算推荐分数。
 */
class RecommendationEngine : public QObject
{
    Q_OBJECT
public:
    /**
     * @brief 获取单例实例
     */
    static RecommendationEngine* instance();

    /**
     * @brief 基于用户使用历史推荐
     * @param maxCount 最大推荐数量
     * @return 推荐列表
     */
    QList<Recommendation> recommendForUser(int maxCount = 10);

    /**
     * @brief 查找与指定提示词相似的内容
     * @param promptId 目标提示词ID
     * @param maxCount 最大推荐数量
     * @return 相似推荐列表
     */
    QList<Recommendation> similarTo(const QString& promptId, int maxCount = 5);

    /**
     * @brief 按标签推荐
     * @param tag 标签名
     * @param maxCount 最大推荐数量
     * @return 推荐列表
     */
    QList<Recommendation> recommendByTag(const QString& tag, int maxCount = 5);

    /**
     * @brief 热门推荐（按使用次数降序）
     * @param maxCount 最大推荐数量
     * @return 推荐列表
     */
    QList<Recommendation> trending(int maxCount = 5);

    /**
     * @brief 最近使用的提示词
     * @param maxCount 最大推荐数量
     * @return 推荐列表
     */
    QList<Recommendation> recentlyUsed(int maxCount = 5);

    /**
     * @brief 按模型推荐
     * @param modelId 模型ID
     * @param maxCount 最大推荐数量
     * @return 推荐列表
     */
    QList<Recommendation> recommendByModel(const QString& modelId, int maxCount = 5);

signals:
    /**
     * @brief 推荐结果就绪
     */
    void recommendationsReady(const QList<Recommendation>& recommendations);

private:
    explicit RecommendationEngine(QObject* parent = nullptr);
    ~RecommendationEngine() override = default;
    RecommendationEngine(const RecommendationEngine&) = delete;
    RecommendationEngine& operator=(const RecommendationEngine&) = delete;

    // 从文本中提取关键词集合（小写化、过滤短词）
    QSet<QString> extractKeywords(const QString& text) const;
    // 计算两个标签列表的重叠数量
    int tagOverlapScore(const QStringList& a, const QStringList& b) const;
    // 计算两个关键词集合的重叠数量
    int keywordOverlapScore(const QSet<QString>& a, const QSet<QString>& b) const;
};