#pragma once

// TemplatesPage.h — 格式模板编辑页面：左侧模板列表 + 右侧编辑器 / 变量表

#include "BasePage.h"

class QListWidget;
class QTextEdit;
class QTableWidget;
class QSplitter;
class QPushButton;
class QVBoxLayout;
class QHBoxLayout;

class TemplatesPage : public BasePage
{
    Q_OBJECT
public:
    explicit TemplatesPage(QWidget* parent = nullptr);

private slots:
    void onBack();
    void onSave();
    void onPreview();
    void onNewVariable();
    void onValidate();
    void onExport();
    void onTemplateSelected(int row);

private:
    void buildUI();
    void buildTopBar(QVBoxLayout* parent);
    void buildLeftList(QHBoxLayout* root);
    void buildRightEditor(QHBoxLayout* root);
    void buildBottomBar(QVBoxLayout* parent);
    void loadTemplate(int row);

    QListWidget* m_templatesList = nullptr;
    QTextEdit* m_templateEditor = nullptr;
    QTableWidget* m_variablesTable = nullptr;
};
