# ============================================================
#  prompt-tool-qt.pro — qmake 项目文件
# ============================================================

QT += widgets core gui sql network svg printsupport

CONFIG += c++17 console
CONFIG -= app_bundle

# 输出名称
TARGET = PromptGenTool
TEMPLATE = app

# 源文件
SOURCES += \
    main.cpp \
    src/MainWindow.cpp \
    src/core/AppContext.cpp \
    src/core/ConfigManager.cpp \
    src/core/DatabaseManager.cpp \
    src/core/LLMClient.cpp \
    src/core/NavigationManager.cpp \
    src/core/IconLoader.cpp \
    src/core/PromptService.cpp \
    src/core/SecurityService.cpp \
    src/core/ExportService.cpp \
    src/core/SearchService.cpp \
    src/core/TemplateEngine.cpp \
    src/core/NotificationService.cpp \
    src/core/BatchProcessor.cpp \
    src/core/AsyncGenerationWorker.cpp \
    src/core/CostCalculator.cpp \
    src/core/Logger.cpp \
    src/core/RateLimiter.cpp \
    src/core/ImportService.cpp \
    src/core/SecureStorage.cpp \
    src/core/SchemaMigration.cpp \
    src/core/RequestQueue.cpp \
    src/core/DataCache.cpp \
    src/core/Validator.cpp \
    src/core/ErrorHandler.cpp \
    src/core/UndoRedoManager.cpp \
    src/core/RatingService.cpp \
    src/core/AutoSaveManager.cpp \
    src/core/SystemTrayManager.cpp \
    src/core/BackupRestoreService.cpp \
    src/core/PdfExporter.cpp \
    src/core/DiffEngine.cpp \
    src/widgets/Sidebar.cpp \
    src/widgets/StatCard.cpp \
    src/widgets/TopBar.cpp \
    src/widgets/LoadingIndicator.cpp \
    src/widgets/EmptyState.cpp \
    src/widgets/TextStatsBar.cpp \
    src/pages/DashboardPage.cpp \
    src/pages/WorkspacePage.cpp \
    src/pages/ManagementPage.cpp \
    src/pages/SecurityPage.cpp \
    src/pages/SettingsPage.cpp \
    src/pages/PreviewPage.cpp \
    src/pages/ReasoningPage.cpp \
    src/pages/NotesPage.cpp \
    src/pages/TemplatesPage.cpp \
    src/pages/PlaygroundPage.cpp \
    src/pages/PromptDetailPage.cpp \
    src/pages/VersionHistoryPage.cpp \
    src/pages/SearchPage.cpp \
    src/pages/NotificationsPage.cpp \
    src/pages/ComparePage.cpp \
    src/pages/AnalyticsPage.cpp \
    src/pages/BatchPage.cpp \
    src/pages/ApiLogsPage.cpp \
    src/pages/RoleDetailPage.cpp \
    src/pages/TagsPage.cpp \
    src/pages/HelpPage.cpp \
    src/pages/HistoryPage.cpp \
    src/pages/FavoritesPage.cpp \
    src/pages/ExportCenterPage.cpp \
    src/pages/ModelHubPage.cpp \
    src/pages/PromptLibraryPage.cpp \
    src/pages/VariablesPage.cpp \
    src/pages/WorkflowPage.cpp \
    src/pages/KnowledgeBasePage.cpp \
    src/pages/OnboardingPage.cpp \
    src/pages/CostDashboardPage.cpp \
    src/pages/EffectAnalysisPage.cpp \
    src/pages/RecycleBinPage.cpp \
    src/pages/DataManagementPage.cpp \
    src/pages/ShortcutSettingsPage.cpp \
    src/pages/AboutPage.cpp \
    src/pages/ScheduledTasksPage.cpp \
    src/pages/ABTestPage.cpp \
    src/pages/SecurityRulesPage.cpp \
    src/pages/CategoryManagementPage.cpp \
    src/core/ABTestService.cpp \
    src/core/RecommendationEngine.cpp \
    src/core/ScheduledTaskService.cpp \
    src/core/SecurityRuleManager.cpp \
    src/widgets/TagCompleter.cpp

# 头文件
HEADERS += \
    src/MainWindow.h \
    src/core/AppContext.h \
    src/core/BrandTokens.h \
    src/core/ConfigManager.h \
    src/core/DatabaseManager.h \
    src/core/DataModels.h \
    src/core/LLMClient.h \
    src/core/NavigationManager.h \
    src/core/IconLoader.h \
    src/core/PromptService.h \
    src/core/SecurityService.h \
    src/core/ExportService.h \
    src/core/SearchService.h \
    src/core/TemplateEngine.h \
    src/core/NotificationService.h \
    src/core/BatchProcessor.h \
    src/core/AsyncGenerationWorker.h \
    src/core/CostCalculator.h \
    src/core/Logger.h \
    src/core/RateLimiter.h \
    src/core/ImportService.h \
    src/core/SecureStorage.h \
    src/core/SchemaMigration.h \
    src/core/RequestQueue.h \
    src/core/DataCache.h \
    src/core/Validator.h \
    src/core/ErrorHandler.h \
    src/core/UndoRedoManager.h \
    src/core/RatingService.h \
    src/core/AutoSaveManager.h \
    src/core/SystemTrayManager.h \
    src/core/BackupRestoreService.h \
    src/core/PdfExporter.h \
    src/core/DiffEngine.h \
    src/widgets/Sidebar.h \
    src/widgets/StatCard.h \
    src/widgets/TopBar.h \
    src/widgets/LoadingIndicator.h \
    src/widgets/EmptyState.h \
    src/widgets/TextStatsBar.h \
    src/pages/BasePage.h \
    src/pages/DashboardPage.h \
    src/pages/WorkspacePage.h \
    src/pages/ManagementPage.h \
    src/pages/SecurityPage.h \
    src/pages/SettingsPage.h \
    src/pages/PreviewPage.h \
    src/pages/ReasoningPage.h \
    src/pages/NotesPage.h \
    src/pages/TemplatesPage.h \
    src/pages/PlaygroundPage.h \
    src/pages/PromptDetailPage.h \
    src/pages/VersionHistoryPage.h \
    src/pages/SearchPage.h \
    src/pages/NotificationsPage.h \
    src/pages/ComparePage.h \
    src/pages/AnalyticsPage.h \
    src/pages/BatchPage.h \
    src/pages/ApiLogsPage.h \
    src/pages/RoleDetailPage.h \
    src/pages/TagsPage.h \
    src/pages/HelpPage.h \
    src/pages/HistoryPage.h \
    src/pages/FavoritesPage.h \
    src/pages/ExportCenterPage.h \
    src/pages/ModelHubPage.h \
    src/pages/PromptLibraryPage.h \
    src/pages/VariablesPage.h \
    src/pages/WorkflowPage.h \
    src/pages/KnowledgeBasePage.h \
    src/pages/OnboardingPage.h \
    src/pages/CostDashboardPage.h \
    src/pages/EffectAnalysisPage.h \
    src/pages/RecycleBinPage.h \
    src/pages/DataManagementPage.h \
    src/pages/ShortcutSettingsPage.h \
    src/pages/AboutPage.h \
    src/pages/ScheduledTasksPage.h \
    src/pages/ABTestPage.h \
    src/pages/SecurityRulesPage.h \
    src/pages/CategoryManagementPage.h \
    src/core/ABTestService.h \
    src/core/RecommendationEngine.h \
    src/core/ScheduledTaskService.h \
    src/core/SecurityRuleManager.h \
    src/widgets/TagCompleter.h

# 资源
RESOURCES += resources/resources.qrc

# 包含路径
INCLUDEPATH += src

# Windows 部署
win32 {
    LIBS += -ladvapi32 -lcrypt32
}

# 默认规则
QMAKE_CXXFLAGS += -Wall -Wno-unused-parameter -Wno-unused-variable