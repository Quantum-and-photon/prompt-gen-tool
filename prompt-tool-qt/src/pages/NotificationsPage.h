#pragma once

// NotificationsPage.h — 通知中心：标题栏 + 筛选标签栏 + 通知列表(自定义 item) + 底部统计

#include "BasePage.h"
#include <QListWidget>
#include <QLabel>

class QPushButton;
class QButtonGroup;

class NotificationsPage : public BasePage
{
    Q_OBJECT
public:
    explicit NotificationsPage(QWidget* parent = nullptr);

private slots:
    void onMarkAllRead();
    void onClearAll();
    void onFilterClicked(int id);

private:
    void buildUI();
    void buildTopBar(QVBoxLayout* parent);
    void buildFilterBar(QVBoxLayout* parent);
    void buildListArea(QVBoxLayout* parent);
    void buildStatsBar(QVBoxLayout* parent);
    void refreshList();
    void refreshData() override;
    QWidget* createNotificationItem(const QString& type, const QString& title,
                                    const QString& desc, const QString& time,
                                    bool unread);

    QListWidget*  m_list        = nullptr;
    QButtonGroup* m_filterGroup = nullptr;
    QLabel*       m_statsLabel  = nullptr;
};
