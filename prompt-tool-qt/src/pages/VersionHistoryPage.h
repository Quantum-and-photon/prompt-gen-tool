#pragma once

// VersionHistoryPage.h — 版本历史：左侧版本列表 + 右侧对比详情

#include "BasePage.h"

#include <QList>
#include <QListWidget>
#include <QTextEdit>
#include <QLabel>
#include <QPushButton>

// 版本历史页面
class VersionHistoryPage : public BasePage
{
    Q_OBJECT
public:
    explicit VersionHistoryPage(QWidget* parent = nullptr);

private slots:
    void onBack();
    void onCompare();
    void onRestore();
    void onDownload();
    void onVersionChanged(int currentRow);

private:
    struct VersionInfo {
        QString version;
        QString time;
        QString author;
        QString summary;
        QString content;
        QString prevContent;
    };

    void buildUI();
    QWidget* createVersionListPanel();
    QWidget* createDetailPanel();
    void loadVersions();
    void updateDetail(int index);

    QListWidget* m_versionList;
    QList<VersionInfo> m_versions;

    QLabel*      m_versionNoLbl;
    QLabel*      m_timeLbl;
    QLabel*      m_authorLbl;
    QLabel*      m_summaryLbl;
    QTextEdit*   m_currentView;
    QTextEdit*   m_previousView;
    QPushButton* m_restoreBtn;
    QPushButton* m_downloadBtn;
};
