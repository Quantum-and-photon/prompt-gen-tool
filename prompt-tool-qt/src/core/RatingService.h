#pragma once

// ============================================================
//  RatingService.h — 提示词效果评分系统 (C-09 修复)
//  单例：以 JSON 文件持久化评分记录，支持增删改查与统计
//  存储位置：QStandardPaths::AppDataLocation/ratings.json
//  文件格式：{ "ratings": [ {id, promptId, generationId, stars,
//                          comment, createdAt}, ... ] }
//  读写加 QMutex 保护
// ============================================================

#include <QObject>
#include <QString>
#include <QList>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMutex>
#include <QDateTime>
#include <QUuid>
#include <QStandardPaths>
#include <QDir>
#include <QFile>

// 评分记录
struct Rating
{
    QString id;
    QString promptId;
    QString generationId;
    int stars = 0;
    QString comment;
    QDateTime createdAt;

    QJsonObject toJson() const
    {
        QJsonObject o;
        o["id"] = id;
        o["promptId"] = promptId;
        o["generationId"] = generationId;
        o["stars"] = stars;
        o["comment"] = comment;
        o["createdAt"] = createdAt.toString(Qt::ISODate);
        return o;
    }

    static Rating fromJson(const QJsonObject& o)
    {
        Rating r;
        r.id = o["id"].toString();
        r.promptId = o["promptId"].toString();
        r.generationId = o["generationId"].toString();
        r.stars = o["stars"].toInt(0);
        r.comment = o["comment"].toString();
        r.createdAt = QDateTime::fromString(o["createdAt"].toString(), Qt::ISODate);
        return r;
    }
};

class RatingService : public QObject
{
    Q_OBJECT
public:
    static RatingService& instance();

    // 添加评分（自动生成 id / createdAt）
    bool addRating(const Rating& r);
    // 更新评分的星级与评论
    bool updateRating(const QString& id, int stars, const QString& comment);
    // 删除评分
    bool deleteRating(const QString& id);

    // 获取提示词的所有评分
    QList<Rating> ratingsOf(const QString& promptId);
    // 获取某次生成的所有评分
    QList<Rating> ratingsOfGeneration(const QString& generationId);
    // 提示词的平均评分
    double averageRating(const QString& promptId);
    // 最近的评分（按时间降序）
    QList<Rating> recentRatings(int limit = 50);

signals:
    void ratingAdded(const Rating& r);
    void ratingUpdated(const Rating& r);
    void ratingDeleted(const QString& id);

private:
    RatingService();
    RatingService(const RatingService&) = delete;
    RatingService& operator=(const RatingService&) = delete;

    // 评分文件完整路径
    QString filePath() const;
    // 读取全部评分到 out
    bool loadAll(QList<Rating>& out);
    // 覆盖写入全部评分
    bool saveAll(const QList<Rating>& ratings);

    mutable QMutex m_mutex;
    QString m_filePath;
};

Q_DECLARE_METATYPE(Rating)