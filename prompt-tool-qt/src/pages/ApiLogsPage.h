#pragma once

// ApiLogsPage.h — API 日志页面：统计条 + 日志表格 + 详情面板 + 分页

#include "BasePage.h"
#include <QWidget>

class QComboBox;
class QTableWidget;
class QTextEdit;
class QPushButton;
class QLabel;
class QHBoxLayout;

class ApiLogsPage : public BasePage
{
    Q_OBJECT
public:
    explicit ApiLogsPage(QWidget* parent = nullptr);

private slots:
    void onLogSelectionChanged();
    void onToggleDetail();

private:
    void buildUI();
    void setupStatBar();
    void setupLogTable();
    void setupDetailPanel();
    void setupPagination();

    // 顶部筛选
    QComboBox* m_filterStatus;
    QComboBox* m_filterModel;
    QComboBox* m_filterTime;

    // 表格与详情
    QTableWidget* m_logTable;
    QTextEdit* m_requestHeaders;
    QTextEdit* m_requestBody;
    QTextEdit* m_responseBody;
    QPushButton* m_toggleDetailBtn;
    bool m_detailExpanded;

    // 分页
    QLabel* m_pageLabel;
    QHBoxLayout* m_pageBarLayout;
    int m_currentPage;
};
