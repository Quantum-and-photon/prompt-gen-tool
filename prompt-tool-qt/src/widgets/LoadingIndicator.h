#pragma once

// ============================================================
//  LoadingIndicator.h — 加载状态指示器组件
//  绘制 indigo 色旋转圆圈动画，支持半透明遮罩覆盖父组件。
// ============================================================

#include <QWidget>
#include <QString>

class QTimer;

class LoadingIndicator : public QWidget
{
    Q_OBJECT
public:
    explicit LoadingIndicator(QWidget* parent = nullptr);

    // 开始旋转动画
    void start();
    // 停止动画
    void stop();
    // 是否正在运行
    bool isRunning() const;
    // 设置加载文本
    void setText(const QString& text);

    // 在父组件上显示半透明遮罩 + 旋转指示器
    static void showOverlay(QWidget* parent, const QString& text = QStringLiteral("加载中..."));
    // 隐藏遮罩
    static void hideOverlay(QWidget* parent);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QTimer* m_timer = nullptr;
    int m_angle = 0;
    QString m_text;
};