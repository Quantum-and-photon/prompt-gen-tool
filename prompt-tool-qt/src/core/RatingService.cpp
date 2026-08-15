#include "core/RatingService.h"
#include "core/Logger.h"

#include <QMutexLocker>
#include <algorithm>

RatingService& RatingService::instance()
{
    static RatingService inst;
    return inst;
}

RatingService::RatingService()
{
    qRegisterMetaType<Rating>("Rating");
    m_filePath = filePath();
}

QString RatingService::filePath() const
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dir.isEmpty()) {
        dir = QDir::homePath() + QStringLiteral("/.PromptGenTool");
    }
    QDir().mkpath(dir);
    return dir + QStringLiteral("/ratings.json");
}

bool RatingService::loadAll(QList<Rating>& out)
{
    out.clear();
    QFile f(m_filePath);
    if (!f.exists()) return true;   // 文件不存在视为空
    if (!f.open(QIODevice::ReadOnly)) {
        Logger::instance().warning(QStringLiteral("RatingService"),
            QStringLiteral("无法打开评分文件: %1").arg(m_filePath));
        return false;
    }
    const QByteArray data = f.readAll();
    f.close();

    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        Logger::instance().warning(QStringLiteral("RatingService"),
            QStringLiteral("评分文件解析失败: %1").arg(err.errorString()));
        return false;
    }

    const QJsonArray arr = doc.object().value(QStringLiteral("ratings")).toArray();
    for (const QJsonValue& v : arr) {
        out.append(Rating::fromJson(v.toObject()));
    }
    return true;
}

bool RatingService::saveAll(const QList<Rating>& ratings)
{
    QJsonArray arr;
    for (const Rating& r : ratings) {
        arr.append(r.toJson());
    }
    QJsonObject root;
    root[QStringLiteral("ratings")] = arr;
    const QJsonDocument doc(root);

    QFile f(m_filePath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        Logger::instance().error(QStringLiteral("RatingService"),
            QStringLiteral("无法写入评分文件: %1").arg(m_filePath));
        return false;
    }
    f.write(doc.toJson(QJsonDocument::Indented));
    f.close();
    return true;
}

bool RatingService::addRating(const Rating& r)
{
    QMutexLocker lock(&m_mutex);
    QList<Rating> all;
    if (!loadAll(all)) return false;

    Rating rec = r;
    if (rec.id.isEmpty()) {
        rec.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    if (!rec.createdAt.isValid()) {
        rec.createdAt = QDateTime::currentDateTime();
    }
    all.append(rec);
    if (!saveAll(all)) return false;

    lock.unlock();
    emit ratingAdded(rec);
    return true;
}

bool RatingService::updateRating(const QString& id, int stars, const QString& comment)
{
    QMutexLocker lock(&m_mutex);
    QList<Rating> all;
    if (!loadAll(all)) return false;

    bool found = false;
    Rating updated;
    for (Rating& r : all) {
        if (r.id == id) {
            r.stars = stars;
            r.comment = comment;
            updated = r;
            found = true;
            break;
        }
    }
    if (!found) return false;
    if (!saveAll(all)) return false;

    lock.unlock();
    emit ratingUpdated(updated);
    return true;
}

bool RatingService::deleteRating(const QString& id)
{
    QMutexLocker lock(&m_mutex);
    QList<Rating> all;
    if (!loadAll(all)) return false;

    const int before = all.size();
    all.erase(std::remove_if(all.begin(), all.end(),
        [&id](const Rating& r) { return r.id == id; }), all.end());
    if (all.size() == before) return false;   // 未找到

    if (!saveAll(all)) return false;

    lock.unlock();
    emit ratingDeleted(id);
    return true;
}

QList<Rating> RatingService::ratingsOf(const QString& promptId)
{
    QMutexLocker lock(&m_mutex);
    QList<Rating> all;
    if (!loadAll(all)) return {};

    QList<Rating> result;
    for (const Rating& r : all) {
        if (r.promptId == promptId) result.append(r);
    }
    return result;
}

QList<Rating> RatingService::ratingsOfGeneration(const QString& generationId)
{
    QMutexLocker lock(&m_mutex);
    QList<Rating> all;
    if (!loadAll(all)) return {};

    QList<Rating> result;
    for (const Rating& r : all) {
        if (r.generationId == generationId) result.append(r);
    }
    return result;
}

double RatingService::averageRating(const QString& promptId)
{
    QMutexLocker lock(&m_mutex);
    QList<Rating> all;
    if (!loadAll(all)) return 0.0;

    double sum = 0.0;
    int count = 0;
    for (const Rating& r : all) {
        if (r.promptId == promptId) {
            sum += r.stars;
            ++count;
        }
    }
    return count > 0 ? (sum / count) : 0.0;
}

QList<Rating> RatingService::recentRatings(int limit)
{
    QMutexLocker lock(&m_mutex);
    QList<Rating> all;
    if (!loadAll(all)) return {};

    // 按创建时间降序排序
    std::sort(all.begin(), all.end(),
        [](const Rating& a, const Rating& b) { return a.createdAt > b.createdAt; });

    if (all.size() > limit) {
        all = all.mid(0, limit);
    }
    return all;
}