#pragma once

// ============================================================
//  EffectAnalysisPage.h — 效果分析页面
//  提示词效果追踪：成功率、平均 token、最优参数推荐
// ============================================================

#include "BasePage.h"
#include <QWidget>

class StatCard;
class QTableWidget;
class QLabel;

class EffectAnalysisPage : public BasePage
{
    Q_OBJECT
public:
    explicit EffectAnalysisPage(QWidget* parent = nullptr);

protected:
    void refreshData() override;

private:
    void buildUI();
    void setupStatCards();
    void setupEffectTable();
    void setupModelCompareCard();
    void setupParamRecommendCard();
    void applyTableStyle(QTableWidget* table);

private:
    // 顶部统计卡片
    StatCard* m_cardTotalGen;
    StatCard* m_cardSuccessRate;
    StatCard* m_cardAvgDuration;
    StatCard* m_cardAvgTokens;

    // 效果指标表格 / 模型对比表格
    QTableWidget* m_effectTable;
    QTableWidget* m_modelTable;

    // 参数推荐
    QLabel* m_recommendTempLabel;
    QLabel* m_recommendMaxTokensLabel;
    QLabel* m_recommendHintLabel;
};