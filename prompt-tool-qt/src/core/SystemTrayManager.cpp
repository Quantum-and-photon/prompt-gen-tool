#include "SystemTrayManager.h"
#include "BrandTokens.h"

#include <QMenu>
#include <QAction>
#include <QMainWindow>
#include <QPixmap>
#include <QPainter>
#include <QIcon>
#include <QBrush>
#include <QPen>
#include <QFont>
#include <QDebug>

// ============================================================
//  SystemTrayManager.cpp — 系统托盘管理器实现
// ============================================================

SystemTrayManager& SystemTrayManager::instance()
{
    static SystemTrayManager s_instance;
    return s_instance;
}

SystemTrayManager::SystemTrayManager()
    : QObject()
{
}

void SystemTrayManager::initialize(QMainWindow* mainWindow)
{
    m_mainWindow = mainWindow;

    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        qWarning() << "[SystemTray] 系统托盘不可用";
    }

    m_trayIcon = new QSystemTrayIcon(this);
    m_trayIcon->setIcon(createTrayIcon());
    m_trayIcon->setToolTip(QStringLiteral("提示词生成工具"));
    m_trayIcon->setVisible(true);

    createMenu();

    connect(m_trayIcon, &QSystemTrayIcon::activated,
            this, &SystemTrayManager::onTrayActivated);

    qDebug() << "[SystemTray] 托盘已初始化";
}

void SystemTrayManager::showNotification(const QString& title, const QString& message, int duration)
{
    if (!m_trayIcon) {
        return;
    }
    m_trayIcon->showMessage(title, message, QSystemTrayIcon::Information, duration);
}

void SystemTrayManager::setVisible(bool visible)
{
    if (m_trayIcon) {
        m_trayIcon->setVisible(visible);
    }
}

bool SystemTrayManager::isVisible() const
{
    return m_trayIcon && m_trayIcon->isVisible();
}

void SystemTrayManager::onTrayActivated(QSystemTrayIcon::ActivationReason reason)
{
    if (reason == QSystemTrayIcon::DoubleClick) {
        emit showMainWindowRequested();
    }
}

void SystemTrayManager::createMenu()
{
    m_menu = new QMenu();

    QAction* actShow = m_menu->addAction(QStringLiteral("显示主窗口"));
    QAction* actNew = m_menu->addAction(QStringLiteral("新建提示词"));
    QAction* actSearch = m_menu->addAction(QStringLiteral("搜索"));

    m_menu->addSeparator();

    QAction* actSettings = m_menu->addAction(QStringLiteral("设置"));

    QAction* actCheckUpdate = m_menu->addAction(QStringLiteral("检查更新"));

    m_menu->addSeparator();

    QAction* actQuit = m_menu->addAction(QStringLiteral("退出"));

    connect(actShow, &QAction::triggered, this, &SystemTrayManager::showMainWindowRequested);
    connect(actNew, &QAction::triggered, this, &SystemTrayManager::newPromptRequested);
    connect(actSearch, &QAction::triggered, this, &SystemTrayManager::searchRequested);
    connect(actSettings, &QAction::triggered, this, &SystemTrayManager::settingsRequested);
    connect(actCheckUpdate, &QAction::triggered, this, &SystemTrayManager::checkUpdatesRequested);
    connect(actQuit, &QAction::triggered, this, &SystemTrayManager::quitRequested);

    if (m_trayIcon) {
        m_trayIcon->setContextMenu(m_menu);
    }
}

QIcon SystemTrayManager::createTrayIcon()
{
    // 绘制一个简单的 indigo 色圆形图标
    const int size = 64;
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);

    // 外圈：indigo 主色填充
    QColor primary(Brand::Primary);
    painter.setBrush(QBrush(primary));
    painter.setPen(Qt::NoPen);
    painter.drawEllipse(2, 2, size - 4, size - 4);

    // 内圈：浅色描边
    QColor primaryLight(Brand::PrimaryLight);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(primaryLight, 2));
    painter.drawEllipse(8, 8, size - 16, size - 16);

    // 中心字母 P
    painter.setPen(QColor(Brand::PrimaryFg));
    QFont font(QStringLiteral("Segoe UI"), 22);
    font.setBold(true);
    painter.setFont(font);
    painter.drawText(pixmap.rect(), Qt::AlignCenter, QStringLiteral("P"));

    return QIcon(pixmap);
}