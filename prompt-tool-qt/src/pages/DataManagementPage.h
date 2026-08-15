#pragma once

// ============================================================
//  DataManagementPage.h — 数据管理页面
//  数据库备份 / 恢复 / 清理 / 压缩 / 导出
// ============================================================

#include "BasePage.h"

class QLabel;

// 数据管理页面
class DataManagementPage : public BasePage
{
    Q_OBJECT
public:
    explicit DataManagementPage(QWidget* parent = nullptr);

private slots:
    void onBackup();
    void onRestore();
    void onCleanupOld();
    void onCleanupAll();
    void onExportAll();
    void onExportPrompts();
    void onClearGenerations();
    void onResetDatabase();

private:
    void buildUI();
    void refreshData() override;
    QString formatFileSize(qint64 bytes) const;

    // 数据库概览
    QLabel* m_dbPathLabel = nullptr;
    QLabel* m_dbSizeLabel = nullptr;
    QLabel* m_promptCountLabel = nullptr;
    QLabel* m_genCountLabel = nullptr;
    QLabel* m_costLabel = nullptr;

    // 清理结果
    QLabel* m_cleanupResultLabel = nullptr;
};