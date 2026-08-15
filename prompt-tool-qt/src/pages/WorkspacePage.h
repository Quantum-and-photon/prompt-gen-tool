#pragma once

// WorkspacePage.h — 主工作台页面：左侧配置区 + 右侧提示词编辑区

#include "BasePage.h"
#include <QWidget>

class QComboBox;
class QSlider;
class QSpinBox;
class QTextEdit;
class QPushButton;
class QLabel;
class QButtonGroup;

struct GenerationResult;

class WorkspacePage : public BasePage
{
    Q_OBJECT
public:
    explicit WorkspacePage(QWidget* parent = nullptr);

private slots:
    void onGenerate();
    void onSecurityCheck();
    void onCopy();
    void onSaveNote();
    void onPreview();
    void onReasoning();
    void onTemperatureChanged(int value);
    void onTypeChanged(int id);

    // LLM 异步回调
    void onLlmStarted();
    void onLlmChunkReceived(const QString& chunk);
    void onLlmFinished(const GenerationResult& result);
    void onLlmFailed(const QString& error);

private:
    void buildUI();
    void loadRolesFromDb();
    void loadModelDefaults();
    QWidget* createLeftPanel();
    QWidget* createRightPanel();
    QPushButton* createTypeButton(const QString& text, int id);

    // 左侧控件
    QComboBox* m_modelCombo;
    QComboBox* m_roleCombo;
    QButtonGroup* m_typeGroup;
    QSlider* m_tempSlider;
    QLabel* m_tempValue;
    QSpinBox* m_maxTokenSpin;
    QPushButton* m_generateBtn;
    QPushButton* m_securityBtn;

    // 右侧控件
    QTextEdit* m_systemPrompt;
    QTextEdit* m_userInput;
    QTextEdit* m_result;

    // 生成状态
    bool m_generating;
    QString m_accumulatedOutput;
    QString m_currentRoleSystemPrompt;  // 当前选中角色的系统提示词
};
