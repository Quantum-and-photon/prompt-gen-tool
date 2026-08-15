#pragma once

// ScheduledTasksPage.h — 定时任务页面：管理定时自动执行生成任务

#include "BasePage.h"
#include "core/ScheduledTaskService.h"
#include "core/DataModels.h"

#include <QList>

class QTableWidget;
class QLabel;

// 定时任务管理页面
// 接入 ScheduledTaskService，提供任务的新建、编辑、启用/禁用、立即执行与删除，
// 并在服务发出 taskListChanged 信号时自动刷新表格。
class ScheduledTasksPage : public BasePage
{
    Q_OBJECT
public:
    explicit ScheduledTasksPage(QWidget* parent = nullptr);

private slots:
    void onAddTask();
    void onRefresh();
    void refreshList();

private:
    void buildUI();
    void refreshData() override;
    void populateTable();
    void addTaskRow(const ScheduledTask& task);
    QString promptTitle(const QString& promptId) const;
    static QString cronToText(const QString& cron);
    static QString statusText(bool enabled);
    bool showTaskDialog(ScheduledTask& outTask, bool isEdit);

    QTableWidget* m_table      = nullptr;
    QLabel*       m_statLabel  = nullptr;
    QList<Prompt> m_prompts;
};
