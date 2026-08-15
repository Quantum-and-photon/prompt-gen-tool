#pragma once

// ============================================================
//  ShortcutSettingsPage.h — P-05 快捷键设置页面
//  自定义快捷键绑定 + 冲突检测
// ============================================================

#include "BasePage.h"

#include <QTableWidget>
#include <QHeaderView>
#include <QPushButton>
#include <QLabel>
#include <QSettings>
#include <QKeySequence>
#include <QShortcut>
#include <QMessageBox>
#include <QMap>

#include "core/ConfigManager.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"

// 快捷键设置页面
class ShortcutSettingsPage : public BasePage
{
    Q_OBJECT
public:
    explicit ShortcutSettingsPage(QWidget* parent = nullptr);

protected:
    void refreshData() override;

private slots:
    void onRestoreDefaults();
    void onSave();
    void onCellDoubleClicked(int row, int column);

private:
    void buildUI();
    void loadShortcuts();
    void populateTable();
    void detectConflicts();
    void saveShortcuts();
    QString settingsKey(const QString& actionName) const;
    QString tableStyleSheet() const;

    QMap<QString, QString> defaultShortcuts() const;

    QTableWidget* m_table         = nullptr;
    QLabel*       m_conflictLabel = nullptr;
    QPushButton*  m_restoreBtn    = nullptr;
    QPushButton*  m_saveBtn       = nullptr;

    QMap<QString, QString> m_shortcuts;   // actionId -> 当前快捷键
    QMap<QString, QString> m_defaults;    // actionId -> 默认快捷键
};