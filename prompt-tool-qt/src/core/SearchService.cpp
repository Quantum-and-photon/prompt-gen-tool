#include "SearchService.h"

#include "DatabaseManager.h"

#include <QRegularExpression>
#include <algorithm>
#include <QDebug>

// ============================================================
//  SearchService.cpp — 全文搜索服务实现
// ============================================================

SearchService& SearchService::instance()
{
    static SearchService s_instance;
    return s_instance;
}

SearchService::SearchService()
    : QObject()
{
}

QList<SearchResult> SearchService::search(const QString& query, const QString& scope)
{
    QList<SearchResult> results;

    if (query.trimmed().isEmpty()) {
        emit searchCompleted(results);
        return results;
    }

    QStringList terms = query.split(QRegularExpression("[\\s,]+"), Qt::SkipEmptyParts);
    QList<Prompt> prompts = DatabaseManager::instance().allPrompts();

    for (const Prompt& p : prompts) {
        QStringList matchedFields;
        int score = 0;

        for (const QString& term : terms) {
            QString lowerTerm = term.toLower();

            if (scope == "all" || scope == "title") {
                if (p.title.toLower().contains(lowerTerm)) {
                    matchedFields << "title";
                    score += 10;
                }
            }

            if (scope == "all" || scope == "content") {
                if (p.content.toLower().contains(lowerTerm)) {
                    matchedFields << "content";
                    score += 3;
                }
            }

            if (scope == "all" || scope == "tags") {
                for (const QString& tag : p.tags) {
                    if (tag.toLower().contains(lowerTerm)) {
                        matchedFields << "tags";
                        score += 5;
                        break;
                    }
                }
            }

            // 搜索描述
            if (scope == "all") {
                if (p.description.toLower().contains(lowerTerm)) {
                    matchedFields << "description";
                    score += 2;
                }
            }
        }

        if (score > 0) {
            matchedFields.removeDuplicates();
            results.append(toResult(p, score, matchedFields, terms));
        }
    }

    // 按分数降序排序
    std::sort(results.begin(), results.end(),
              [](const SearchResult& a, const SearchResult& b) { return a.score > b.score; });

    qDebug() << "[Search] Query:" << query << "scope:" << scope
             << "results:" << results.size();

    emit searchCompleted(results);
    return results;
}

QList<SearchResult> SearchService::searchByTag(const QString& tag)
{
    QList<SearchResult> results;
    QList<Prompt> prompts = DatabaseManager::instance().promptsByTag(tag);

    for (const Prompt& p : prompts) {
        SearchResult r;
        r.promptId = p.id;
        r.title = p.title;
        r.snippet = p.content.left(120);
        r.score = 100;
        r.matchedFields << "tags";
        results.append(r);
    }

    qDebug() << "[Search] By tag:" << tag << "results:" << results.size();
    emit searchCompleted(results);
    return results;
}

QList<SearchResult> SearchService::searchByCategory(const QString& categoryId)
{
    QList<SearchResult> results;
    QList<Prompt> prompts = DatabaseManager::instance().promptsByCategory(categoryId);

    for (const Prompt& p : prompts) {
        SearchResult r;
        r.promptId = p.id;
        r.title = p.title;
        r.snippet = p.content.left(120);
        r.score = 100;
        r.matchedFields << "category";
        results.append(r);
    }

    qDebug() << "[Search] By category:" << categoryId << "results:" << results.size();
    emit searchCompleted(results);
    return results;
}

QList<SearchResult> SearchService::searchByModel(const QString& modelId)
{
    QList<SearchResult> results;
    QList<Prompt> prompts = DatabaseManager::instance().allPrompts();

    for (const Prompt& p : prompts) {
        if (p.modelId == modelId) {
            SearchResult r;
            r.promptId = p.id;
            r.title = p.title;
            r.snippet = p.content.left(120);
            r.score = 100;
            r.matchedFields << "model";
            results.append(r);
        }
    }

    qDebug() << "[Search] By model:" << modelId << "results:" << results.size();
    emit searchCompleted(results);
    return results;
}

QList<SearchResult> SearchService::advancedSearch(const QString& query,
                                                   const QStringList& tags,
                                                   const QString& category,
                                                   int minSecurityScore)
{
    QList<SearchResult> results;
    QList<Prompt> prompts = DatabaseManager::instance().allPrompts();

    QStringList queryTerms;
    if (!query.trimmed().isEmpty()) {
        queryTerms = query.split(QRegularExpression("[\\s,]+"), Qt::SkipEmptyParts);
    }

    for (const Prompt& p : prompts) {
        // 安全分过滤
        if (minSecurityScore > 0 && p.securityScore >= 0 && p.securityScore < minSecurityScore)
            continue;

        // 分类过滤
        if (!category.isEmpty() && p.categoryId != category)
            continue;

        // 标签过滤 (至少匹配一个标签)
        if (!tags.isEmpty()) {
            bool tagMatch = false;
            for (const QString& tag : tags) {
                if (p.tags.contains(tag, Qt::CaseInsensitive)) {
                    tagMatch = true;
                    break;
                }
            }
            if (!tagMatch)
                continue;
        }

        // 关键词匹配
        int score = 0;
        QStringList matchedFields;

        if (!queryTerms.isEmpty()) {
            score = calculateRelevance(p, queryTerms);

            // 识别匹配字段
            for (const QString& term : queryTerms) {
                QString lt = term.toLower();
                if (p.title.toLower().contains(lt))
                    matchedFields << "title";
                if (p.content.toLower().contains(lt))
                    matchedFields << "content";
                if (p.description.toLower().contains(lt))
                    matchedFields << "description";
                for (const QString& tag : p.tags) {
                    if (tag.toLower().contains(lt)) {
                        matchedFields << "tags";
                        break;
                    }
                }
            }
            matchedFields.removeDuplicates();

            if (score == 0)
                continue;  // 关键词不匹配，跳过
        } else {
            score = 50;  // 无关键词但通过过滤条件
        }

        results.append(toResult(p, score, matchedFields, queryTerms));
    }

    std::sort(results.begin(), results.end(),
              [](const SearchResult& a, const SearchResult& b) { return a.score > b.score; });

    qDebug() << "[Search] Advanced search results:" << results.size();
    emit searchCompleted(results);
    return results;
}

int SearchService::calculateRelevance(const Prompt& p, const QStringList& queryTerms)
{
    int score = 0;

    for (const QString& term : queryTerms) {
        QString lt = term.toLower();

        // 标题匹配权重最高
        if (p.title.toLower().contains(lt))
            score += 10;

        // 内容匹配
        int contentMatches = p.content.toLower().count(lt);
        score += qMin(contentMatches * 3, 15);

        // 标签匹配
        for (const QString& tag : p.tags) {
            if (tag.toLower().contains(lt)) {
                score += 5;
                break;
            }
        }

        // 描述匹配
        if (p.description.toLower().contains(lt))
            score += 2;
    }

    return score;
}

QString SearchService::generateSnippet(const QString& content, const QStringList& terms, int maxLen)
{
    if (content.isEmpty())
        return QString();

    QString lowerContent = content.toLower();

    // 找第一个匹配位置
    int bestPos = -1;
    for (const QString& term : terms) {
        int pos = lowerContent.indexOf(term.toLower());
        if (pos >= 0 && (bestPos < 0 || pos < bestPos))
            bestPos = pos;
    }

    if (bestPos < 0)
        return content.left(maxLen) + (content.size() > maxLen ? "..." : "");

    // 以匹配位置为中心截取
    int start = qMax(0, bestPos - maxLen / 3);
    int len = qMin(maxLen, content.size() - start);

    QString snippet = content.mid(start, len);
    if (start > 0)
        snippet = "..." + snippet;
    if (start + len < content.size())
        snippet = snippet + "...";

    return snippet;
}

SearchResult SearchService::toResult(const Prompt& p, int score,
                                      const QStringList& matchedFields,
                                      const QStringList& queryTerms)
{
    SearchResult r;
    r.promptId = p.id;
    r.title = p.title;
    r.score = score;
    r.matchedFields = matchedFields;
    r.snippet = generateSnippet(p.content, queryTerms);
    return r;
}

PagedSearchResult SearchService::searchPaged(const QString& query, int page, int pageSize, const QString& scope)
{
    QList<SearchResult> allResults = search(query, scope);
    PagedSearchResult result;
    result.totalCount = allResults.size();
    result.page = page;
    result.pageSize = pageSize;
    result.totalPages = (result.totalCount + pageSize - 1) / pageSize;
    int start = (page - 1) * pageSize;
    if (start >= allResults.size()) {
        result.results = {};
    } else {
        int end = qMin(start + pageSize, allResults.size());
        for (int i = start; i < end; ++i)
            result.results.append(allResults[i]);
    }
    result.hasMore = page < result.totalPages;
    return result;
}

PagedSearchResult SearchService::advancedSearchPaged(const QString& query, const QStringList& tags,
                                               const QString& category, int minSecurityScore,
                                               int page, int pageSize)
{
    QList<SearchResult> allResults = advancedSearch(query, tags, category, minSecurityScore);
    PagedSearchResult result;
    result.totalCount = allResults.size();
    result.page = page;
    result.pageSize = pageSize;
    result.totalPages = (result.totalCount + pageSize - 1) / pageSize;
    int start = (page - 1) * pageSize;
    if (start >= allResults.size()) {
        result.results = {};
    } else {
        int end = qMin(start + pageSize, allResults.size());
        for (int i = start; i < end; ++i)
            result.results.append(allResults[i]);
    }
    result.hasMore = page < result.totalPages;
    return result;
}
