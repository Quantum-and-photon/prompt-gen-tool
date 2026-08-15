#pragma once

// VariablesPage.h — 变量管理
// 顶部工具条 + 统计条 + 三栏(分组树/变量表格/详情面板)

#include "BasePage.h"

#include <QTreeWidget>
#include <QTableWidget>
#include <QLineEdit>
#include <QComboBox>
#include <QLabel>
#include <QVBoxLayout>

class StatCard;

class VariablesPage : public BasePage
{
    Q_OBJECT
public:
    explicit VariablesPage(QWidget* parent = nullptr);

private slots:
    void onGroupChanged();
    void onVariableSelected(int row, int column);
    void onCreateVariable();
    void onImport();

private:
    void buildUI();
    void buildToolBar();
    void buildStatsBar();
    void buildMainArea();
    void buildGroupTree();
    void buildVariableTable();
    void buildDetailPanel();
    void populateTable();
    void updateDetailPanel(int row);

    // 工具条
    QLineEdit* m_searchEdit = nullptr;
    QComboBox* m_typeFilter = nullptr;
    QComboBox* m_scopeFilter = nullptr;

    // 统计
    StatCard* m_cardTotal = nullptr;
    StatCard* m_cardGlobal = nullptr;
    StatCard* m_cardRefs = nullptr;

    // 三栏
    QTreeWidget* m_groupTree = nullptr;
    QTableWidget* m_varTable = nullptr;
    QWidget* m_detailPanel = nullptr;

    // 详情
    QLabel* m_detailName = nullptr;
    QLabel* m_detailDesc = nullptr;
    QLabel* m_detailValue = nullptr;
};
