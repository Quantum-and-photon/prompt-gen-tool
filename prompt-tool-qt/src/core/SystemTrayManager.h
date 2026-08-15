#pragma once

// ============================================================
//  SystemTrayManager.h — 系统托盘管理器
//  单例：管理托盘图标、上下文菜单与通知，
//  双击托盘图标可唤起主窗口。
// ============================================================

#include <QObject>
#include <QString>
#include <QSystemTrayIcon>

class QMainWindow;
class QMenu;
class QAction;

class SystemTrayManager : public QObject
{
    Q_OBJECT
public:
    static SystemTrayManager& instance();

    // 初始化托盘图标与菜单
    void initialize(QMainWindow* mainWindow);

    // 显示托盘通知消息
    void showNotification(const QString& title, const QString& message, int duration = 3000);

    // 设置托盘可见性
    void setVisible(bool visible);
    bool isVisible() const;

private slots:
    void onTrayActivated(QSystemTrayIcon::ActivationReason reason);

signals:
    void showMainWindowRequested();
    void newPromptRequested();
    void searchRequested();
    void settingsRequested();
    void checkUpdatesRequested();
    void quitRequested();

private:
    SystemTrayManager();
    SystemTrayManager(const SystemTrayManager&) = delete;
    SystemTrayManager& operator=(const SystemTrayManager&) = delete;

    QSystemTrayIcon* m_trayIcon = nullptr;
    QMenu* m_menu = nullptr;
    QMainWindow* m_mainWindow = nullptr;

    void createMenu();
    QIcon createTrayIcon();
};