#include "RecommendationEngine.h"
#include "DatabaseManager.h"
#include <QPair>
#include <QRegularExpression>
#include <algorithm>

RecommendationEngine* RecommendationEngine::instance()
{
    static RecommendationEngine s_instance;
    return &s_instance;
}

RecommendationEngine::RecommendationEngine(QObject* parent)
    : QObject(parent)
{
}

QSet<QString> RecommendationEngine::extractKeywords(const QString& text) const
{
    QSet<QString> keywords;
    // 简单分词：按空白与常见标点切分，过滤长度小于2的片段
    static const QRegularExpression sep(
        QStringLiteral("[\\s,.;:!?，。；：！？、()\\[\\]{}\"']+"));
    const auto parts = text.split(sep, Qt::SkipEmptyParts);
    for (const auto& p : parts) {
        if (p.length() >= 2) {
            keywords.insert(p.toLower());
        }
    }
    return keywords;
}

int RecommendationEngine::tagOverlapScore(const QStringList& a, const QStringList& b) const
{
    QSet<QString> setA, setB;
    for (const auto& t : a) setA.insert(t.toLower());
    for (const auto& t : b) setB.insert(t.toLower());

    int overlap = 0;
    for (const auto& t : setA) {
        if (setB.contains(t)) ++overlap;
    }
    return overlap;
}

int RecommendationEngine::keywordOverlapScore(const QSet<QString>& a, const QSet<QString>& b) const
{
    int overlap = 0;
    for (const auto& k : a) {
        if (b.contains(k)) ++overlap;
    }
    return overlap;
}

QList<Recommendation> RecommendationEngine::recommendForUser(int maxCount)
{
    QList<Recommendation> results;
    // 分析最近50条生成记录，按 promptId 统计频次
    const auto records = DatabaseManager::instance().recentGenerations(50);
    if (records.isEmpty()) {
        // 无历史数据时回退到热门推荐
        return trending(maxCount);
    }

    QMap<QString, int> freqMap;
    for (const auto& r : records) {
        if (!r.promptId.isEmpty()) {
            freqMap[r.promptId] = freqMap.value(r.promptId, 0) + 1;
        }
    }

    // 按频次降序排序
    QList<QPair<QString, int>> sorted;
    for (auto it = freqMap.constBegin(); it != freqMap.constEnd(); ++it) {
        sorted.append(qMakePair(it.key(), it.value()));
    }
    std::sort(sorted.begin(), sorted.end(),
              [](const QPair<QString, int>& a, const QPair<QString, int>& b) {
                  return a.second > b.second;
              });

    QSet<QString> alreadyRecommended;
    // 对高频提示词查找相似项，叠加频次加权
    for (const auto& pair : sorted) {
        if (results.size() >= maxCount) break;
        const auto similar = similarTo(pair.first, 3);
        for (const auto& rec : similar) {
            if (results.size() >= maxCount) break;
            if (alreadyRecommended.contains(rec.promptId)) continue;
            alreadyRecommended.insert(rec.promptId);
            Recommendation r = rec;
            r.reason = QStringLiteral("基于您的使用历史推荐");
            r.score += pair.second * 10;
            results.append(r);
        }
    }

    // 数量不足时补充热门内容
    if (results.size() < maxCount) {
        const auto trend = trending(maxCount - results.size());
        for (const auto& rec : trend) {
            if (alreadyRecommended.contains(rec.promptId)) continue;
            alreadyRecommended.insert(rec.promptId);
            results.append(rec);
        }
    }

    emit recommendationsReady(results);
    return results;
}

QList<Recommendation> RecommendationEngine::similarTo(const QString& promptId, int maxCount)
{
    QList<Recommendation> results;
    const auto allPrompts = DatabaseManager::instance().allPrompts();

    // 查找目标提示词
    Prompt target;
    bool found = false;
    for (const auto& p : allPrompts) {
        if (p.id == promptId) {
            target = p;
            found = true;
            break;
        }
    }
    if (!found) return results;

    const QSet<QString> targetKeywords = extractKeywords(
        target.content + QStringLiteral(" ") + target.title +
        QStringLiteral(" ") + target.description);

    // 计算每个候选的相似度分数：标签重叠 + 关键词重叠
    QList<QPair<int, Prompt>> scored;
    for (const auto& p : allPrompts) {
        if (p.id == promptId) continue;
        int score = tagOverlapScore(target.tags, p.tags) * 15;
        const QSet<QString> keywords = extractKeywords(
            p.content + QStringLiteral(" ") + p.title +
            QStringLiteral(" ") + p.description);
        score += keywordOverlapScore(targetKeywords, keywords) * 3;
        if (score > 0) {
            scored.append(qMakePair(score, p));
        }
    }

    std::sort(scored.begin(), scored.end(),
              [](const QPair<int, Prompt>& a, const QPair<int, Prompt>& b) {
                  return a.first > b.first;
              });

    for (int i = 0; i < scored.size() && i < maxCount; ++i) {
        Recommendation rec;
        rec.promptId = scored[i].second.id;
        rec.title = scored[i].second.title;
        rec.reason = QStringLiteral("与「%1」相似").arg(target.title);
        rec.score = scored[i].first;
        rec.type = QStringLiteral("prompt");
        results.append(rec);
    }

    return results;
}

QList<Recommendation> RecommendationEngine::recommendByTag(const QString& tag, int maxCount)
{
    QList<Recommendation> results;
    const auto allPrompts = DatabaseManager::instance().allPrompts();

    QList<Prompt> matched;
    for (const auto& p : allPrompts) {
        for (const auto& t : p.tags) {
            if (t.compare(tag, Qt::CaseInsensitive) == 0) {
                matched.append(p);
                break;
            }
        }
    }

    std::sort(matched.begin(), matched.end(),
              [](const Prompt& a, const Prompt& b) {
                  return a.usageCount > b.usageCount;
              });

    for (int i = 0; i < matched.size() && i < maxCount; ++i) {
        const Prompt& p = matched[i];
        Recommendation rec;
        rec.promptId = p.id;
        rec.title = p.title;
        rec.reason = QStringLiteral("包含标签「%1」").arg(tag);
        rec.score = 50 + p.usageCount;
        rec.type = QStringLiteral("prompt");
        results.append(rec);
    }

    return results;
}

QList<Recommendation> RecommendationEngine::trending(int maxCount)
{
    QList<Recommendation> results;
    QList<Prompt> prompts = DatabaseManager::instance().allPrompts();

    // 按 usageCount 降序排序
    std::sort(prompts.begin(), prompts.end(),
              [](const Prompt& a, const Prompt& b) {
                  return a.usageCount > b.usageCount;
              });

    for (int i = 0; i < prompts.size() && i < maxCount; ++i) {
        const Prompt& p = prompts[i];
        Recommendation rec;
        rec.promptId = p.id;
        rec.title = p.title;
        rec.reason = QStringLiteral("热门提示词（使用 %1 次）").arg(p.usageCount);
        rec.score = 100 - i * 5;
        rec.type = QStringLiteral("prompt");
        results.append(rec);
    }

    return results;
}

QList<Recommendation> RecommendationEngine::recentlyUsed(int maxCount)
{
    QList<Recommendation> results;
    const auto records = DatabaseManager::instance().recentGenerations(maxCount * 2);
    const auto allPrompts = DatabaseManager::instance().allPrompts();

    // 建立 id -> Prompt 映射，避免循环内重复查询
    QMap<QString, Prompt> promptMap;
    for (const auto& p : allPrompts) {
        promptMap.insert(p.id, p);
    }

    QSet<QString> seen;
    for (const auto& r : records) {
        if (results.size() >= maxCount) break;
        if (r.promptId.isEmpty() || seen.contains(r.promptId)) continue;
        seen.insert(r.promptId);

        auto it = promptMap.find(r.promptId);
        if (it != promptMap.end()) {
            const Prompt& p = it.value();
            Recommendation rec;
            rec.promptId = p.id;
            rec.title = p.title;
            rec.reason = QStringLiteral("最近使用于 %1")
                            .arg(r.createdAt.toString(QStringLiteral("yyyy-MM-dd HH:mm")));
            rec.score = 80;
            rec.type = QStringLiteral("prompt");
            results.append(rec);
        }
    }

    return results;
}

QList<Recommendation> RecommendationEngine::recommendByModel(const QString& modelId, int maxCount)
{
    QList<Recommendation> results;
    QList<Prompt> prompts = DatabaseManager::instance().allPrompts();

    QList<Prompt> matched;
    for (const auto& p : prompts) {
        if (p.modelId == modelId) {
            matched.append(p);
        }
    }

    std::sort(matched.begin(), matched.end(),
              [](const Prompt& a, const Prompt& b) {
                  return a.usageCount > b.usageCount;
              });

    for (int i = 0; i < matched.size() && i < maxCount; ++i) {
        const Prompt& p = matched[i];
        Recommendation rec;
        rec.promptId = p.id;
        rec.title = p.title;
        rec.reason = QStringLiteral("适配模型 %1").arg(modelId);
        rec.score = 60 + p.usageCount;
        rec.type = QStringLiteral("prompt");
        results.append(rec);
    }

    return results;
}