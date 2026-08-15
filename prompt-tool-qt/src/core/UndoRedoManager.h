#pragma once

// ============================================================
//  UndoRedoManager.h — 撤销/重做管理器 (C-06 修复)
//  基于 QUndoStack 的单例，提供全局撤销/重做能力，
//  并预定义提示词编辑与文本插入两类命令。
// ============================================================

#include <QObject>
#include <QString>
#include <QUndoStack>
#include <QUndoCommand>

class QTextEdit;

// 提示词编辑命令：通过 DatabaseManager 更新提示词内容
class PromptEditCommand : public QUndoCommand
{
public:
    PromptEditCommand(const QString& promptId,
                      const QString& oldContent,
                      const QString& newContent);

    void undo() override;
    void redo() override;

private:
    QString m_promptId;
    QString m_oldContent;
    QString m_newContent;
    bool m_firstRun = true;   // 首次 redo 由调用方已应用，跳过
};

// 文本插入命令：替换 QTextEdit 的全部文本
class TextInsertCommand : public QUndoCommand
{
public:
    TextInsertCommand(QTextEdit* editor,
                      const QString& oldText,
                      const QString& newText,
                      const QString& description);

    void undo() override;
    void redo() override;

private:
    QTextEdit* m_editor;
    QString m_oldText;
    QString m_newText;
    bool m_firstRun = true;
};

class UndoRedoManager : public QObject
{
    Q_OBJECT
public:
    static UndoRedoManager& instance();

    // 获取 undo 栈
    QUndoStack* stack();

    // 压入命令
    void push(QUndoCommand* cmd);

    bool canUndo() const;
    bool canRedo() const;
    void undo();
    void redo();
    void clear();   // 清空栈

    QString undoText() const;
    QString redoText() const;

signals:
    void undoStackChanged();
    void canUndoChanged(bool can);
    void canRedoChanged(bool can);

private:
    UndoRedoManager();
    UndoRedoManager(const UndoRedoManager&) = delete;
    UndoRedoManager& operator=(const UndoRedoManager&) = delete;

    QUndoStack* m_stack;
};