#include "core/UndoRedoManager.h"
#include "core/DatabaseManager.h"
#include "core/DataModels.h"

#include <QTextEdit>
#include <QDateTime>

// ============================================================
//  PromptEditCommand
// ============================================================
PromptEditCommand::PromptEditCommand(const QString& promptId,
                                     const QString& oldContent,
                                     const QString& newContent)
    : m_promptId(promptId)
    , m_oldContent(oldContent)
    , m_newContent(newContent)
{
    setText(QStringLiteral("编辑提示词内容"));
}

void PromptEditCommand::undo()
{
    // 恢复旧内容
    Prompt p = DatabaseManager::instance().getPrompt(m_promptId);
    if (!p.id.isEmpty()) {
        p.content = m_oldContent;
        p.updatedAt = QDateTime::currentDateTime();
        DatabaseManager::instance().updatePrompt(p);
    }
}

void PromptEditCommand::redo()
{
    if (m_firstRun) {
        // 首次入栈时调用方已应用新内容，跳过避免重复
        m_firstRun = false;
        return;
    }
    // 应用新内容
    Prompt p = DatabaseManager::instance().getPrompt(m_promptId);
    if (!p.id.isEmpty()) {
        p.content = m_newContent;
        p.updatedAt = QDateTime::currentDateTime();
        DatabaseManager::instance().updatePrompt(p);
    }
}

// ============================================================
//  TextInsertCommand
// ============================================================
TextInsertCommand::TextInsertCommand(QTextEdit* editor,
                                     const QString& oldText,
                                     const QString& newText,
                                     const QString& description)
    : m_editor(editor)
    , m_oldText(oldText)
    , m_newText(newText)
{
    setText(description.isEmpty() ? QStringLiteral("文本编辑") : description);
}

void TextInsertCommand::undo()
{
    if (m_editor) m_editor->setPlainText(m_oldText);
}

void TextInsertCommand::redo()
{
    if (m_firstRun) {
        // 首次入栈时调用方已应用新文本，跳过避免重复
        m_firstRun = false;
        return;
    }
    if (m_editor) m_editor->setPlainText(m_newText);
}

// ============================================================
//  UndoRedoManager
// ============================================================
UndoRedoManager& UndoRedoManager::instance()
{
    static UndoRedoManager inst;
    return inst;
}

UndoRedoManager::UndoRedoManager()
    : m_stack(new QUndoStack(this))
{
    connect(m_stack, &QUndoStack::indexChanged, this, &UndoRedoManager::undoStackChanged);
    connect(m_stack, &QUndoStack::canUndoChanged, this, &UndoRedoManager::canUndoChanged);
    connect(m_stack, &QUndoStack::canRedoChanged, this, &UndoRedoManager::canRedoChanged);
}

QUndoStack* UndoRedoManager::stack() { return m_stack; }

void UndoRedoManager::push(QUndoCommand* cmd) { m_stack->push(cmd); }

bool UndoRedoManager::canUndo() const { return m_stack->canUndo(); }
bool UndoRedoManager::canRedo() const { return m_stack->canRedo(); }

void UndoRedoManager::undo() { m_stack->undo(); }
void UndoRedoManager::redo() { m_stack->redo(); }
void UndoRedoManager::clear() { m_stack->clear(); }

QString UndoRedoManager::undoText() const { return m_stack->undoText(); }
QString UndoRedoManager::redoText() const { return m_stack->redoText(); }