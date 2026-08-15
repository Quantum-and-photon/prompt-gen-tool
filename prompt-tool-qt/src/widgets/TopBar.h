#pragma once

#include <QWidget>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>

class TopBar : public QWidget
{
    Q_OBJECT
public:
    explicit TopBar(QWidget* parent = nullptr);

    void setTitle(const QString& title);
    QLineEdit* searchEdit() { return m_search; }
    QPushButton* bellButton() { return m_bellBtn; }

signals:
    void searchRequested(const QString& text);
    void bellClicked();
    void backClicked();

private:
    QLabel* m_title;
    QLineEdit* m_search;
    QPushButton* m_bellBtn;
    QPushButton* m_backBtn;
};
