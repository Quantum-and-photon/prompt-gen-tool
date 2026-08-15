#pragma once

// ComparePage.h — 提示词对比分析：A/B 下拉 + 差异高亮内容 + 指标对比卡片 + 推荐结果

#include "BasePage.h"
#include <QComboBox>
#include <QLabel>

class QPushButton;
class QSplitter;
class QFrame;

class ComparePage : public BasePage
{
    Q_OBJECT
public:
    explicit ComparePage(QWidget* parent = nullptr);

private slots:
    void onCompare();

private:
    void buildUI();
    void buildTopBar(QVBoxLayout* parent);
    void buildLegend(QVBoxLayout* parent);
    void buildCompareArea(QVBoxLayout* parent);
    void buildResultCards(QVBoxLayout* parent);
    void populateCompare();
    void populateResults();
    QWidget* buildCompareSide(const QString& name, int score, const QString& html,
                              const QString& accentColor);
    QFrame* buildMetricCard(const QString& title, int valueA, int valueB, bool higherBetter);
    QString buildPromptHtmlA();
    QString buildPromptHtmlB();

    QComboBox*   m_comboA     = nullptr;
    QComboBox*   m_comboB     = nullptr;
    QPushButton* m_compareBtn = nullptr;
    QFrame*      m_compareContainer = nullptr;
    QFrame*      m_resultContainer  = nullptr;
};
