#pragma once

// ============================================================
//  ConnectionDiagnosticsPage.h — 连接诊断页面
//  检测前端、后端、大模型三组连接状态
//  支持一键检测所有项目 + 排错面板显示错误详情
// ============================================================

#include "BasePage.h"

#include <QString>
#include <QStringList>
#include <QList>
#include <QMap>
#include <QDateTime>

class QTreeWidget;
class QTreeWidgetItem;
class QTextEdit;
class QPushButton;
class QLabel;
class QProgressBar;

// 单个诊断项的状态
enum class DiagState
{
    Idle,       // 未检测
    Checking,   // 检测中
    Pass,       // 通过
    Warning,    // 警告
    Fail        // 失败
};

// 诊断项定义
struct DiagItem
{
    QString id;             // 唯一标识
    QString category;       // 分类: frontend / backend / llm
    QString name;           // 显示名称
    QString description;    // 描述
    DiagState state = DiagState::Idle;
    QString detail;         // 检测结果详情
    QString errorMessage;   // 错误信息（失败时）
    qint64 durationMs = 0;  // 检测耗时
};

class ConnectionDiagnosticsPage : public BasePage
{
    Q_OBJECT
public:
    explicit ConnectionDiagnosticsPage(QWidget* parent = nullptr);

private slots:
    void onCheckAll();
    void onClearResults();
    void onCheckItem(QTreeWidgetItem* item, int column);

private:
    void buildUI();
    void refreshData() override;

    // 初始化诊断项列表
    void initDiagItems();

    // 执行单个检测
    void runCheck(DiagItem& item);
    void runFrontendCheck(DiagItem& item);
    void runBackendCheck(DiagItem& item);
    void runLLMCheck(DiagItem& item);

    // 更新 UI 显示
    void updateTreeItem(const DiagItem& item);
    void updateSummaryCards();
    void appendToErrorLog(const QString& category, const QString& itemName,
                          const QString& error, const QString& detail);

    // 辅助
    QString stateToString(DiagState s) const;
    QString stateColor(DiagState s) const;
    QString stateIcon(DiagState s) const;

    // ---- 数据 ----
    QList<DiagItem> m_items;

    // ---- UI ----
    QTreeWidget* m_tree = nullptr;
    QTextEdit* m_errorLog = nullptr;
    QPushButton* m_checkAllBtn = nullptr;
    QPushButton* m_clearBtn = nullptr;
    QProgressBar* m_progress = nullptr;

    // 汇总标签
    QLabel* m_summaryFrontend = nullptr;
    QLabel* m_summaryBackend = nullptr;
    QLabel* m_summaryLLM = nullptr;
    QLabel* m_summaryTotal = nullptr;

    // 树节点映射 (id -> item)
    QMap<QString, QTreeWidgetItem*> m_treeItems;
    QMap<QString, QTreeWidgetItem*> m_categoryNodes;

    bool m_checking = false;
};
