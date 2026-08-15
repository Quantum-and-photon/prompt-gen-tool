#pragma once

// SecurityRulesPage.h — 安全规则管理页面
// 顶部工具条(新建/导入/导出) + 规则表格 + 测试规则区域

#include "BasePage.h"

#include <QTableWidget>
#include <QTextEdit>

class QListWidget;

class SecurityRulesPage : public BasePage
{
    Q_OBJECT
public:
    explicit SecurityRulesPage(QWidget* parent = nullptr);

    void refreshData() override;

private slots:
    void onNewRule();
    void onImportRules();
    void onExportRules();
    void onCheckText();

private:
    void buildUI();
    void buildToolBar();
    void buildRulesTable();
    void buildTestSection();
    void populateTable();

    QTableWidget* m_rulesTable = nullptr;
    QTextEdit* m_testInput = nullptr;
    QListWidget* m_testResults = nullptr;
};
