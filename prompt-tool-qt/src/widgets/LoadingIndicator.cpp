#include "LoadingIndicator.h"
#include "core/BrandTokens.h"

#include <QPainter>
#include <QTimer>
#include <QVBoxLayout>
#include <QPaintEvent>
#include <QConicalGradient>
#include <QBrush>
#include <QFont>
#include <QRectF>
#include <QDebug>

// ============================================================
//  LoadingIndicator.cpp — 加载状态指示器实现
// ============================================================

namespace {
    // 遮罩容器对象名，用于查找与清理
    const char* kOverlayName = "LoadingOverlayContainer";
}

LoadingIndicator::LoadingIndicator(QWidget* parent)
    : QWidget(parent)
{
    m_timer = new QTimer(this);
    m_timer->setInterval(40); // ~25fps
    connect(m_timer, &QTimer::timeout, this, [this]() {
        m_angle = (m_angle + 10) % 360;
        update();
    });

    setMinimumSize(120, 140);
    m_text = QStringLiteral("加载中...");
}

void LoadingIndicator::start()
{
    if (!m_timer->isActive()) {
        m_timer->start();
    }
    update();
}

void LoadingIndicator::stop()
{
    if (m_timer->isActive()) {
        m_timer->stop();
    }
    m_angle = 0;
    update();
}

bool LoadingIndicator::isRunning() const
{
    return m_timer->isActive();
}

void LoadingIndicator::setText(const QString& text)
{
    m_text = text;
    update();
}

void LoadingIndicator::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const int w = width();
    const int h = height();
    const int side = qMin(w, 80);
    const QPointF center(w / 2.0, h / 2.0 - 14);
    const qreal radius = side / 2.0 - 6;

    // 绘制旋转弧线（锥形渐变形成尾迹效果）
    painter.save();
    painter.translate(center);
    painter.rotate(m_angle);

    QConicalGradient gradient(0, 0, 0);
    QColor primary(Brand::Primary);
    gradient.setColorAt(0.0, primary);
    gradient.setColorAt(1.0, primary.lighter(180));

    QPen pen;
    pen.setWidthF(4.0);
    pen.setCapStyle(Qt::RoundCap);
    pen.setBrush(QBrush(gradient));
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);

    const QRectF arcRect(-radius, -radius, radius * 2, radius * 2);
    painter.drawArc(arcRect, 0, 270 * 16);
    painter.restore();

    // 绘制加载文本
    painter.setPen(QColor(Brand::Foreground));
    QFont font(QStringLiteral("Microsoft YaHei UI"), 10);
    painter.setFont(font);
    painter.drawText(QRectF(0, center.y() + radius + 10, w, 24),
                     Qt::AlignCenter, m_text);
}

void LoadingIndicator::showOverlay(QWidget* parent, const QString& text)
{
    if (!parent) {
        return;
    }

    // 若已存在遮罩则先移除
    hideOverlay(parent);

    const QString objName = QString::fromLatin1(kOverlayName);
    auto* overlay = new QWidget(parent);
    overlay->setObjectName(objName);
    overlay->setAttribute(Qt::WA_StyledBackground, true);
    overlay->setStyleSheet(
        QStringLiteral("QWidget#%1{background-color:rgba(10,10,15,0.7);}").arg(objName));

    auto* indicator = new LoadingIndicator(overlay);
    indicator->setText(text);
    indicator->start();

    auto* layout = new QVBoxLayout(overlay);
    layout->setAlignment(Qt::AlignCenter);
    layout->addWidget(indicator, 0, Qt::AlignCenter);
    layout->setContentsMargins(0, 0, 0, 0);

    overlay->setGeometry(parent->rect());
    overlay->show();
    overlay->raise();
}

void LoadingIndicator::hideOverlay(QWidget* parent)
{
    if (!parent) {
        return;
    }

    // 查找并删除遮罩容器
    const auto overlays = parent->findChildren<QWidget*>(QString::fromLatin1(kOverlayName));
    for (QWidget* w : overlays) {
        w->deleteLater();
    }
}