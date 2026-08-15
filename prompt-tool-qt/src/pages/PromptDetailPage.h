#pragma once

// PromptDetailPage.h — 提示词详情：左侧主信息 + 右侧信息面板

#include "BasePage.h"

#include <QLabel>
#include <QTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

// 提示词详情页面
class PromptDetailPage : public BasePage
{
    Q_OBJECT
public:
    explicit PromptDetailPage(QWidget* parent = nullptr);

private slots:
    void onBack();
    void onEdit();
    void onDelete();
    void onTest();
    void onPreview();
    void onVersionHistory();
    void onCopy();

private:
    void buildUI();
    QWidget* createLeftMainPanel();
    QWidget* createRightInfoPanel();
    void buildBasicInfoCard(QVBoxLayout* parent);
    void buildContentCard(QVBoxLayout* parent);
    void buildVersionInfoCard(QVBoxLayout* parent);
    void buildSafetyCard(QVBoxLayout* parent);
    void buildUsageCard(QVBoxLayout* parent);
    void buildCompatibilityCard(QVBoxLayout* parent);

    // 左侧主信息
    QLabel*   m_nameLabel;
    QLabel*   m_descLabel;
    QTextEdit* m_contentEdit;
    QLabel*   m_versionLabel;
    QLabel*   m_createdLabel;
    QLabel*   m_modifiedLabel;
};
