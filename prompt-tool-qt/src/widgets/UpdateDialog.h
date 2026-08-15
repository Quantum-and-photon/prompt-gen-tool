#pragma once

// ============================================================
//  UpdateDialog.h - 更新对话框
//  展示新版本信息 + 下载进度 + 立即更新/重启即更新操作
// ============================================================

#include <QDialog>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QTextEdit>

#include "core/UpdateService.h"

class UpdateDialog : public QDialog
{
    Q_OBJECT
public:
    explicit UpdateDialog(const ReleaseInfo& info, QWidget* parent = nullptr);

protected:
    void closeEvent(QCloseEvent* event) override;

private slots:
    void onUpdateClicked();
    void onCancelClicked();
    void onRestartClicked();
    void onProgress(int percent, qint64 received, qint64 total);
    void onDownloadFinished(bool success, const QString& filePath, const QString& error);

private:
    void buildUI();
    void setStateDownloading();
    void setStateDownloaded();

    ReleaseInfo m_info;

    QLabel* m_titleLabel = nullptr;
    QLabel* m_versionLabel = nullptr;
    QLabel* m_statusLabel = nullptr;
    QTextEdit* m_notesEdit = nullptr;
    QProgressBar* m_progress = nullptr;
    QPushButton* m_updateBtn = nullptr;
    QPushButton* m_cancelBtn = nullptr;
    QPushButton* m_restartBtn = nullptr;
    QPushButton* m_laterBtn = nullptr;
};
