#pragma once

// ReasoningPage.h — 推理分析页面：提示词原文 + LLM 推理过程 + 潜在问题 / 修复建议 / 优化评分

#include "BasePage.h"

class QTextEdit;
class QListWidget;
class QProgressBar;
class QPushButton;
class QVBoxLayout;
class QHBoxLayout;

class ReasoningPage : public BasePage
{
    Q_OBJECT
public:
    explicit ReasoningPage(QWidget* parent = nullptr);

private slots:
    void onBack();
    void onReReason();
    void onApplyFix();
    void onSaveNote();

private:
    void buildUI();
    void buildTopBar(QVBoxLayout* parent);
    void buildLeftArea(QHBoxLayout* root);
    void buildRightPanel(QHBoxLayout* root);
    void buildBottomBar(QVBoxLayout* parent);
    void addIssueItem(QListWidget* list, const QString& text, const QString& severity);
    QProgressBar* addScoreRow(QVBoxLayout* parent, const QString& name, int value);

    QTextEdit* m_promptView = nullptr;
    QTextEdit* m_reasoningView = nullptr;
    QListWidget* m_issuesList = nullptr;
    QListWidget* m_fixesList = nullptr;
    QProgressBar* m_clarityBar = nullptr;
    QProgressBar* m_completenessBar = nullptr;
    QProgressBar* m_executabilityBar = nullptr;
};
