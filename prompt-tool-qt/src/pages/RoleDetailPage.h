#pragma once

// RoleDetailPage.h — 角色详情：角色信息 + 配置区 + 关联提示词 + 底部操作

#include "BasePage.h"

#include <QLabel>
#include <QTextEdit>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QComboBox>
#include <QString>

// 角色详情页面
class RoleDetailPage : public BasePage
{
    Q_OBJECT
public:
    explicit RoleDetailPage(QWidget* parent = nullptr);

private slots:
    void onBack();
    void onUseRole();
    void onEdit();
    void onDelete();

private:
    void buildUI();
    void buildTopBar(QVBoxLayout* parent);
    void buildRoleInfoCard(QVBoxLayout* parent);
    void buildRoleConfigCard(QVBoxLayout* parent);
    void buildAssociatedPromptsCard(QVBoxLayout* parent);
    void buildBottomBar(QVBoxLayout* parent);
    void populatePromptsTable();

    // 真实数据加载
    void refreshRoles();
    void loadRoleDetail();

    QLabel*      m_roleNameLabel;
    QLabel*      m_roleDescLabel;
    QTextEdit*   m_systemPromptEdit;
    QLabel*      m_tempLabel;
    QLabel*      m_maxTokenLabel;
    QLabel*      m_topPLabel;
    QTableWidget* m_promptsTable;

    QComboBox*   m_roleCombo = nullptr;
    QLabel*      m_promptsCountLabel = nullptr;
    QHBoxLayout* m_capLayout = nullptr;
    QString      m_currentRoleId;
};
