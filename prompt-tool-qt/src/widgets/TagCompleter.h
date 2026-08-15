#pragma once

// ============================================================
//  TagCompleter.h — L-12 标签自动补全组件
//  输入标签时提供已有标签的自动补全，已选标签以 pill 形式展示
// ============================================================

#include <QWidget>
#include <QLineEdit>
#include <QCompleter>
#include <QStringList>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QFrame>

#include "core/BrandTokens.h"
#include "core/IconLoader.h"

// 标签自动补全组件
class TagCompleter : public QWidget
{
    Q_OBJECT
public:
    explicit TagCompleter(QWidget* parent = nullptr);

    // 设置可用标签列表（用于补全下拉）
    void setTags(const QStringList& tags);

    // 设置当前已选标签
    void setCurrentTags(const QStringList& tags);

    // 获取当前标签列表
    QStringList currentTags() const;

    // 设置占位提示
    void setPlaceholder(const QString& text);

signals:
    void tagsChanged(const QStringList& tags);
    void tagAdded(const QString& tag);
    void tagRemoved(const QString& tag);

private slots:
    void onReturnPressed();
    void onTextChanged(const QString& text);

private:
    void addTag(const QString& rawTag);
    void removeTag(const QString& tag);
    void rebuildPills();
    QFrame* createPill(const QString& tag);

    QHBoxLayout* m_flowLayout = nullptr;
    QLineEdit*   m_input      = nullptr;
    QCompleter*  m_completer  = nullptr;

    QStringList m_availableTags;   // 可补全的标签集合
    QStringList m_currentTags;     // 已选标签
};