#pragma once

// TagsPage.h — 标签管理：统计 + 分组树 + 标签列表 + 详情面板

#include "BasePage.h"

#include <QTreeWidget>
#include <QListWidget>
#include <QLineEdit>
#include <QLabel>
#include <QVBoxLayout>

// 标签管理页面
class TagsPage : public BasePage
{
    Q_OBJECT
public:
    explicit TagsPage(QWidget* parent = nullptr);

private slots:
    void onNewTag();
    void onSearchChanged(const QString& text);
    void onGroupChanged();
    void onTagSelected(int row);

private:
    void buildUI();
    void buildTopBar(QVBoxLayout* parent);
    void buildStatsBar(QVBoxLayout* parent);
    void buildMainArea(QVBoxLayout* parent);
    void buildGroupTree();
    void buildTagList();
    void buildDetailPanel();
    void populateTagList();
    QWidget* createTagItemWidget(const QString& name, const QString& color,
                                  int usage, const QString& created);
    QWidget* createSmallStat(const QString& icon, const QString& label,
                              const QString& value);
    void updateDetailPanel(int row);

    // 顶部
    QLineEdit* m_searchEdit;

    // 左侧分组树
    QTreeWidget* m_groupTree;

    // 中间标签列表
    QListWidget* m_tagList;

    // 右侧详情
    QWidget*   m_detailContainer;
    QLabel*    m_detailNameLabel;
    QLabel*    m_detailColorLabel;
    QLabel*    m_detailDescLabel;
    QListWidget* m_detailPromptsList;
};
