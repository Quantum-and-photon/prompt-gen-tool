#pragma once

// DashboardPage.h — 仪表盘页面：统计卡片 + 趋势图 + 模型分布 + 最近生成 + 快捷操作

#include "BasePage.h"
#include <QWidget>
#include <QVector>
#include <QStringList>
#include <QColor>

class StatCard;
class QTableWidget;
class QGridLayout;

// 生成趋势折线图控件 — 用 QPainter 绘制 30 天数据
class TrendChartWidget : public QWidget
{
    Q_OBJECT
public:
    explicit TrendChartWidget(QWidget* parent = nullptr);
    void setData(const QVector<double>& data);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QVector<double> m_data;
};

// 模型使用分布环形图控件 — 用 QPainter 绘制多段环形
class DonutChartWidget : public QWidget
{
    Q_OBJECT
public:
    explicit DonutChartWidget(QWidget* parent = nullptr);
    void setData(const QStringList& labels, const QVector<double>& values,
                 const QVector<QColor>& colors);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QStringList m_labels;
    QVector<double> m_values;
    QVector<QColor> m_colors;
};

// 仪表盘页面
class DashboardPage : public BasePage
{
    Q_OBJECT
public:
    explicit DashboardPage(QWidget* parent = nullptr);

private:
    void buildUI();
    void setupStatCards();
    void setupCharts();
    void setupRecentTable();
    void setupQuickActions();
    void refreshData() override;

    StatCard* m_cardTotal;
    StatCard* m_cardToday;
    StatCard* m_cardSafety;
    StatCard* m_cardTokens;
    TrendChartWidget* m_trendChart = nullptr;
    DonutChartWidget* m_donutChart = nullptr;
    QTableWidget* m_recentTable = nullptr;
};
