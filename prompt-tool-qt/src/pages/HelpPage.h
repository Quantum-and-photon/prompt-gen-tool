#pragma once

// HelpPage.h — 帮助中心：分类导航 + 内容区（快速入门/功能指南/FAQ/快捷键）

#include "BasePage.h"

#include <QListWidget>
#include <QTableWidget>
#include <QLineEdit>
#include <QLabel>
#include <QVBoxLayout>

// 帮助中心页面
class HelpPage : public BasePage
{
    Q_OBJECT
public:
    explicit HelpPage(QWidget* parent = nullptr);

private slots:
    void onSearchChanged(const QString& text);
    void onCategoryChanged(int row);
    void onFeedback();
    void onViewDocs();

private:
    void buildUI();
    void buildTopBar(QVBoxLayout* parent);
    void buildMainArea(QVBoxLayout* parent);
    void buildCategoryNav();
    void buildQuickStartCard(QVBoxLayout* parent);
    void buildGuideCard(QVBoxLayout* parent);
    void buildFaqCard(QVBoxLayout* parent);
    void buildShortcutsCard(QVBoxLayout* parent);
    void buildBottomBar(QVBoxLayout* parent);
    QWidget* createStepWidget(const QString& icon, const QString& title,
                               const QString& desc);

    // 顶部搜索
    QLineEdit* m_searchEdit;

    // 左侧分类导航
    QListWidget* m_categoryList;

    // 快捷键表格
    QTableWidget* m_shortcutsTable;
};
