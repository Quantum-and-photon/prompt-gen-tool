#pragma once

// FavoritesPage.h — 收藏夹页面：统计胶囊 + 分组标签栏 + 收藏卡片网格（3 列）

#include "BasePage.h"

class QButtonGroup;
class QGridLayout;

class FavoritesPage : public BasePage
{
    Q_OBJECT
public:
    explicit FavoritesPage(QWidget* parent = nullptr);

private slots:
    void onCreateFolder();
    void onExport();
    void onGroupClicked(int id);

private:
    void buildUI();
    void buildHeader(QVBoxLayout* parent);
    void buildGroupTabs(QVBoxLayout* parent);
    void buildCardGrid(QVBoxLayout* parent);
    void refreshData() override;
    QWidget* createStatPill(const QString& icon, const QString& value, const QString& label);

    QButtonGroup* m_groupTabs = nullptr;
    QGridLayout* m_cardGrid = nullptr;
    QLabel* m_statTotal = nullptr;
    QLabel* m_statUsed = nullptr;
};
