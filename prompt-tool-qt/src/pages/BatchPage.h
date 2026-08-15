#pragma once

// BatchPage.h — 批量操作页面：左侧配置区 + 右侧任务列表（含进度条）

#include "BasePage.h"
#include <QWidget>

class QComboBox;
class QSlider;
class QSpinBox;
class QRadioButton;
class QButtonGroup;
class QTableWidget;
class QProgressBar;
class QLabel;

class BatchPage : public BasePage
{
    Q_OBJECT
public:
    explicit BatchPage(QWidget* parent = nullptr);

private slots:
    void onConcurrencyChanged(int value);
    void onTaskSelectionChanged();

private:
    void buildUI();
    void setupConfigPanel(QVBoxLayout* parentLayout);
    void setupTaskPanel(QVBoxLayout* parentLayout);

    // 配置区控件
    QButtonGroup* m_opGroup;
    QComboBox* m_modelCombo;
    QSlider* m_concurrencySlider;
    QLabel* m_concurrencyLabel;
    QSpinBox* m_timeoutSpin;
    QComboBox* m_formatCombo;

    // 任务列表区控件
    QTableWidget* m_taskTable;
    QProgressBar* m_totalProgress;
    QLabel* m_statLabel;
};
