#pragma once

// ============================================================
//  RecycleBinPage.h — 回收站页面
//  管理已归档（软删除）的提示词，支持恢复和永久删除
// ============================================================

#include "BasePage.h"
#include "core/DataModels.h"

#include <QList>

class QTableWidget;
class StatCard;
class QLabel;
class QPoint;

// 回收站页面
class RecycleBinPage : public BasePage
{
    Q_OBJECT
public:
    explicit RecycleBinPage(QWidget* parent = nullptr);

private slots:
    void onClearAll();
    void onContextMenu(const QPoint& pos);

private:
    void buildUI();
    void refreshData() override;
    void populateTable(const QList<Prompt>& prompts);
    void restorePrompt(const QString& id);
    void purgePrompt(const QString& id);
    QWidget* createActionButtons(const QString& promptId);

    QTableWidget* m_table = nullptr;
    StatCard* m_statArchived = nullptr;
    QLabel* m_emptyLabel = nullptr;
    QList<Prompt> m_archived;
};