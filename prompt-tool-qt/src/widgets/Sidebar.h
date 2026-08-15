#pragma once

#include <QWidget>
#include <QVBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QHash>
#include <QList>

class QScrollArea;

class Sidebar : public QWidget
{
    Q_OBJECT
public:
    explicit Sidebar(QWidget* parent = nullptr);

    void addNavItem(const QString& id, const QString& title, const QString& iconName);
    void setActiveNav(const QString& id);
    void addSection(const QString& title);

signals:
    void navClicked(const QString& pageId);

private:
    QVBoxLayout* m_layout;
    QVBoxLayout* m_navLayout;
    QScrollArea* m_scrollArea;
    QHash<QString, QPushButton*> m_navButtons;
    QString m_activeId;
};
