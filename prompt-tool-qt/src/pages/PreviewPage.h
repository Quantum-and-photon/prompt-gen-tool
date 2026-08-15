#pragma once

#include "BasePage.h"

#include <QTabWidget>
#include <QTextBrowser>
#include <QPlainTextEdit>
#include <QLabel>
#include <QPushButton>

// 提示词预览页面 — 左侧渲染预览 + 右侧元数据/模型/安全信息面板
class PreviewPage : public BasePage
{
    Q_OBJECT
public:
    explicit PreviewPage(QWidget* parent = nullptr);

private slots:
    void onBack();
    void onCopy();
    void onExport();
    void onSecurityCheck();
    void onReasoning();
    void onAddNote();
    void onEdit();
    void onTest();

private:
    void buildUI();
    void buildTopBar(QVBoxLayout* parent);
    void buildPreviewArea(QVBoxLayout* parent);
    void buildInfoPanel(QVBoxLayout* parent);
    void addInfoRow(QVBoxLayout* parent, const QString& label, const QString& value);

    // 顶部操作栏
    QPushButton* m_backBtn = nullptr;
    QPushButton* m_copyBtn = nullptr;
    QPushButton* m_exportBtn = nullptr;

    // 预览区
    QTabWidget* m_tabs = nullptr;
    QTextBrowser* m_preview = nullptr;
    QPlainTextEdit* m_rawView = nullptr;
    QPlainTextEdit* m_markdownView = nullptr;
    QPlainTextEdit* m_jsonView = nullptr;

    // 底部信息栏
    QLabel* m_charCount = nullptr;
    QLabel* m_tokenEst = nullptr;
    QLabel* m_costEst = nullptr;
};
