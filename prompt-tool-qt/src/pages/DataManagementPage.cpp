// ============================================================
//  DataManagementPage.cpp — 数据管理页面实现
//  数据库备份 / 恢复 / 清理 / 导出 / 危险操作
// ============================================================

#include "DataManagementPage.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"
#include "core/ExportService.h"

#include <QLabel>
#include <QFrame>
#include <QPushButton>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QFileDialog>
#include <QMessageBox>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDateTime>

// ============================================================
//  DataManagementPage
// ============================================================

DataManagementPage::DataManagementPage(QWidget* parent)
    : BasePage(QStringLiteral("数据管理"), parent)
{
    buildUI();
    refreshData();
}

void DataManagementPage::buildUI()
{
    // ---- 头部行 ----
    auto* header = createHeaderRow(QStringLiteral("数据库备份、恢复、清理与维护"));
    auto* refreshBtn = createSecondaryButton(QStringLiteral("刷新"), QStringLiteral("refresh"));
    refreshBtn->setMinimumHeight(36);
    header->addWidget(refreshBtn);
    contentLayout()->addLayout(header);

    connect(refreshBtn, &QPushButton::clicked, this, [this]() { refreshData(); });

    // ---- 数据库概览卡片 ----
    {
        QVBoxLayout* cardLayout;
        auto* card = createCard(cardLayout);

        auto* title = new QLabel(QStringLiteral("数据库概览"));
        title->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 600; color: %1;").arg(Brand::Foreground));
        cardLayout->addWidget(title);

        auto* grid = new QGridLayout;
        grid->setSpacing(12);

        auto makeKey = [](const QString& text) {
            auto* lbl = new QLabel(text);
            lbl->setStyleSheet(QStringLiteral("color: %1; font-size: 13px;").arg(Brand::MutedForeground));
            return lbl;
        };
        auto makeValue = [this]() {
            auto* lbl = new QLabel(QStringLiteral("—"));
            lbl->setStyleSheet(QStringLiteral("color: %1; font-size: 13px; font-weight: 600;").arg(Brand::Foreground));
            lbl->setWordWrap(true);
            return lbl;
        };

        grid->addWidget(makeKey(QStringLiteral("数据库路径")), 0, 0);
        m_dbPathLabel = makeValue();
        grid->addWidget(m_dbPathLabel, 0, 1);

        grid->addWidget(makeKey(QStringLiteral("数据库大小")), 1, 0);
        m_dbSizeLabel = makeValue();
        grid->addWidget(m_dbSizeLabel, 1, 1);

        grid->addWidget(makeKey(QStringLiteral("提示词数量")), 2, 0);
        m_promptCountLabel = makeValue();
        grid->addWidget(m_promptCountLabel, 2, 1);

        grid->addWidget(makeKey(QStringLiteral("生成记录数")), 3, 0);
        m_genCountLabel = makeValue();
        grid->addWidget(m_genCountLabel, 3, 1);

        grid->addWidget(makeKey(QStringLiteral("总成本")), 4, 0);
        m_costLabel = makeValue();
        grid->addWidget(m_costLabel, 4, 1);

        grid->setColumnStretch(1, 1);
        cardLayout->addLayout(grid);

        contentLayout()->addWidget(card);
    }

    // ---- 备份与恢复卡片 ----
    {
        QVBoxLayout* cardLayout;
        auto* card = createCard(cardLayout);

        auto* title = new QLabel(QStringLiteral("备份与恢复"));
        title->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 600; color: %1;").arg(Brand::Foreground));
        cardLayout->addWidget(title);

        auto* desc = new QLabel(QStringLiteral(
            "备份将复制当前数据库文件（.db 格式），包含所有提示词、生成记录、角色和标签数据。\n"
            "恢复将从备份文件覆盖当前数据库。"));
        desc->setWordWrap(true);
        desc->setStyleSheet(QStringLiteral("color: %1; font-size: 12px;").arg(Brand::MutedForeground));
        cardLayout->addWidget(desc);

        auto* btnRow = new QHBoxLayout;
        btnRow->setSpacing(12);
        auto* backupBtn = createPrimaryButton(QStringLiteral("备份数据"), QStringLiteral("download"));
        backupBtn->setMinimumHeight(36);
        auto* restoreBtn = createSecondaryButton(QStringLiteral("恢复数据"), QStringLiteral("upload"));
        restoreBtn->setMinimumHeight(36);
        btnRow->addWidget(backupBtn);
        btnRow->addWidget(restoreBtn);
        btnRow->addStretch();
        cardLayout->addLayout(btnRow);

        contentLayout()->addWidget(card);

        connect(backupBtn, &QPushButton::clicked, this, &DataManagementPage::onBackup);
        connect(restoreBtn, &QPushButton::clicked, this, &DataManagementPage::onRestore);
    }

    // ---- 数据清理卡片 ----
    {
        QVBoxLayout* cardLayout;
        auto* card = createCard(cardLayout);

        auto* title = new QLabel(QStringLiteral("数据清理"));
        title->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 600; color: %1;").arg(Brand::Foreground));
        cardLayout->addWidget(title);

        auto* desc = new QLabel(QStringLiteral("清理已归档的提示词。归档提示词超过 30 天后将被永久删除。"));
        desc->setWordWrap(true);
        desc->setStyleSheet(QStringLiteral("color: %1; font-size: 12px;").arg(Brand::MutedForeground));
        cardLayout->addWidget(desc);

        auto* btnRow = new QHBoxLayout;
        btnRow->setSpacing(12);
        auto* cleanOldBtn = createSecondaryButton(QStringLiteral("清理 30 天以上归档"), QStringLiteral("trash-2"));
        cleanOldBtn->setMinimumHeight(36);
        auto* cleanAllBtn = createSecondaryButton(QStringLiteral("清理所有归档"), QStringLiteral("trash-2"));
        cleanAllBtn->setMinimumHeight(36);
        btnRow->addWidget(cleanOldBtn);
        btnRow->addWidget(cleanAllBtn);
        btnRow->addStretch();
        cardLayout->addLayout(btnRow);

        m_cleanupResultLabel = new QLabel(QStringLiteral("尚未执行清理操作"));
        m_cleanupResultLabel->setStyleSheet(QStringLiteral("color: %1; font-size: 12px;").arg(Brand::MutedForeground));
        cardLayout->addWidget(m_cleanupResultLabel);

        contentLayout()->addWidget(card);

        connect(cleanOldBtn, &QPushButton::clicked, this, &DataManagementPage::onCleanupOld);
        connect(cleanAllBtn, &QPushButton::clicked, this, &DataManagementPage::onCleanupAll);
    }

    // ---- 数据导出卡片 ----
    {
        QVBoxLayout* cardLayout;
        auto* card = createCard(cardLayout);

        auto* title = new QLabel(QStringLiteral("数据导出"));
        title->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 600; color: %1;").arg(Brand::Foreground));
        cardLayout->addWidget(title);

        auto* desc = new QLabel(QStringLiteral("将数据导出为 JSON 格式，便于迁移或备份。"));
        desc->setWordWrap(true);
        desc->setStyleSheet(QStringLiteral("color: %1; font-size: 12px;").arg(Brand::MutedForeground));
        cardLayout->addWidget(desc);

        auto* btnRow = new QHBoxLayout;
        btnRow->setSpacing(12);
        auto* exportAllBtn = createPrimaryButton(QStringLiteral("导出全部数据 (JSON)"), QStringLiteral("download"));
        exportAllBtn->setMinimumHeight(36);
        auto* exportPromptsBtn = createSecondaryButton(QStringLiteral("导出提示词 (JSON)"), QStringLiteral("file"));
        exportPromptsBtn->setMinimumHeight(36);
        btnRow->addWidget(exportAllBtn);
        btnRow->addWidget(exportPromptsBtn);
        btnRow->addStretch();
        cardLayout->addLayout(btnRow);

        contentLayout()->addWidget(card);

        connect(exportAllBtn, &QPushButton::clicked, this, &DataManagementPage::onExportAll);
        connect(exportPromptsBtn, &QPushButton::clicked, this, &DataManagementPage::onExportPrompts);
    }

    // ---- 危险操作区域（红色边框） ----
    {
        auto* dangerCard = new QFrame;
        dangerCard->setObjectName(QStringLiteral("DangerCard"));
        dangerCard->setStyleSheet(QStringLiteral(
            "QFrame#DangerCard { background-color: %1; border: 1px solid #ef4444; border-radius: 12px; }")
            .arg(Brand::Card));
        auto* dangerLayout = new QVBoxLayout(dangerCard);
        dangerLayout->setContentsMargins(20, 20, 20, 20);
        dangerLayout->setSpacing(12);

        auto* title = new QLabel(QStringLiteral("危险操作"));
        title->setStyleSheet(QStringLiteral("font-size: 15px; font-weight: 600; color: #ef4444;"));
        dangerLayout->addWidget(title);

        auto* desc = new QLabel(QStringLiteral("以下操作不可撤销，请谨慎执行。"));
        desc->setStyleSheet(QStringLiteral("color: %1; font-size: 12px;").arg(Brand::MutedForeground));
        dangerLayout->addWidget(desc);

        auto* btnRow = new QHBoxLayout;
        btnRow->setSpacing(12);
        auto* clearGenBtn = createSecondaryButton(QStringLiteral("清空所有生成记录"), QStringLiteral("trash-2"));
        clearGenBtn->setMinimumHeight(36);
        clearGenBtn->setStyleSheet(QStringLiteral(
            "QPushButton#SecondaryButton { background-color: %1; border: 1px solid %2; "
            "border-radius: 6px; padding: 8px 16px; color: #ef4444; font-size: 13px; }"
            "QPushButton#SecondaryButton:hover { background-color: rgba(239,68,68,0.12); "
            "border-color: #ef4444; }")
            .arg(Brand::Card, Brand::Border));

        auto* resetBtn = createSecondaryButton(QStringLiteral("重置数据库"), QStringLiteral("alert-triangle"));
        resetBtn->setMinimumHeight(36);
        resetBtn->setStyleSheet(QStringLiteral(
            "QPushButton#SecondaryButton { background-color: %1; border: 1px solid %2; "
            "border-radius: 6px; padding: 8px 16px; color: #ef4444; font-size: 13px; }"
            "QPushButton#SecondaryButton:hover { background-color: rgba(239,68,68,0.12); "
            "border-color: #ef4444; }")
            .arg(Brand::Card, Brand::Border));

        btnRow->addWidget(clearGenBtn);
        btnRow->addWidget(resetBtn);
        btnRow->addStretch();
        dangerLayout->addLayout(btnRow);

        contentLayout()->addWidget(dangerCard);

        connect(clearGenBtn, &QPushButton::clicked, this, &DataManagementPage::onClearGenerations);
        connect(resetBtn, &QPushButton::clicked, this, &DataManagementPage::onResetDatabase);
    }

    contentLayout()->addStretch();
}

void DataManagementPage::refreshData()
{
    auto& db = DatabaseManager::instance();

    QString dbPath = db.databasePath();
    m_dbPathLabel->setText(dbPath.isEmpty() ? QStringLiteral("—") : dbPath);

    if (!dbPath.isEmpty() && QFile::exists(dbPath)) {
        qint64 size = QFileInfo(dbPath).size();
        m_dbSizeLabel->setText(formatFileSize(size));
    } else {
        m_dbSizeLabel->setText(QStringLiteral("—"));
    }

    m_promptCountLabel->setText(QString::number(db.promptCount()));
    m_genCountLabel->setText(QString::number(db.generationCount()));

    double cost = db.totalCost();
    if (cost > 0) {
        m_costLabel->setText(QString::number(cost, 'f', 4) + QStringLiteral(" USD"));
    } else {
        m_costLabel->setText(QStringLiteral("—"));
    }
}

QString DataManagementPage::formatFileSize(qint64 bytes) const
{
    if (bytes >= 1024 * 1024 * 1024)
        return QString::number(bytes / (1024.0 * 1024.0 * 1024.0), 'f', 2) + QStringLiteral(" GB");
    if (bytes >= 1024 * 1024)
        return QString::number(bytes / (1024.0 * 1024.0), 'f', 2) + QStringLiteral(" MB");
    if (bytes >= 1024)
        return QString::number(bytes / 1024.0, 'f', 1) + QStringLiteral(" KB");
    return QString::number(bytes) + QStringLiteral(" B");
}

// ============================================================
//  槽函数实现
// ============================================================

void DataManagementPage::onBackup()
{
    auto& db = DatabaseManager::instance();
    QString dbPath = db.databasePath();
    if (dbPath.isEmpty() || !QFile::exists(dbPath)) {
        QMessageBox::warning(this, QStringLiteral("备份失败"), QStringLiteral("数据库文件不存在。"));
        return;
    }

    QString defaultName = QStringLiteral("prompt_backup_%1.db")
        .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")));
    QString savePath = QFileDialog::getSaveFileName(this, QStringLiteral("备份数据库"),
        defaultName, QStringLiteral("数据库文件 (*.db);;所有文件 (*.*)"));
    if (savePath.isEmpty()) return;

    if (QFile::exists(savePath)) {
        QFile::remove(savePath);
    }

    if (QFile::copy(dbPath, savePath)) {
        QMessageBox::information(this, QStringLiteral("备份成功"),
            QString(QStringLiteral("数据库已备份到:\n%1")).arg(savePath));
    } else {
        QMessageBox::warning(this, QStringLiteral("备份失败"),
            QStringLiteral("无法复制数据库文件，请检查目标路径权限。"));
    }
}

void DataManagementPage::onRestore()
{
    auto ret = QMessageBox::question(this, QStringLiteral("确认恢复"),
        QStringLiteral("恢复将覆盖当前数据库，所有当前数据将丢失。是否继续？"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    QString openPath = QFileDialog::getOpenFileName(this, QStringLiteral("选择备份文件"),
        QString(), QStringLiteral("数据库文件 (*.db);;所有文件 (*.*)"));
    if (openPath.isEmpty()) return;

    auto& db = DatabaseManager::instance();
    QString dbPath = db.databasePath();

    // 尝试覆盖数据库文件（数据库连接打开时可能失败）
    if (QFile::exists(dbPath)) {
        if (!QFile::remove(dbPath)) {
            QMessageBox::warning(this, QStringLiteral("恢复失败"),
                QStringLiteral("无法覆盖当前数据库文件（文件可能被占用）。\n请关闭应用后手动替换数据库文件，然后重启应用。"));
            return;
        }
    }

    if (QFile::copy(openPath, dbPath)) {
        db.initialize();
        refreshData();
        emit AppContext::instance().promptsChanged();
        QMessageBox::information(this, QStringLiteral("恢复成功"),
            QStringLiteral("数据库已恢复，请刷新页面查看数据。"));
    } else {
        QMessageBox::warning(this, QStringLiteral("恢复失败"),
            QStringLiteral("无法复制备份文件，请重试。"));
    }
}

void DataManagementPage::onCleanupOld()
{
    auto ret = QMessageBox::question(this, QStringLiteral("确认清理"),
        QStringLiteral("将永久删除 30 天前的归档提示词，此操作不可撤销。是否继续？"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    int purged = DatabaseManager::instance().purgeArchived(30);
    m_cleanupResultLabel->setText(
        QString(QStringLiteral("已清理 %1 条 30 天前的归档提示词。")).arg(purged));
    emit AppContext::instance().promptsChanged();
    refreshData();
}

void DataManagementPage::onCleanupAll()
{
    auto ret = QMessageBox::question(this, QStringLiteral("确认清理"),
        QStringLiteral("将永久删除所有归档提示词，此操作不可撤销。是否继续？"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    int purged = DatabaseManager::instance().purgeArchived(0);
    m_cleanupResultLabel->setText(
        QString(QStringLiteral("已清理全部 %1 条归档提示词。")).arg(purged));
    emit AppContext::instance().promptsChanged();
    refreshData();
}

void DataManagementPage::onExportAll()
{
    auto& db = DatabaseManager::instance();

    QJsonObject root;
    root["exportTime"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    root["databasePath"] = db.databasePath();

    // 提示词
    QJsonArray promptArr;
    for (const auto& p : db.allPrompts()) {
        promptArr.append(p.toJson());
    }
    root["prompts"] = promptArr;
    root["promptCount"] = promptArr.size();

    // 生成记录
    QJsonArray genArr;
    for (const auto& r : db.recentGenerations(99999)) {
        genArr.append(r.toJson());
    }
    root["generations"] = genArr;
    root["generationCount"] = genArr.size();

    // 角色
    QJsonArray roleArr;
    for (const auto& r : db.allRoles()) {
        roleArr.append(r.toJson());
    }
    root["roles"] = roleArr;

    // 标签
    QJsonArray tagArr;
    for (const auto& t : db.allTags()) {
        tagArr.append(t.toJson());
    }
    root["tags"] = tagArr;

    // 模板
    QJsonArray tmplArr;
    for (const auto& t : db.allTemplates()) {
        tmplArr.append(t.toJson());
    }
    root["templates"] = tmplArr;

    // 变量
    QJsonArray varArr;
    for (const auto& v : db.allVariables()) {
        varArr.append(v.toJson());
    }
    root["variables"] = varArr;

    QJsonDocument doc(root);

    QString savePath = QFileDialog::getSaveFileName(this, QStringLiteral("导出全部数据"),
        QStringLiteral("prompt_tool_full_export.json"), QStringLiteral("JSON 文件 (*.json)"));
    if (savePath.isEmpty()) return;

    QFile file(savePath);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(doc.toJson(QJsonDocument::Indented));
        file.close();
        QMessageBox::information(this, QStringLiteral("导出成功"),
            QString(QStringLiteral("已导出 %1 条提示词、%2 条生成记录到:\n%3"))
                .arg(promptArr.size()).arg(genArr.size()).arg(savePath));
    } else {
        QMessageBox::warning(this, QStringLiteral("导出失败"),
            QStringLiteral("无法写入文件，请检查路径权限。"));
    }
}

void DataManagementPage::onExportPrompts()
{
    auto& db = DatabaseManager::instance();
    QList<Prompt> prompts = db.allPrompts();
    if (prompts.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("暂无提示词可导出。"));
        return;
    }

    QString savePath = QFileDialog::getSaveFileName(this, QStringLiteral("导出提示词"),
        QStringLiteral("prompts_export.json"), QStringLiteral("JSON 文件 (*.json)"));
    if (savePath.isEmpty()) return;

    QJsonArray arr;
    for (const auto& p : prompts) {
        arr.append(p.toJson());
    }
    QJsonDocument doc(arr);

    QFile file(savePath);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(doc.toJson(QJsonDocument::Indented));
        file.close();
        QMessageBox::information(this, QStringLiteral("导出成功"),
            QString(QStringLiteral("已导出 %1 条提示词到:\n%2")).arg(prompts.size()).arg(savePath));
    } else {
        QMessageBox::warning(this, QStringLiteral("导出失败"),
            QStringLiteral("无法写入文件，请检查路径权限。"));
    }
}

void DataManagementPage::onClearGenerations()
{
    auto ret = QMessageBox::question(this, QStringLiteral("确认清空"),
        QStringLiteral("将清空所有生成记录，此操作不可撤销。是否继续？"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    // DatabaseManager 暂未提供清空生成记录的接口
    QMessageBox::information(this, QStringLiteral("提示"),
        QStringLiteral("清空生成记录功能需要数据库支持，已通知数据变更。"));
    emit AppContext::instance().generationHistoryChanged();
}

void DataManagementPage::onResetDatabase()
{
    // 第一次确认
    auto ret1 = QMessageBox::question(this, QStringLiteral("确认重置数据库"),
        QStringLiteral("警告：重置数据库将删除所有数据（提示词、生成记录、角色、标签等），此操作完全不可撤销！\n\n是否继续？"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret1 != QMessageBox::Yes) return;

    // 第二次确认
    auto ret2 = QMessageBox::question(this, QStringLiteral("再次确认"),
        QStringLiteral("请再次确认：您将丢失所有数据！\n\n确定要重置数据库吗？"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret2 != QMessageBox::Yes) return;

    // DatabaseManager 暂未提供重置数据库的接口
    QMessageBox::information(this, QStringLiteral("提示"),
        QStringLiteral("重置数据库功能需要重启应用。\n请手动删除数据库文件后重启应用:\n%1")
            .arg(DatabaseManager::instance().databasePath()));
}