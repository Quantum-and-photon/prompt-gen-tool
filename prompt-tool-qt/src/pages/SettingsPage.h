#pragma once

#include "BasePage.h"

#include <QListWidget>
#include <QComboBox>
#include <QLineEdit>
#include <QSlider>
#include <QSpinBox>
#include <QCheckBox>
#include <QTableWidget>
#include <QPushButton>
#include <QLabel>
#include <QStackedWidget>

#include "core/UpdateService.h"

// 设置页面 - 左侧分类导航 + 右侧分类面板切换
class SettingsPage : public BasePage
{
    Q_OBJECT
public:
    explicit SettingsPage(QWidget* parent = nullptr);

private slots:
    void onTestConnection();
    void onSave();
    void onReset();
    void onRestoreDefaults();
    void onCategoryChanged(int index);
    void onCheckUpdate();
    void onUpdateAvailable(const ReleaseInfo& info);
    void onUpdateCheckFinished(bool hasUpdate, const QString& message);

private:
    void buildUI();
    void loadConfig();
    QWidget* wrapInScroll(QWidget* panel);

    // 分类面板构建
    void buildGeneralPanel(QVBoxLayout* layout);
    void buildLlmPanel(QVBoxLayout* layout);
    void buildSecurityPanel(QVBoxLayout* layout);
    void buildInterfacePanel(QVBoxLayout* layout);
    void buildShortcutsPanel(QVBoxLayout* layout);
    void buildAboutPanel(QVBoxLayout* layout);

    // LLM 卡片构建
    void buildApiCard(QVBoxLayout* parent);
    void buildModelParamsCard(QVBoxLayout* parent);
    void buildAdvancedCard(QVBoxLayout* parent);
    void buildConnectedModels(QVBoxLayout* parent);
    void buildActionBar(QVBoxLayout* parent);

    QListWidget* m_navList = nullptr;
    QStackedWidget* m_contentStack = nullptr;

    // 通用设置
    QCheckBox* m_autoUpdateCheck = nullptr;
    QCheckBox* m_restoreLastPageCheck = nullptr;
    QCheckBox* m_autosaveCheck = nullptr;
    QComboBox* m_languageCombo = nullptr;

    // API 配置
    QComboBox* m_providerCombo = nullptr;
    QLineEdit* m_apiKeyEdit = nullptr;
    QLineEdit* m_baseUrlEdit = nullptr;
    QPushButton* m_testBtn = nullptr;

    // 模型参数
    QComboBox* m_modelCombo = nullptr;
    QSlider* m_tempSlider = nullptr;
    QLabel* m_tempValue = nullptr;
    QSpinBox* m_maxTokenSpin = nullptr;
    QSlider* m_topPSlider = nullptr;
    QLabel* m_topPValue = nullptr;
    QSpinBox* m_timeoutSpin = nullptr;

    // 高级设置
    QSpinBox* m_retrySpin = nullptr;
    QCheckBox* m_streamCheck = nullptr;
    QCheckBox* m_proxyCheck = nullptr;
    QLineEdit* m_proxyHostEdit = nullptr;
    QSpinBox* m_proxyPortSpin = nullptr;
    QComboBox* m_logLevelCombo = nullptr;

    // 已连接模型
    QTableWidget* m_modelsTable = nullptr;

    // 软件更新（关于面板）
    QPushButton* m_checkUpdateBtn = nullptr;
    QLabel* m_updateStatusLbl = nullptr;
    ReleaseInfo m_pendingRelease;
    bool m_updateFromSettings = false;
};
