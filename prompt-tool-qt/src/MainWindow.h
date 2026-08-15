#pragma once

#include <QMainWindow>
#include <QStackedWidget>
#include <QShortcut>
#include <QStringList>

class Sidebar;
class TopBar;
class NavigationManager;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

protected:
    void closeEvent(QCloseEvent* event) override;

private slots:
    void onSearchRequested(const QString& text);
    void onBellClicked();
    void onBackClicked();

private:
    void setupUI();
    void loadTheme();
    void registerAllPages();
    void wireGlobalSignals();
    void wireUpdateService();
    void setupShortcuts();
    void applyShortcut(const QString& actionId, QShortcut* shortcut);
    QString readShortcut(const QString& actionId, const QString& def) const;

    Sidebar* m_sidebar;
    TopBar* m_topBar;
    QStackedWidget* m_pageStack;

    // 快捷键（可被用户自定义覆盖）
    QShortcut* m_shortcutNew;
    QShortcut* m_shortcutSave;
    QShortcut* m_shortcutSearch;
    QShortcut* m_shortcutGenerate;
    QShortcut* m_shortcutCancel;
    QShortcut* m_shortcutDashboard;
    QShortcut* m_shortcutWorkspace;
    QShortcut* m_shortcutManagement;
    QShortcut* m_shortcutSecurity;
    QShortcut* m_shortcutSettings;

    // 导航历史（用于后退按钮）
    QStringList m_navHistory;
    QString m_currentNavPage;
    bool m_isGoingBack = false;

    // 待传递的搜索文本
    QString m_pendingSearchText;

    // 更新检查标志（区分手动/自动）
    bool m_manualUpdateCheck = false;
};
