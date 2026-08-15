#pragma once

// ============================================================
//  SearchService.h — 全文搜索服务
//  单例：基于 DatabaseManager 的提示词搜索
//  支持：关键词搜索 / 标签 / 分类 / 模型 / 高级搜索
// ============================================================

#include <QObject>
#include <QString>
#include <QStringList>
#include <QList>
#include "DataModels.h"

struct SearchResult
{
    QString promptId;
    QString title;
    QString snippet;
    int score = 0;
    QStringList matchedFields;
};

struct PagedSearchResult
{
    QList<SearchResult> results;
    int totalCount;
    int page;
    int pageSize;
    int totalPages;
    bool hasMore;
};

class SearchService : public QObject
{
    Q_OBJECT
public:
    static SearchService& instance();

    // 关键词搜索，scope: "all" / "title" / "content" / "tags"
    QList<SearchResult> search(const QString& query, const QString& scope = "all");

    // 按标签搜索
    QList<SearchResult> searchByTag(const QString& tag);

    // 按分类搜索
    QList<SearchResult> searchByCategory(const QString& categoryId);

    // 按模型搜索
    QList<SearchResult> searchByModel(const QString& modelId);

    // 高级搜索：关键词 + 标签 + 分类 + 最低安全分
    QList<SearchResult> advancedSearch(const QString& query,
                                       const QStringList& tags,
                                       const QString& category,
                                       int minSecurityScore);

    // 分页搜索
    PagedSearchResult searchPaged(const QString& query, int page, int pageSize, const QString& scope = "all");
    PagedSearchResult advancedSearchPaged(const QString& query, const QStringList& tags, const QString& category, int minSecurityScore, int page, int pageSize);

signals:
    void searchCompleted(const QList<SearchResult>& results);
    void pagedSearchCompleted(const PagedSearchResult& page);

private:
    SearchService();
    SearchService(const SearchService&) = delete;
    SearchService& operator=(const SearchService&) = delete;

    int calculateRelevance(const Prompt& p, const QStringList& queryTerms);
    QString generateSnippet(const QString& content, const QStringList& terms, int maxLen = 120);

    SearchResult toResult(const Prompt& p, int score, const QStringList& matchedFields,
                          const QStringList& queryTerms);
};
