#pragma once

// SearchPage.h — 搜索页面：大搜索框 + 类型/时间/模型筛选栏 + 结果表格 + 热门搜索卡片

#include "BasePage.h"
#include <QTableWidget>
#include <QLineEdit>
#include <QComboBox>
#include <QListWidget>
#include <QLabel>

class QPushButton;
class QButtonGroup;

class SearchPage : public BasePage
{
    Q_OBJECT
public:
    explicit SearchPage(QWidget* parent = nullptr);

    // 从外部（如 TopBar 搜索）传入搜索文本并立即搜索
    void setSearchText(const QString& text);

private slots:
    void onSearch();
    void onTypeFilterClicked(int id);
    void onResultSelected(int row, int column);

private:
    void buildUI();
    void buildSearchBar(QVBoxLayout* parent);
    void buildFilterBar(QVBoxLayout* parent);
    void buildMainArea(QVBoxLayout* parent);
    void buildResultTable(QVBoxLayout* parent);
    void buildHotSearchCard(QHBoxLayout* root);
    void buildStatsBar(QVBoxLayout* parent);
    void populateResults();
    QLabel* createSnippetLabel(const QString& snippet, const QString& keyword);

    QLineEdit*   m_searchEdit  = nullptr;
    QPushButton* m_searchBtn   = nullptr;
    QButtonGroup* m_typeGroup  = nullptr;
    QComboBox*   m_timeCombo   = nullptr;
    QComboBox*   m_modelCombo  = nullptr;
    QTableWidget* m_resultTable = nullptr;
    QListWidget* m_hotList     = nullptr;
    QLabel*      m_statsLabel  = nullptr;

    QString m_keyword = QStringLiteral("提示词");
};
