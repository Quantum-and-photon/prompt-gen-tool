#pragma once

// HistoryPage.h — 生成历史：筛选 + 统计 + 时间线

#include "BasePage.h"
#include "core/DataModels.h"

#include <QLineEdit>
#include <QComboBox>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QLabel>
#include <QList>

class StatCard;

// 生成历史页面
class HistoryPage : public BasePage
{
    Q_OBJECT
public:
    explicit HistoryPage(QWidget* parent = nullptr);

private slots:
    void onBack();
    void onExport();
    void onClear();
    void onDateRangeChanged();
    void onSearchChanged(const QString& text);

private:
    void buildUI();
    void buildTopBar(QVBoxLayout* parent);
    void buildFilterBar(QVBoxLayout* parent);
    void buildStatsBar(QVBoxLayout* parent);
    void buildTimeline(QVBoxLayout* parent);
    void refreshData() override;
    void rebuildTimeline();
    QWidget* createHistoryItem(const QString& time, const QString& statusColor,
                                const QString& title, const QString& modelTag,
                                const QString& modelTagType, const QString& summary,
                                const QString& tokens);

    // 顶部
    QLineEdit* m_searchEdit;

    // 筛选
    QComboBox* m_modelCombo;
    QComboBox* m_typeCombo;

    // 统计
    StatCard* m_cardTotal;
    StatCard* m_cardToday;
    StatCard* m_cardModel;
    StatCard* m_cardDuration;

    // 时间线
    QScrollArea* m_timelineScroll;
    QVBoxLayout* m_timelineLayout;

    // 当前所有记录 (用于搜索过滤)
    QList<GenerationRecord> m_allRecords;
    QString m_searchText;
};
