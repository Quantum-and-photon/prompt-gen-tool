#include "NavigationManager.h"
#include "widgets/Sidebar.h"
#include "pages/BasePage.h"
#include "ConfigManager.h"
#include "Logger.h"

#include <QWidget>

NavigationManager& NavigationManager::instance()
{
    static NavigationManager inst;
    return inst;
}

void NavigationManager::initialize(QStackedWidget* stack, Sidebar* sidebar)
{
    m_stack = stack;
    m_sidebar = sidebar;
}

// 工厂注册：延迟创建
void NavigationManager::registerPage(const QString& id, const QString& title,
                                     std::function<QWidget*()> factory,
                                     bool inSidebar, const QString& icon)
{
    Entry entry;
    entry.info = { id, title, icon, inSidebar };
    entry.factory = std::move(factory);
    entry.page = nullptr;
    entry.stackIndex = -1;
    m_entries[id] = entry;
    m_pageInfos[id] = entry.info;

    if (inSidebar && m_sidebar) {
        m_sidebar->addNavItem(id, title, icon);
    }
}

// 兼容旧接口：直接传入已创建的页面
void NavigationManager::registerPage(const QString& id, const QString& title,
                                     QWidget* page, bool inSidebar, const QString& icon)
{
    Entry entry;
    entry.info = { id, title, icon, inSidebar };
    entry.factory = nullptr;
    entry.page = page;
    entry.stackIndex = -1;
    m_entries[id] = entry;
    m_pageInfos[id] = entry.info;

    if (inSidebar && m_sidebar) {
        m_sidebar->addNavItem(id, title, icon);
    }
}

// 确保页面已创建并添加到 QStackedWidget
QWidget* NavigationManager::ensurePage(const QString& pageId)
{
    auto it = m_entries.find(pageId);
    if (it == m_entries.end())
        return nullptr;

    Entry& entry = it.value();

    // 已存在且有效
    if (entry.page && entry.stackIndex >= 0)
        return entry.page;

    // 延迟创建
    if (!entry.page && entry.factory) {
        entry.page = entry.factory();
    }
    if (!entry.page)
        return nullptr;

    // 接通页面内部导航信号（如设置页跳转安全规则/快捷键设置）
    if (auto* basePage = qobject_cast<BasePage*>(entry.page)) {
        connect(basePage, &BasePage::navigationRequested, this, &NavigationManager::navigateTo);
    }

    // 添加到 QStackedWidget
    if (entry.stackIndex < 0 && m_stack) {
        entry.stackIndex = m_stack->addWidget(entry.page);
        m_pageIndexMap[pageId] = entry.stackIndex;
    }
    return entry.page;
}

void NavigationManager::navigateTo(const QString& pageId)
{
    Logger::instance().info("NAV", QStringLiteral("[DIAG] navigateTo('%1')").arg(pageId));

    auto it = m_entries.find(pageId);
    if (it == m_entries.end()) {
        Logger::instance().info("NAV", QStringLiteral("[DIAG] pageId '%1' not registered").arg(pageId));
        return;
    }

    QWidget* page = ensurePage(pageId);
    if (!page) {
        Logger::instance().info("NAV", QStringLiteral("[DIAG] ensurePage returned null for '%1'").arg(pageId));
        return;
    }

    // 切换 QStackedWidget
    if (m_stack) {
        m_stack->setCurrentWidget(page);
    }

    m_currentPageId = pageId;

    auto infoIt = m_pageInfos.find(pageId);
    if (infoIt != m_pageInfos.end())
        emit pageChanged(pageId, infoIt.value().title);

    if (m_sidebar)
        m_sidebar->setActiveNav(pageId);

    ConfigManager::instance().setLastPageId(pageId);
    Logger::instance().info("NAV", QStringLiteral("[DIAG] navigateTo('%1') done").arg(pageId));
}

bool NavigationManager::isSidebarPage(const QString& pageId) const
{
    auto it = m_pageInfos.find(pageId);
    if (it != m_pageInfos.end())
        return it.value().inSidebar;
    return false;
}

QWidget* NavigationManager::page(const QString& pageId)
{
    auto it = m_entries.find(pageId);
    if (it == m_entries.end())
        return nullptr;
    return it.value().page;
}
