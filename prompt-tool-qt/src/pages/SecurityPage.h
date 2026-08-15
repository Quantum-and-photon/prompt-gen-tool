#pragma once

#include "BasePage.h"
#include <QTableWidget>
#include <QLabel>

class QPlainTextEdit;
class QGridLayout;

// 圆形安全评分仪表盘 — 用 QPainter 在 paintEvent 中绘制
class ScoreGaugeWidget : public QWidget
{
    Q_OBJECT
public:
    explicit ScoreGaugeWidget(int score, QWidget* parent = nullptr);
    void setScore(int score);

    QSize sizeHint() const override { return QSize(180, 180); }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    int m_score;
};

// 安全检查页面
class SecurityPage : public BasePage
{
    Q_OBJECT
public:
    explicit SecurityPage(QWidget* parent = nullptr);

private slots:
    void onCheckAll();
    void onExportReport();
    void onAutoFix();

private:
    void buildUI();
    void buildScoreCard();
    void buildDimensionCards();
    void buildProblemTable();
    void buildBottomBar();
    void buildContentInput();
    void refreshData();
    QFrame* createDimensionCard(const QString& iconName, const QString& name,
                                int score, const QString& statusType,
                                const QString& statusText, const QString& desc);

    ScoreGaugeWidget* m_gauge;
    QTableWidget* m_problemTable;
    QPlainTextEdit* m_contentEdit = nullptr;
    QGridLayout* m_dimensionGrid = nullptr;
    QLabel* m_scoreValueLabel = nullptr;
    QLabel* m_levelTag = nullptr;
    QLabel* m_descLabel = nullptr;
    QLabel* m_passedVal = nullptr;
    QLabel* m_riskVal = nullptr;
    QLabel* m_defectVal = nullptr;
    QLabel* m_problemCount = nullptr;
};
