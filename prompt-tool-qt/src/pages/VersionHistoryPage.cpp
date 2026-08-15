// VersionHistoryPage.cpp — 版本历史实现

#include "VersionHistoryPage.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"
#include "core/PromptService.h"
#include "core/NavigationManager.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QFrame>
#include <QPushButton>
#include <QListWidget>
#include <QListWidgetItem>
#include <QSplitter>
#include <QTextEdit>
#include <QSet>
#include <QApplication>
#include <QClipboard>
#include <QFileDialog>
#include <QFile>
#include <QMessageBox>

// ============================================================
//  VersionHistoryPage — 版本历史
// ============================================================

VersionHistoryPage::VersionHistoryPage(QWidget* parent)
    : BasePage("版本历史", parent)
    , m_versionList(nullptr)
    , m_versionNoLbl(nullptr)
    , m_timeLbl(nullptr)
    , m_authorLbl(nullptr)
    , m_summaryLbl(nullptr)
    , m_currentView(nullptr)
    , m_previousView(nullptr)
    , m_restoreBtn(nullptr)
    , m_downloadBtn(nullptr)
{
    buildUI();
    loadVersions();

    // 选中第一项
    if (m_versionList->count() > 0) {
        m_versionList->setCurrentRow(0);
        updateDetail(0);
    }
}

void VersionHistoryPage::buildUI()
{
    // ---- 顶部操作栏：返回 + 标题 + 对比版本 ----
    auto* topBar = new QHBoxLayout;
    topBar->setSpacing(12);

    auto* backBtn    = createSecondaryButton("返回", "arrow-left");
    auto* titleLbl   = new QLabel("版本历史");
    titleLbl->setObjectName("H1Label");
    auto* compareBtn = createSecondaryButton("对比版本", "layers");

    topBar->addWidget(backBtn);
    topBar->addSpacing(4);
    topBar->addWidget(titleLbl);
    topBar->addStretch();
    topBar->addWidget(compareBtn);
    contentLayout()->addLayout(topBar);

    connect(backBtn,    &QPushButton::clicked, this, &VersionHistoryPage::onBack);
    connect(compareBtn, &QPushButton::clicked, this, &VersionHistoryPage::onCompare);

    // ---- 主区域：左版本列表(280) + 右详情(flex 1) ----
    auto* mainLayout = new QHBoxLayout;
    mainLayout->setSpacing(16);
    mainLayout->setContentsMargins(0, 0, 0, 0);

    auto* leftPanel = createVersionListPanel();
    leftPanel->setFixedWidth(280);
    mainLayout->addWidget(leftPanel);

    auto* rightPanel = createDetailPanel();
    mainLayout->addWidget(rightPanel, 1);

    contentLayout()->addLayout(mainLayout, 1);
}

// ------------------------------------------------------------
//  左侧版本列表
// ------------------------------------------------------------

QWidget* VersionHistoryPage::createVersionListPanel()
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);

    auto* titleRow = new QHBoxLayout;
    titleRow->setSpacing(8);
    auto* title = new QLabel("版本列表");
    title->setObjectName("SectionHeader");
    titleRow->addWidget(title);
    titleRow->addStretch();

    // 创建快照按钮
    auto* snapshotBtn = createPrimaryButton("创建快照", "save");
    snapshotBtn->setFixedHeight(30);
    connect(snapshotBtn, &QPushButton::clicked, this, [this]() {
        const QString pid = AppContext::instance().currentPromptId();
        if (pid.isEmpty()) {
            QMessageBox::information(this, QStringLiteral("提示"),
                QStringLiteral("请先选择一个提示词。"));
            return;
        }
        Prompt p = DatabaseManager::instance().getPrompt(pid);
        if (p.id.isEmpty()) {
            QMessageBox::warning(this, QStringLiteral("操作失败"),
                QStringLiteral("未找到当前提示词。"));
            return;
        }
        if (PromptService::instance().createVersionFromCurrent(p)) {
            QMessageBox::information(this, QStringLiteral("已创建快照"),
                QStringLiteral("已为当前提示词内容创建版本快照。"));
            loadVersions();
            if (m_versionList->count() > 0) {
                m_versionList->setCurrentRow(0);
                updateDetail(0);
            }
        } else {
            QMessageBox::warning(this, QStringLiteral("操作失败"),
                QStringLiteral("创建快照失败，请重试。"));
        }
    });
    titleRow->addWidget(snapshotBtn);
    cardLayout->addLayout(titleRow);

    m_versionList = new QListWidget;
    m_versionList->setObjectName("VersionList");
    m_versionList->setSpacing(2);
    m_versionList->setUniformItemSizes(false);
    connect(m_versionList, &QListWidget::currentRowChanged,
            this, &VersionHistoryPage::onVersionChanged);
    cardLayout->addWidget(m_versionList, 1);

    return card;
}

// ------------------------------------------------------------
//  右侧详情区
// ------------------------------------------------------------

QWidget* VersionHistoryPage::createDetailPanel()
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);

    // 版本信息卡片
    auto* title = new QLabel("版本信息");
    title->setObjectName("SectionHeader");
    cardLayout->addWidget(title);

    auto makeMuted = [](const QString& t) {
        auto* l = new QLabel(t);
        l->setObjectName("MutedLabel");
        return l;
    };

    auto* grid = new QGridLayout;
    grid->setSpacing(8);
    grid->addWidget(makeMuted("版本号"), 0, 0);
    m_versionNoLbl = new QLabel;
    m_versionNoLbl->setObjectName("MonoLabel");
    grid->addWidget(m_versionNoLbl, 0, 1);
    grid->addWidget(makeMuted("修改时间"), 1, 0);
    m_timeLbl = new QLabel;
    grid->addWidget(m_timeLbl, 1, 1);
    grid->addWidget(makeMuted("修改者"), 2, 0);
    m_authorLbl = new QLabel;
    grid->addWidget(m_authorLbl, 2, 1);
    grid->addWidget(makeMuted("变更说明"), 3, 0, Qt::AlignTop);
    m_summaryLbl = new QLabel;
    m_summaryLbl->setWordWrap(true);
    grid->addWidget(m_summaryLbl, 3, 1);
    grid->setColumnStretch(1, 1);
    cardLayout->addLayout(grid);

    // 对比区标题
    auto* compareTitle = new QLabel("提示词内容对比");
    compareTitle->setObjectName("SectionHeader");
    cardLayout->addWidget(compareTitle);

    auto* splitter = new QSplitter(Qt::Vertical);
    splitter->setHandleWidth(8);
    splitter->setChildrenCollapsible(false);

    // 上：当前版本
    auto* topFrame = new QFrame;
    auto* topLayout = new QVBoxLayout(topFrame);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(4);
    auto* topLbl = new QLabel("当前版本");
    topLbl->setObjectName("MutedLabel");
    topLayout->addWidget(topLbl);
    m_currentView = new QTextEdit;
    m_currentView->setReadOnly(true);
    m_currentView->setObjectName("MonoLabel");
    m_currentView->setFontFamily(Brand::FontMono);
    topLayout->addWidget(m_currentView);
    splitter->addWidget(topFrame);

    // 下：前一版本
    auto* bottomFrame = new QFrame;
    auto* bottomLayout = new QVBoxLayout(bottomFrame);
    bottomLayout->setContentsMargins(0, 0, 0, 0);
    bottomLayout->setSpacing(4);
    auto* bottomLbl = new QLabel("前一版本（差异行已标注）");
    bottomLbl->setObjectName("MutedLabel");
    bottomLayout->addWidget(bottomLbl);
    m_previousView = new QTextEdit;
    m_previousView->setReadOnly(true);
    m_previousView->setObjectName("MonoLabel");
    m_previousView->setFontFamily(Brand::FontMono);
    bottomLayout->addWidget(m_previousView);
    splitter->addWidget(bottomFrame);

    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({220, 220});
    cardLayout->addWidget(splitter, 1);

    // 操作栏：恢复此版本 + 下载版本
    auto* actionBar = new QHBoxLayout;
    actionBar->setSpacing(10);
    actionBar->addStretch();
    m_restoreBtn = createSecondaryButton("恢复此版本", "refresh-cw");
    m_downloadBtn = createSecondaryButton("下载版本", "download");
    actionBar->addWidget(m_restoreBtn);
    actionBar->addWidget(m_downloadBtn);
    cardLayout->addLayout(actionBar);

    connect(m_restoreBtn, &QPushButton::clicked, this, &VersionHistoryPage::onRestore);
    connect(m_downloadBtn, &QPushButton::clicked, this, &VersionHistoryPage::onDownload);

    return card;
}

// ------------------------------------------------------------
//  版本数据加载（真实数据）
// ------------------------------------------------------------

void VersionHistoryPage::loadVersions()
{
    m_versions.clear();
    m_versionList->clear();

    const QString pid = AppContext::instance().currentPromptId();
    if (pid.isEmpty()) {
        auto* empty = new QLabel(QStringLiteral("请先选择一个提示词"));
        empty->setObjectName("MutedLabel");
        empty->setAlignment(Qt::AlignCenter);
        auto* item = new QListWidgetItem;
        item->setSizeHint(QSize(0, 60));
        m_versionList->addItem(item);
        m_versionList->setItemWidget(item, empty);
        return;
    }

    // 当前提示词版本号，用于高亮
    const Prompt cur = DatabaseManager::instance().getPrompt(pid);
    const int curVersion = cur.version;

    QList<PromptVersion> raw = DatabaseManager::instance().versionsOf(pid);
    // 按版本号降序（最新在前）
    std::sort(raw.begin(), raw.end(),
              [](const PromptVersion& a, const PromptVersion& b) {
                  return a.versionNumber > b.versionNumber;
              });

    if (raw.isEmpty()) {
        auto* empty = new QLabel(QStringLiteral("暂无版本记录\n点击「创建快照」保存当前内容"));
        empty->setObjectName("MutedLabel");
        empty->setAlignment(Qt::AlignCenter);
        auto* item = new QListWidgetItem;
        item->setSizeHint(QSize(0, 80));
        m_versionList->addItem(item);
        m_versionList->setItemWidget(item, empty);
        return;
    }

    for (int i = 0; i < raw.size(); ++i) {
        VersionInfo info;
        info.version     = QStringLiteral("v%1").arg(raw[i].versionNumber);
        info.time        = raw[i].createdAt.isValid()
                           ? raw[i].createdAt.toString("yyyy-MM-dd HH:mm")
                           : QStringLiteral("—");
        info.author      = raw[i].createdBy.isEmpty() ? QStringLiteral("—") : raw[i].createdBy;
        info.summary     = raw[i].changeNote.isEmpty() ? QStringLiteral("（无变更说明）") : raw[i].changeNote;
        info.content     = raw[i].content;
        info.prevContent = (i + 1 < raw.size()) ? raw[i + 1].content : QString();
        m_versions.append(info);
    }

    // 填充 QListWidget
    for (int i = 0; i < m_versions.size(); ++i) {
        const auto& info = m_versions[i];
        const bool isCurrent = (curVersion > 0 && raw[i].versionNumber == curVersion);

        auto* itemWidget = new QWidget;
        itemWidget->setObjectName("VersionItem");
        auto* l = new QVBoxLayout(itemWidget);
        l->setContentsMargins(10, 10, 10, 10);
        l->setSpacing(3);

        auto* vRow = new QHBoxLayout;
        vRow->setSpacing(6);
        auto* vLbl = new QLabel(info.version);
        vLbl->setStyleSheet("color:#a5b4fc; font-family: monospace; font-weight:600;");
        vRow->addWidget(vLbl);
        if (isCurrent) {
            auto* curTag = new QLabel(QStringLiteral("当前"));
            curTag->setStyleSheet(
                "background-color:#22c55e; color:#1e1b4b; border-radius:6px; "
                "padding:1px 6px; font-size:10px; font-weight:600;");
            vRow->addWidget(curTag);
        }
        vRow->addStretch();
        auto* tLbl = new QLabel(info.time);
        tLbl->setStyleSheet("color:#52525b; font-size:10px;");
        vRow->addWidget(tLbl);
        l->addLayout(vRow);

        auto* aLbl = new QLabel("修改者：" + info.author);
        aLbl->setStyleSheet("color:#71717a; font-size:11px;");
        l->addWidget(aLbl);

        auto* sLbl = new QLabel(info.summary);
        sLbl->setStyleSheet("color:#e4e4e7; font-size:12px;");
        sLbl->setWordWrap(true);
        l->addWidget(sLbl);

        auto* item = new QListWidgetItem;
        item->setSizeHint(QSize(0, 96));
        m_versionList->addItem(item);
        m_versionList->setItemWidget(item, itemWidget);
    }
}

// ------------------------------------------------------------
//  详情更新（含差异高亮）
// ------------------------------------------------------------

void VersionHistoryPage::updateDetail(int index)
{
    if (index < 0 || index >= m_versions.size()) {
        m_versionNoLbl->setText(QStringLiteral("—"));
        m_timeLbl->setText(QStringLiteral("—"));
        m_authorLbl->setText(QStringLiteral("—"));
        m_summaryLbl->setText(QStringLiteral("暂无版本记录"));
        m_currentView->clear();
        m_previousView->clear();
        return;
    }
    const auto& info = m_versions[index];

    m_versionNoLbl->setText(info.version);
    m_timeLbl->setText(info.time);
    m_authorLbl->setText(info.author);
    m_summaryLbl->setText(info.summary);

    // 简单逐行差异对比（保留空行，避免空行被误判为差异）
    const QStringList curLines  = info.content.split('\n');
    const QStringList prevLines = info.prevContent.split('\n');

    QSet<QString> curSet(curLines.begin(), curLines.end());
    QSet<QString> prevSet(prevLines.begin(), prevLines.end());

    // 当前版本：新增行绿色背景
    QString curHtml = QStringLiteral(
        "<div style='font-family: monospace; color:#e4e4e7; font-size:12px;'>");
    for (const QString& line : curLines) {
        const bool added = !prevSet.contains(line);
        QString esc = line.toHtmlEscaped();
        if (esc.isEmpty()) esc = "&nbsp;";
        if (added) {
            curHtml += QStringLiteral(
                "<div style='background-color:#16331f; padding:1px 4px;'>+ %1</div>").arg(esc);
        } else {
            curHtml += QStringLiteral(
                "<div style='padding:1px 4px;'>&nbsp;&nbsp;%1</div>").arg(esc);
        }
    }
    curHtml += "</div>";
    m_currentView->setHtml(curHtml);

    // 前一版本：删除行红色背景
    QString prevHtml = QStringLiteral(
        "<div style='font-family: monospace; color:#e4e4e7; font-size:12px;'>");
    if (info.prevContent.isEmpty()) {
        prevHtml += QStringLiteral(
            "<div style='color:#71717a;'>&nbsp;（无前一版本）</div>");
    } else {
        for (const QString& line : prevLines) {
            const bool removed = !curSet.contains(line);
            QString esc = line.toHtmlEscaped();
            if (esc.isEmpty()) esc = "&nbsp;";
            if (removed) {
                prevHtml += QStringLiteral(
                    "<div style='background-color:#3a1717; padding:1px 4px;'>- %1</div>").arg(esc);
            } else {
                prevHtml += QStringLiteral(
                    "<div style='padding:1px 4px;'>&nbsp;&nbsp;%1</div>").arg(esc);
            }
        }
    }
    prevHtml += "</div>";
    m_previousView->setHtml(prevHtml);
}

// ------------------------------------------------------------
//  槽函数
// ------------------------------------------------------------

void VersionHistoryPage::onBack()
{
    NavigationManager::instance().navigateTo("page-prompt-detail");
}

void VersionHistoryPage::onVersionChanged(int currentRow)
{
    updateDetail(currentRow);
}

void VersionHistoryPage::onCompare()
{
    const int row = m_versionList->currentRow();
    if (row < 0 || row >= m_versions.size()) {
        QMessageBox::information(this, QStringLiteral("版本对比"),
            QStringLiteral("暂无可对比的版本。"));
        return;
    }
    updateDetail(row); // 差异对比已在视图中呈现
    QMessageBox::information(this, QStringLiteral("版本对比"),
        QStringLiteral("已高亮显示 %1 与前一版本的差异：\n绿色行=新增，红色行=删除。")
            .arg(m_versions[row].version));
}

void VersionHistoryPage::onRestore()
{
    const int row = m_versionList->currentRow();
    if (row < 0 || row >= m_versions.size()) {
        QMessageBox::information(this, QStringLiteral("恢复版本"),
            QStringLiteral("请先选择一个版本。"));
        return;
    }
    const auto& info = m_versions[row];
    const QString pid = AppContext::instance().currentPromptId();
    if (pid.isEmpty()) return;

    const auto ret = QMessageBox::question(this,
        QStringLiteral("恢复版本"),
        QStringLiteral("确认将提示词恢复到 %1 ？\n此操作将以该版本内容覆盖当前内容。")
            .arg(info.version),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    Prompt p = DatabaseManager::instance().getPrompt(pid);
    if (p.id.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("操作失败"),
            QStringLiteral("未找到当前提示词。"));
        return;
    }
    p.content = info.content;
    p.updatedAt = QDateTime::currentDateTime();
    if (PromptService::instance().savePrompt(p)) {
        QMessageBox::information(this, QStringLiteral("已恢复"),
            QStringLiteral("已恢复到 %1。").arg(info.version));
        loadVersions();
        if (m_versionList->count() > 0) {
            m_versionList->setCurrentRow(0);
            updateDetail(0);
        }
    } else {
        QMessageBox::warning(this, QStringLiteral("操作失败"),
            QStringLiteral("恢复版本失败，请重试。"));
    }
}

void VersionHistoryPage::onDownload()
{
    const int row = m_versionList->currentRow();
    if (row < 0 || row >= m_versions.size()) return;
    const QString path = QFileDialog::getSaveFileName(this,
        QStringLiteral("保存版本"),
        m_versions[row].version + ".txt",
        QStringLiteral("文本文件 (*.txt)"));
    if (path.isEmpty()) return;

    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        file.write(m_versions[row].content.toUtf8());
        file.close();
        QMessageBox::information(this, QStringLiteral("下载完成"),
            QStringLiteral("已保存到：%1").arg(path));
    } else {
        QMessageBox::warning(this, QStringLiteral("下载失败"),
            QStringLiteral("无法写入文件：%1").arg(path));
    }
}
