#pragma once

// ExportCenterPage.h — 导出中心：统计卡片 + 左侧配置区（范围/格式/选项）
//                     + 右侧格式预览 + 导出历史表格

#include "BasePage.h"
#include "core/DataModels.h"

class QButtonGroup;
class QTextEdit;
class QTableWidget;
class QLabel;

class ExportCenterPage : public BasePage
{
    Q_OBJECT
public:
    explicit ExportCenterPage(QWidget* parent = nullptr);

private slots:
    void onExport();
    void onCancel();
    void onScopeChanged(int id);
    void onFormatClicked(int id);
    void onExportCompleted(const QString& filePath, bool success);

private:
    void buildUI();
    void buildHeader(QVBoxLayout* parent);
    void buildLeftConfig(QHBoxLayout* root);
    void buildRightArea(QHBoxLayout* root);
    QWidget* createFormatCard(const QString& icon, const QString& name,
                              const QString& desc, const QString& size,
                              int id, bool selected);
    void setupPreview(QVBoxLayout* cardLayout);
    void setupHistory(QVBoxLayout* cardLayout);
    void refreshData();
    void updatePreview();
    void updateEstimate();
    QString currentFormatString() const;
    QString currentFormatName() const;
    QList<Prompt> currentScopePrompts() const;
    void addHistoryEntry(const QString& fileName, const QString& format,
                         int count, const QString& size, bool success);

    QButtonGroup* m_scopeGroup = nullptr;
    QButtonGroup* m_formatGroup = nullptr;
    QTextEdit* m_preview = nullptr;
    QTableWidget* m_history = nullptr;
    QLabel* m_estimateLabel = nullptr;
    QLabel* m_statusLabel = nullptr;
};
