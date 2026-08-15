#pragma once

// ============================================================
//  CostDashboardPage.h — 成本仪表盘页面
//  按日/周/月统计成本，按模型拆分，预算预警
// ============================================================

#include "BasePage.h"
#include <QWidget>

class StatCard;
class QTableWidget;
class QComboBox;
class QProgressBar;
class QSlider;
class QLineEdit;
class QLabel;

class CostDashboardPage : public BasePage
{
    Q_OBJECT
public:
    explicit CostDashboardPage(QWidget* parent = nullptr);

protected:
    void refreshData() override;

private:
    void buildUI();
    void setupStatCards();
    void setupTimeRangeRow();
    void setupCostTable();
    void setupBudgetCard();
    void setupRecentList();
    void applyTableStyle(QTableWidget* table);
    void reloadBreakdown();
    void reloadRecent();

private:
    // 顶部统计卡片
    StatCard* m_cardTotalCost;
    StatCard* m_cardMonthCost;
    StatCard* m_cardAvgCost;
    StatCard* m_cardTotalTokens;

    // 时间范围 + 成本明细
    QComboBox* m_rangeCombo;
    QTableWidget* m_costTable;

    // 预算预警
    QSlider* m_budgetSlider;
    QLineEdit* m_budgetEdit;
    QProgressBar* m_budgetBar;
    QLabel* m_budgetPercentLabel;
    QLabel* m_budgetHintLabel;
    double m_monthlyBudget = 50.0;

    // 最近生成记录
    QTableWidget* m_recentTable;
};