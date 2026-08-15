#pragma once

// ============================================================
//  EmptyState.h — 统一空状态占位组件 (L-17 修复)
//  垂直居中布局：图标(48x48) → 标题(16px 粗体) → 描述(13px muted)
//  → 可选行动按钮，整体背景透明
// ============================================================

#include <QWidget>
#include <QString>

class QLabel;
class QPushButton;
class QVBoxLayout;

class EmptyState : public QWidget
{
    Q_OBJECT
public:
    explicit EmptyState(const QString& icon,
                        const QString& title,
                        const QString& description,
                        QWidget* parent = nullptr);

    // 设置图标名（通过 IconLoader 加载，颜色为 MutedForeground）
    void setIcon(const QString& icon);
    void setTitle(const QString& title);
    void setDescription(const QString& desc);
    // 设置行动按钮文字，空串则隐藏按钮
    void setActionText(const QString& text);

signals:
    // 行动按钮被点击
    void actionTriggered();

private:
    void setupUi();
    void applyStyle();

    QLabel* m_iconLabel;
    QLabel* m_titleLabel;
    QLabel* m_descLabel;
    QPushButton* m_actionButton;
    QVBoxLayout* m_mainLayout;
    QString m_iconName;
};