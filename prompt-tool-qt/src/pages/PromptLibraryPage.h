#pragma once

// PromptLibraryPage.h — 提示词广场
// Hero 搜索区 + 分类导航 + 精选推荐(3列) + 社区列表(2列) + 右侧栏(排行/创作者/最新)

#include "BasePage.h"

#include <QLineEdit>
#include <QPushButton>
#include <QLabel>

class PromptLibraryPage : public BasePage
{
    Q_OBJECT
public:
    explicit PromptLibraryPage(QWidget* parent = nullptr);

private slots:
    void onPublish();
    void onCategoryClicked();
    void onUseFeatured();
    void onSearchSubmit();

private:
    void buildUI();
    void buildHero();
    void buildCategoryBar();
    void buildFeaturedSection();
    void buildCommunityAndSidebar();

    QFrame* buildFeaturedCard(const QString& gradientA, const QString& gradientB,
                              const QString& typeIcon, const QString& title,
                              const QString& author, const QString& desc,
                              const QString& usage, const QString& rating,
                              const QString& favCount);
    QFrame* buildCommunityCard(const QString& iconColor, const QString& typeIcon,
                               const QString& title, const QString& author,
                               const QString& desc, const QStringList& tags,
                               const QString& rating, const QString& usage);
    void buildRightSidebar(QHBoxLayout* root);
    void rebuildCommunityGrid();

    QLineEdit* m_searchEdit = nullptr;
    QList<QPushButton*> m_categoryButtons;
    int m_selectedCategory = 0;
    QWidget* m_communityContainer = nullptr;
    QString m_searchKeyword;
};
