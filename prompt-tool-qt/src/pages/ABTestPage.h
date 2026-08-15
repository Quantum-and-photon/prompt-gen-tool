#pragma once

// ============================================================
//  ABTestPage.h — A/B 测试管理页面
//  管理同一提示词在不同参数/模型下的并排对比测试
// ============================================================

#include "BasePage.h"
#include "core/ABTestService.h"

#include <QList>

class QTableWidget;
class QComboBox;
class QLineEdit;
class QLabel;
class QDialog;
class QPoint;

// A/B 测试管理页面
class ABTestPage : public BasePage
{
    Q_OBJECT
public:
    explicit ABTestPage(QWidget* parent = nullptr);

private slots:
    void onRefresh();
    void onSearchChanged(const QString& text);
    void onFilterChanged();
    void onContextMenu(const QPoint& pos);

private:
    void buildUI();
    void refreshData() override;
    void populateTable();
    QWidget* createActionButtons(const QString& testId);
    void showDetailDialog(const QString& testId);
    QWidget* buildVariantCard(const ABTestVariant& variant, const QString& winnerId,
                              const QString& testId, QDialog* dialogParent);
    void deleteTest(const QString& testId);
    QString winnerLabel(const ABTest& test) const;

    QTableWidget* m_table = nullptr;
    QLineEdit* m_searchEdit = nullptr;
    QComboBox* m_filterCombo = nullptr;
    QLabel* m_emptyLabel = nullptr;
    QList<ABTest> m_tests;
    QString m_searchText;
};
