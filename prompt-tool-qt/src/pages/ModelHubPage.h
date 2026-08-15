#pragma once

// ModelHubPage.h — 模型广场：搜索 + 提供商筛选 + 模型卡片网格（2 列）
//                 + 模型能力对比表

#include "BasePage.h"

class QButtonGroup;
class QLineEdit;
class QTableWidget;
class QGridLayout;

class ModelHubPage : public BasePage
{
    Q_OBJECT
public:
    explicit ModelHubPage(QWidget* parent = nullptr);

private slots:
    void onAddModel();
    void onRefresh();
    void onProviderClicked(int id);

private:
    void buildUI();
    void buildHeader(QVBoxLayout* parent);
    void buildModelGrid(QVBoxLayout* parent);
    void buildCompareTable(QVBoxLayout* parent);
    void rebuildModelGrid();

    QButtonGroup* m_providerGroup = nullptr;
    QLineEdit* m_search = nullptr;
    QTableWidget* m_compare = nullptr;
    QGridLayout* m_modelGrid = nullptr;
};
