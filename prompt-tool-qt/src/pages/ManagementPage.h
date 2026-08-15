#pragma once

#include "BasePage.h"
#include <QTreeWidget>
#include <QTableWidget>
#include <QLineEdit>
#include <QComboBox>
#include <QLabel>
#include <QVBoxLayout>

class StatCard;

// 提示词管理页面
class ManagementPage : public BasePage
{
    Q_OBJECT
public:
    explicit ManagementPage(QWidget* parent = nullptr);

private slots:
    void onCategoryChanged();
    void onPromptSelected(int row, int column);
    void onNewPrompt();
    void onImport();
    void onSearchChanged(const QString& text);
    void onContextMenu(const QPoint& pos);
    void onCtxEdit();
    void onCtxDuplicate();
    void onCtxDelete();
    void onCtxToggleFavorite();
    void onCtxExport();
    void onCtxTest();

private:
    void buildUI();
    void buildStatsBar();
    void buildActionBar();
    void buildMainArea();
    void buildCategoryTree();
    void buildPromptTable();
    void buildDetailPanel();
    void populatePromptTable();
    void updateDetailPanel(int row);
    void refreshData() override;
    QWidget* createRowActions(int row);

    // 顶部统计
    StatCard* m_cardTotal;
    StatCard* m_cardFavorited;
    StatCard* m_cardPending;

    // 操作栏
    QLineEdit* m_searchEdit;
    QComboBox* m_typeFilter;

    // 三栏主区
    QTreeWidget* m_categoryTree;
    QTableWidget* m_promptTable;

    // 右侧详情预览
    QLabel* m_detailName;
    QLabel* m_detailDesc;
    QVBoxLayout* m_detailTagsLayout;
    QLabel* m_detailUsage;
    QLabel* m_detailCreated;
    QWidget* m_detailTagsContainer;

    // 当前搜索文本
    QString m_searchText;
};
