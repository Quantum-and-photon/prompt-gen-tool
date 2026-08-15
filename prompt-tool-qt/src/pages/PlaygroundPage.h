#pragma once

// PlaygroundPage.h — 提示词测试场：左侧配置 + 右侧对话

#include "BasePage.h"

#include <QComboBox>
#include <QSlider>
#include <QSpinBox>
#include <QTextEdit>
#include <QLineEdit>
#include <QPushButton>
#include <QLabel>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QStringList>

// 提示词测试场页面
class PlaygroundPage : public BasePage
{
    Q_OBJECT
public:
    explicit PlaygroundPage(QWidget* parent = nullptr);

private slots:
    void onBack();
    void onClear();
    void onSaveResult();
    void onSend();
    void onTemperatureChanged(int value);

private:
    void buildUI();
    QWidget* createLeftConfigPanel();
    QWidget* createRightChatPanel();
    void addMessageBubble(const QString& text, bool isUser);
    void updateStats(int tokens, double latencySec, double cost);

    // 配置区
    QComboBox* m_modelCombo;
    QSlider*   m_tempSlider;
    QLabel*    m_tempValue;
    QSpinBox*  m_maxTokenSpin;
    QTextEdit* m_systemPrompt;

    // 对话区
    QScrollArea* m_chatScroll;
    QVBoxLayout* m_chatLayout;
    QLineEdit*   m_inputEdit;
    QPushButton* m_sendBtn;

    // 统计
    QLabel* m_tokenStat;
    QLabel* m_latencyStat;
    QLabel* m_costStat;

    // 对话记录（用于导出）
    QStringList m_history;
};
