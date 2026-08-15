#pragma once

// AnalyticsPage.h — 数据分析页面：统计卡片 + 生成趋势柱状图 + 模型使用分布环形图
//                   + 类型分布水平柱状图 + 详细数据表格

#include "BasePage.h"
#include <QWidget>
#include <QVector>
#include <QStringList>
#include <QColor>

class StatCard;
class QTableWidget;
class QComboBox;

// ============================================================
//  BarChartWidget — 生成趋势柱状图（7 天数据）
// ============================================================
class BarChartWidget : public QWidget
{
    Q_OBJECT
public:
    explicit BarChartWidget(QWidget* parent = nullptr);
    void setData(const QStringList& labels, const QVector<double>& values);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QStringList m_labels;
    QVector<double> m_values;
};

// ============================================================
//  AnalyticsDonutWidget — 模型使用分布环形图 + 右侧图例
// ============================================================
class AnalyticsDonutWidget : public QWidget
{
    Q_OBJECT
public:
    explicit AnalyticsDonutWidget(QWidget* parent = nullptr);
    void setData(const QStringList& labels, const QVector<double>& values,
                 const QVector<int>& counts, const QVector<QColor>& colors);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QStringList m_labels;
    QVector<double> m_values;
    QVector<int> m_counts;
    QVector<QColor> m_colors;
};

// ============================================================
//  HorizontalBarChartWidget — 类型分布水平柱状图
// ============================================================
class HorizontalBarChartWidget : public QWidget
{
    Q_OBJECT
public:
    explicit HorizontalBarChartWidget(QWidget* parent = nullptr);
    void setData(const QStringList& labels, const QVector<double>& values,
                 const QVector<QColor>& colors);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QStringList m_labels;
    QVector<double> m_values;
    QVector<QColor> m_colors;
};

// ============================================================
//  AnalyticsPage — 数据分析页面
// ============================================================
class AnalyticsPage : public BasePage
{
    Q_OBJECT
public:
    explicit AnalyticsPage(QWidget* parent = nullptr);

private:
    void buildUI();
    void setupStatCards();
    void setupTrendChart();
    void setupModelDistribution();
    void setupTypeDistribution();
    void setupDetailTable();

    StatCard* m_cardTotal;
    StatCard* m_cardSafety;
    StatCard* m_cardTokens;
    StatCard* m_cardLatency;
    QComboBox* m_rangeCombo;
    QTableWidget* m_detailTable;
};
