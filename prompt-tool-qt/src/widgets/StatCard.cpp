#include "StatCard.h"
#include "core/IconLoader.h"
#include "core/BrandTokens.h"
#include <QHBoxLayout>

StatCard::StatCard(const QString& iconName, const QString& label, const QString& value, const QString& trend, bool trendUp, QWidget* parent)
    : QFrame(parent)
{
    setObjectName("Card");

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 20, 20, 20);
    layout->setSpacing(8);

    // 图标
    m_iconLabel = new QLabel;
    m_iconLabel->setPixmap(IconLoader::load(iconName, 20, Brand::Primary).pixmap(20, 20));
    m_iconLabel->setFixedSize(36, 36);
    m_iconLabel->setStyleSheet(
        "background-color: rgba(129,140,248,0.1); border-radius: 6px;");
    m_iconLabel->setAlignment(Qt::AlignCenter);

    // 标签
    m_label = new QLabel(label);
    m_label->setObjectName("StatLabel");

    // 值 + 趋势
    auto* valueLayout = new QHBoxLayout;
    valueLayout->setSpacing(8);

    m_value = new QLabel(value);
    m_value->setObjectName("StatValue");

    m_trend = new QLabel;
    if (!trend.isEmpty()) {
        setTrend(trend, trendUp);
    }

    valueLayout->addWidget(m_value);
    valueLayout->addStretch();
    valueLayout->addWidget(m_trend);

    layout->addWidget(m_iconLabel);
    layout->addWidget(m_label);
    layout->addLayout(valueLayout);
}

void StatCard::setValue(const QString& value)
{
    m_value->setText(value);
}

void StatCard::setTrend(const QString& trend, bool up)
{
    QString color = up ? "#22c55e" : "#ef4444";
    QString arrow = up ? "↑" : "↓";
    m_trend->setText(QString("<span style='color:%1; font-size:11px;'>%2 %3</span>").arg(color, arrow, trend));
}
