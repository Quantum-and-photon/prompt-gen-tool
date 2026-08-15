#pragma once

#include <QFrame>
#include <QLabel>
#include <QVBoxLayout>

class StatCard : public QFrame
{
    Q_OBJECT
public:
    explicit StatCard(const QString& icon, const QString& label, const QString& value, const QString& trend = QString(), bool trendUp = true, QWidget* parent = nullptr);

    void setValue(const QString& value);
    void setTrend(const QString& trend, bool up);

private:
    QLabel* m_iconLabel;
    QLabel* m_label;
    QLabel* m_value;
    QLabel* m_trend;
};
