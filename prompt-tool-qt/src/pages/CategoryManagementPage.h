#pragma once

// ============================================================
//  CategoryManagementPage.h — 分类管理页面
//  管理提示词分类体系：新增 / 编辑 / 删除分类，查看关联提示词数
// ============================================================

#include "BasePage.h"

#include <QTableWidget>

// 分类管理页面
class CategoryManagementPage : public BasePage
{
    Q_OBJECT
public:
    explicit CategoryManagementPage(QWidget* parent = nullptr);

private slots:
    void onNewCategory();
    void onRefresh();
    void onEditCategory(const QString& id);
    void onDeleteCategory(const QString& id);

private:
    void buildUI();
    void refreshData() override;
    void populateTable();
    QWidget* createActionButtons(const QString& categoryId);

    QTableWidget* m_table = nullptr;
};
