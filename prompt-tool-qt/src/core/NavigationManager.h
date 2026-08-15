#pragma once

#include <QObject>
#include <QString>
#include <QHash>
#include <QStackedWidget>
#include <functional>

class NavItem;
class Sidebar;

// 导航管理器 — 管理所有页面注册和切换，支持延迟创建
class NavigationManager : public QObject
{
    Q_OBJECT
public:
    struct PageInfo {
        QString id;
        QString title;
        QString icon;
        bool inSidebar;
    };

    static NavigationManager& instance();

    void initialize(QStackedWidget* stack, Sidebar* sidebar);

    // 工厂注册：首次导航时才创建页面，避免启动时全部实例化
    void registerPage(const QString& id, const QString& title,
                      std::function<QWidget*()> factory,
                      bool inSidebar = false, const QString& icon = QString());

    // 兼容旧接口：直接传入已创建的页面
    void registerPage(const QString& id, const QString& title,
                      QWidget* page, bool inSidebar = false, const QString& icon = QString());

    void navigateTo(const QString& pageId);
    QString currentPageId() const { return m_currentPageId; }
    bool isSidebarPage(const QString& pageId) const;

    // 获取已创建的页面指针（如未创建则返回 nullptr）
    QWidget* page(const QString& pageId);

signals:
    void pageChanged(const QString& pageId, const QString& title);

private:
    NavigationManager() = default;
    QWidget* ensurePage(const QString& pageId);

    QStackedWidget* m_stack = nullptr;
    Sidebar* m_sidebar = nullptr;

    struct Entry {
        PageInfo info;
        std::function<QWidget*()> factory;
        QWidget* page = nullptr;       // 延迟创建后缓存
        int stackIndex = -1;
    };

    QHash<QString, Entry> m_entries;
    QHash<QString, int> m_pageIndexMap;
    QHash<QString, PageInfo> m_pageInfos;
    QString m_currentPageId;
};
