#pragma once

// ============================================================
//  AboutPage.h - P-06 关于页面
//  版本信息 / 开源许可 / 更新检查 / 反馈渠道
// ============================================================

#include "BasePage.h"

#include <QLabel>
#include <QPushButton>
#include <QPixmap>
#include <QPainter>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QMessageBox>
#include <QCheckBox>

#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/UpdateService.h"

// 关于页面
class AboutPage : public BasePage
{
    Q_OBJECT
public:
    explicit AboutPage(QWidget* parent = nullptr);

protected:
    void refreshData() override;

private slots:
    void onCheckUpdate();
    void onUpdateAvailable(const ReleaseInfo& info);
    void onUpdateCheckFinished(bool hasUpdate, const QString& message);

private:
    void buildUI();
    QFrame* createInfoRow(const QString& icon, const QString& label, const QString& value);
    QPixmap createAppIcon(int size) const;

    QLabel*    m_versionLabel      = nullptr;
    QLabel*    m_updateStatusLabel = nullptr;
    QPushButton* m_checkBtn        = nullptr;
    QCheckBox* m_autoUpdateCheck   = nullptr;
    bool m_updateFromAbout = false;
};
