#pragma once

// NotesPage.h — 笔记编辑页面：左侧笔记列表 + 右侧编辑区（标题 / 分类 / 标签 / 内容）

#include "BasePage.h"

class QListWidget;
class QLineEdit;
class QComboBox;
class QTextEdit;
class QPushButton;
class QLabel;
class QFrame;
class QVBoxLayout;
class QHBoxLayout;

class NotesPage : public BasePage
{
    Q_OBJECT
public:
    explicit NotesPage(QWidget* parent = nullptr);

private slots:
    void onBack();
    void onSave();
    void onDelete();
    void onAddTag();
    void onNoteSelected(int row);
    void onContentChanged();

private:
    void buildUI();
    void buildTopBar(QVBoxLayout* parent);
    void buildLeftList(QHBoxLayout* root);
    void buildRightEditor(QHBoxLayout* root);
    void buildInfoBar(QVBoxLayout* parent);
    void addTagPill(const QString& text);
    void refreshWordCount();

    QListWidget* m_notesList = nullptr;
    QLineEdit* m_titleEdit = nullptr;
    QComboBox* m_categoryCombo = nullptr;
    QLineEdit* m_tagInput = nullptr;
    QPushButton* m_addTagBtn = nullptr;
    QFrame* m_tagsContainer = nullptr;
    QTextEdit* m_contentEdit = nullptr;
    QLabel* m_createTimeLbl = nullptr;
    QLabel* m_modifyTimeLbl = nullptr;
    QLabel* m_wordCountLbl = nullptr;
};
