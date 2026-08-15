#include "MainWindow.h"
#include "core/BrandTokens.h"
#include "core/NavigationManager.h"
#include "core/ConfigManager.h"
#include "core/LLMClient.h"
#include "core/UpdateService.h"
#include "core/SystemTrayManager.h"
#include "core/AutoSaveManager.h"
#include "core/Logger.h"
#include "widgets/Sidebar.h"
#include "widgets/TopBar.h"
#include "widgets/UpdateDialog.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFile>
#include <QApplication>
#include <QCloseEvent>
#include <QShortcut>
#include <QSettings>
#include <QTimer>

// 页面头文件
#include "pages/DashboardPage.h"
#include "pages/WorkspacePage.h"
#include "pages/ManagementPage.h"
#include "pages/SecurityPage.h"
#include "pages/SettingsPage.h"
#include "pages/PreviewPage.h"
#include "pages/ReasoningPage.h"
#include "pages/NotesPage.h"
#include "pages/TemplatesPage.h"
#include "pages/PlaygroundPage.h"
#include "pages/PromptDetailPage.h"
#include "pages/VersionHistoryPage.h"
#include "pages/SearchPage.h"
#include "pages/NotificationsPage.h"
#include "pages/ComparePage.h"
#include "pages/AnalyticsPage.h"
#include "pages/BatchPage.h"
#include "pages/ApiLogsPage.h"
#include "pages/RoleDetailPage.h"
#include "pages/TagsPage.h"
#include "pages/HelpPage.h"
#include "pages/HistoryPage.h"
#include "pages/FavoritesPage.h"
#include "pages/ExportCenterPage.h"
#include "pages/ModelHubPage.h"
#include "pages/PromptLibraryPage.h"
#include "pages/VariablesPage.h"
#include "pages/WorkflowPage.h"
#include "pages/KnowledgeBasePage.h"
#include "pages/CostDashboardPage.h"
#include "pages/EffectAnalysisPage.h"
#include "pages/RecycleBinPage.h"
#include "pages/DataManagementPage.h"
#include "pages/OnboardingPage.h"
#include "pages/ShortcutSettingsPage.h"
#include "pages/AboutPage.h"
#include "pages/ScheduledTasksPage.h"
#include "pages/ABTestPage.h"
#include "pages/SecurityRulesPage.h"
#include "pages/CategoryManagementPage.h"
#include "pages/ConnectionDiagnosticsPage.h"

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle("PromptGen Tool — 提示词生成工具");
    resize(1440, 900);
    setMinimumSize(1200, 700);

    loadTheme();
    setupUI();
    registerAllPages();
    wireGlobalSignals();
    setupShortcuts();

    // 恢复窗口几何位置
    QByteArray geom = ConfigManager::instance().windowGeometry();
    if (!geom.isEmpty())
        restoreGeometry(geom);

    // 初始化系统托盘
    SystemTrayManager::instance().initialize(this);
    connect(&SystemTrayManager::instance(), &SystemTrayManager::showMainWindowRequested, this, [this]() {
        this->show(); this->raise(); this->activateWindow();
    });
    connect(&SystemTrayManager::instance(), &SystemTrayManager::newPromptRequested, this, [this]() {
        NavigationManager::instance().navigateTo("page-workspace");
        this->show(); this->raise(); this->activateWindow();
    });
    connect(&SystemTrayManager::instance(), &SystemTrayManager::searchRequested, this, [this]() {
        NavigationManager::instance().navigateTo("page-search");
        this->show(); this->raise(); this->activateWindow();
    });
    connect(&SystemTrayManager::instance(), &SystemTrayManager::settingsRequested, this, [this]() {
        NavigationManager::instance().navigateTo("page-settings");
        this->show(); this->raise(); this->activateWindow();
    });
    connect(&SystemTrayManager::instance(), &SystemTrayManager::quitRequested, qApp, &QApplication::quit);

    connect(&SystemTrayManager::instance(), &SystemTrayManager::checkUpdatesRequested, this, [this]() {
        m_manualUpdateCheck = true;
        UpdateService::instance()->checkForUpdates(true);
    });

    wireUpdateService();
    AutoSaveManager::instance().start(30);

    // 首次启动显示引导页面，否则导航到上次访问的页面或仪表盘
    if (ConfigManager::instance().firstRun()) {
        NavigationManager::instance().navigateTo("page-onboarding");
    } else {
        QString lastPage = ConfigManager::instance().lastPageId();
        if (lastPage.isEmpty()) lastPage = "page-dashboard";
        NavigationManager::instance().navigateTo(lastPage);
    }
}

void MainWindow::loadTheme()
{
    QFile qss(":/theme.qss");
    if (qss.open(QFile::ReadOnly | QFile::Text)) {
        qApp->setStyleSheet(QString::fromUtf8(qss.readAll()));
    }
}

void MainWindow::setupUI()
{
    auto* centralWidget = new QWidget;
    auto* mainLayout = new QHBoxLayout(centralWidget);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // 侧边栏
    m_sidebar = new Sidebar;
    mainLayout->addWidget(m_sidebar);

    // 右侧区域
    auto* rightArea = new QWidget;
    auto* rightLayout = new QVBoxLayout(rightArea);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(0);

    // 顶栏
    m_topBar = new TopBar;
    rightLayout->addWidget(m_topBar);

    // 页面堆栈
    m_pageStack = new QStackedWidget;
    rightLayout->addWidget(m_pageStack, 1);

    mainLayout->addWidget(rightArea, 1);

    setCentralWidget(centralWidget);

    // 初始化导航
    auto& nav = NavigationManager::instance();
    nav.initialize(m_pageStack, m_sidebar);

    // 连接侧边栏导航
    connect(m_sidebar, &Sidebar::navClicked, &nav, &NavigationManager::navigateTo);
}

void MainWindow::registerAllPages()
{
    auto& nav = NavigationManager::instance();

    // === 概览 ===
    m_sidebar->addSection("概览");
    nav.registerPage("page-dashboard",  "仪表盘",     []() { return new DashboardPage;  }, true, "layout-dashboard");

    // === 提示词 ===
    m_sidebar->addSection("提示词");
    nav.registerPage("page-workspace",       "主工作台",       []() { return new WorkspacePage;  }, true, "layout-template");
    nav.registerPage("page-management",      "提示词管理",     []() { return new ManagementPage; }, true, "library");
    nav.registerPage("page-prompt-library",  "提示词广场",     []() { return new PromptLibraryPage; }, true, "globe");
    nav.registerPage("page-category-mgmt",   "分类管理",       []() { return new CategoryManagementPage; }, true, "folder-tree");
    nav.registerPage("page-preview",         "提示词预览",     []() { return new PreviewPage; }, true, "eye");
    nav.registerPage("page-reasoning",       "推理分析",       []() { return new ReasoningPage; }, true, "brain");
    nav.registerPage("page-version-history", "版本历史",       []() { return new VersionHistoryPage; }, true, "git-branch");
    nav.registerPage("page-tags",            "标签管理",       []() { return new TagsPage; }, true, "tag");

    // === 创作工具 ===
    m_sidebar->addSection("创作工具");
    nav.registerPage("page-playground",      "提示词测试场",   []() { return new PlaygroundPage; }, true, "play");
    nav.registerPage("page-notes",           "笔记编辑",       []() { return new NotesPage; }, true, "edit");
    nav.registerPage("page-templates",       "格式模板",       []() { return new TemplatesPage; }, true, "file-text");
    nav.registerPage("page-variables",       "变量管理",       []() { return new VariablesPage; }, true, "code");

    // === 模型与知识 ===
    m_sidebar->addSection("模型与知识");
    nav.registerPage("page-model-hub",       "模型广场",       []() { return new ModelHubPage; }, true, "cpu");
    nav.registerPage("page-workflow",        "工作流编排",     []() { return new WorkflowPage; }, true, "git-merge");
    nav.registerPage("page-knowledge-base",  "知识库",         []() { return new KnowledgeBasePage; }, true, "book-open");

    // === 分析 ===
    m_sidebar->addSection("分析");
    nav.registerPage("page-analytics",       "数据分析",       []() { return new AnalyticsPage; }, true, "bar-chart");
    nav.registerPage("page-cost-dashboard",  "成本仪表盘",     []() { return new CostDashboardPage; }, true, "trending-up");
    nav.registerPage("page-effect-analysis", "效果分析",       []() { return new EffectAnalysisPage; }, true, "target");
    nav.registerPage("page-ab-test",         "A/B 测试",       []() { return new ABTestPage; }, true, "git-compare");
    nav.registerPage("page-compare",         "对比分析",       []() { return new ComparePage; }, true, "columns");

    // === 运维 ===
    m_sidebar->addSection("运维");
    nav.registerPage("page-batch",           "批量操作",       []() { return new BatchPage; }, true, "layers");
    nav.registerPage("page-scheduled-tasks", "定时任务",       []() { return new ScheduledTasksPage; }, true, "clock");
    nav.registerPage("page-api-logs",        "API 日志",       []() { return new ApiLogsPage; }, true, "terminal");
    nav.registerPage("page-export-center",   "导出中心",       []() { return new ExportCenterPage; }, true, "download");
    nav.registerPage("page-history",         "生成历史",       []() { return new HistoryPage; }, true, "history");
    nav.registerPage("page-favorites",       "收藏夹",         []() { return new FavoritesPage; }, true, "star");

    // === 安全 ===
    m_sidebar->addSection("安全");
    nav.registerPage("page-security",        "安全检查",       []() { return new SecurityPage; }, true, "shield-check");
    nav.registerPage("page-security-rules",  "安全规则",       []() { return new SecurityRulesPage; }, true, "shield");

    // === 系统 ===
    m_sidebar->addSection("系统");
    nav.registerPage("page-settings",               "设置",           []() { return new SettingsPage; }, true, "settings");
    nav.registerPage("page-connection-diagnostics", "连接诊断",       []() { return new ConnectionDiagnosticsPage; }, true, "activity");
    nav.registerPage("page-data-management",        "数据管理",       []() { return new DataManagementPage; }, true, "database");
    nav.registerPage("page-recycle-bin",            "回收站",         []() { return new RecycleBinPage; }, true, "trash-2");
    nav.registerPage("page-help",                   "帮助中心",       []() { return new HelpPage; }, true, "help-circle");
    nav.registerPage("page-about",                  "关于",           []() { return new AboutPage; }, true, "info");

    // === 非侧边栏页面（通过代码或快捷键访问） ===
    nav.registerPage("page-onboarding",  "首次引导", [this]() {
        auto* page = new OnboardingPage;
        connect(page, &OnboardingPage::completed, this, [this]() {
            ConfigManager::instance().setFirstRun(false);
            ConfigManager::instance().save();
            NavigationManager::instance().navigateTo("page-dashboard");
        });
        connect(page, &OnboardingPage::skipped, this, [this]() {
            ConfigManager::instance().setFirstRun(false);
            ConfigManager::instance().save();
            NavigationManager::instance().navigateTo("page-dashboard");
        });
        return page;
    });
    nav.registerPage("page-shortcut-settings",  "快捷键设置",   []() { return new ShortcutSettingsPage; });
    nav.registerPage("page-prompt-detail",      "提示词详情",   []() { return new PromptDetailPage; });
    nav.registerPage("page-role-detail",        "角色详情",     []() { return new RoleDetailPage; });
    nav.registerPage("page-search",             "搜索",         []() { return new SearchPage; });
    nav.registerPage("page-notifications",      "通知中心",     []() { return new NotificationsPage; });
}

void MainWindow::wireGlobalSignals()
{
    auto& nav = NavigationManager::instance();

    // 页面切换 → 更新顶栏标题 + 追踪导航历史
    connect(&nav, &NavigationManager::pageChanged, m_topBar, &TopBar::setTitle);
    connect(&nav, &NavigationManager::pageChanged, this, [this](const QString& pageId, const QString&) {
        if (!m_isGoingBack && !m_currentNavPage.isEmpty() && m_currentNavPage != pageId) {
            m_navHistory.append(m_currentNavPage);
            while (m_navHistory.size() > 50)
                m_navHistory.removeFirst();
        }
        m_isGoingBack = false;
        m_currentNavPage = pageId;
    });

    // TopBar 搜索 → 搜索页
    connect(m_topBar, &TopBar::searchRequested, this, &MainWindow::onSearchRequested);

    // TopBar 通知铃铛 → 通知中心
    connect(m_topBar, &TopBar::bellClicked, this, &MainWindow::onBellClicked);

    // TopBar 返回 → 回到上一个页面
    connect(m_topBar, &TopBar::backClicked, this, &MainWindow::onBackClicked);
}

void MainWindow::setupShortcuts()
{
    m_shortcutNew = new QShortcut(QKeySequence(readShortcut("new", "Ctrl+N")), this);
    connect(m_shortcutNew, &QShortcut::activated, this, []() {
        NavigationManager::instance().navigateTo("page-workspace");
    });

    m_shortcutSave = new QShortcut(QKeySequence(readShortcut("save", "Ctrl+S")), this);
    connect(m_shortcutSave, &QShortcut::activated, this, [this]() {
        NavigationManager::instance().navigateTo("page-workspace");
    });

    m_shortcutSearch = new QShortcut(QKeySequence(readShortcut("search", "Ctrl+K")), this);
    connect(m_shortcutSearch, &QShortcut::activated, this, [this]() {
        onSearchRequested(QString());
    });

    m_shortcutGenerate = new QShortcut(QKeySequence(readShortcut("generate", "Ctrl+Return")), this);
    connect(m_shortcutGenerate, &QShortcut::activated, this, [this]() {
        NavigationManager::instance().navigateTo("page-workspace");
    });

    m_shortcutCancel = new QShortcut(QKeySequence(readShortcut("cancel", "Esc")), this);
    connect(m_shortcutCancel, &QShortcut::activated, this, []() {
        LLMClient::instance().cancel();
    });

    m_shortcutDashboard = new QShortcut(QKeySequence(readShortcut("dashboard", "Ctrl+1")), this);
    connect(m_shortcutDashboard, &QShortcut::activated, this, []() {
        NavigationManager::instance().navigateTo("page-dashboard");
    });

    m_shortcutWorkspace = new QShortcut(QKeySequence(readShortcut("workspace", "Ctrl+2")), this);
    connect(m_shortcutWorkspace, &QShortcut::activated, this, []() {
        NavigationManager::instance().navigateTo("page-workspace");
    });

    m_shortcutManagement = new QShortcut(QKeySequence(readShortcut("management", "Ctrl+3")), this);
    connect(m_shortcutManagement, &QShortcut::activated, this, []() {
        NavigationManager::instance().navigateTo("page-management");
    });

    m_shortcutSecurity = new QShortcut(QKeySequence(readShortcut("security", "Ctrl+4")), this);
    connect(m_shortcutSecurity, &QShortcut::activated, this, []() {
        NavigationManager::instance().navigateTo("page-security");
    });

    m_shortcutSettings = new QShortcut(QKeySequence(readShortcut("settings", "Ctrl+5")), this);
    connect(m_shortcutSettings, &QShortcut::activated, this, []() {
        NavigationManager::instance().navigateTo("page-settings");
    });
}

QString MainWindow::readShortcut(const QString& actionId, const QString& def) const
{
    QSettings s(QSettings::IniFormat, QSettings::UserScope,
                QStringLiteral("PromptGen"), QStringLiteral("PromptGenTool"));
    return s.value(QStringLiteral("shortcuts/") + actionId, def).toString();
}

void MainWindow::applyShortcut(const QString& actionId, QShortcut* shortcut)
{
    const QString seq = readShortcut(actionId, QString());
    if (!seq.isEmpty())
        shortcut->setKey(QKeySequence(seq));
}

void MainWindow::onSearchRequested(const QString& text)
{
    m_pendingSearchText = text;
    NavigationManager::instance().navigateTo("page-search");
    QTimer::singleShot(0, this, [this]() {
        auto* page = NavigationManager::instance().page("page-search");
        if (auto* searchPage = qobject_cast<SearchPage*>(page)) {
            if (!m_pendingSearchText.isEmpty())
                searchPage->setSearchText(m_pendingSearchText);
        }
        m_pendingSearchText.clear();
    });
}

void MainWindow::onBellClicked()
{
    NavigationManager::instance().navigateTo("page-notifications");
}

void MainWindow::onBackClicked()
{
    if (!m_navHistory.isEmpty()) {
        m_isGoingBack = true;
        const QString prev = m_navHistory.takeLast();
        NavigationManager::instance().navigateTo(prev);
    } else {
        NavigationManager::instance().navigateTo("page-dashboard");
    }
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    ConfigManager::instance().setWindowGeometry(saveGeometry());
    ConfigManager::instance().save();
    event->accept();
}

// ============================================================
//  自动更新服务集成
// ============================================================
void MainWindow::wireUpdateService()
{
    auto* svc = UpdateService::instance();

    connect(svc, &UpdateService::updateAvailable, this, [this](const ReleaseInfo& info) {
        if (m_manualUpdateCheck) {
            auto* dlg = new UpdateDialog(info, this);
            dlg->setAttribute(Qt::WA_DeleteOnClose);
            dlg->show();
        } else {
            SystemTrayManager::instance().showNotification(
                QStringLiteral("发现新版本"),
                QStringLiteral("新版本 %1 可用，点击托盘菜单「检查更新」查看详情").arg(info.tag),
                5000);
        }
    });

    connect(svc, &UpdateService::checkFinished, this, [this](bool hasUpdate, const QString& message) {
        if (hasUpdate)
            return;

        if (m_manualUpdateCheck) {
            SystemTrayManager::instance().showNotification(
                QStringLiteral("检查更新"), message, 3000);
        }
    });

    QTimer::singleShot(5000, this, [this]() {
        auto* svc = UpdateService::instance();
        if (svc->shouldAutoCheck()) {
            m_manualUpdateCheck = false;
            svc->checkForUpdates(false);
        }
    });
}
