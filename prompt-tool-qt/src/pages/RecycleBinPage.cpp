// ============================================================
//  RecycleBinPage.cpp — 回收站页面实现
//  管理已归档（软删除）的提示词，支持恢复和永久删除
// ============================================================

#include "RecycleBinPage.h"
#include "widgets/StatCard.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"

#include <QTableWidget>
#include <QHeaderView>
#include <QPushButton>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFrame>
#include <QLabel>
#include <QMenu>
#include <QAction>
#include <QMessageBox>
#include <QTableWidgetItem>

// ============================================================
//  Helper functions
// ============================================================

namespace {
    QString typeToString(PromptType type)
    {
        switch (type) {
        case PromptType::Text:     return QStringLiteral("文本");
        case PromptType::Image:    return QStringLiteral("图片");
        case PromptType::Video:    return QStringLiteral("视频");
        case PromptType::Audio:    return QStringLiteral("音频");
        case PromptType::Software: return QStringLiteral("软件");
        }
        return QStringLiteral("文本");
    }
}

// ============================================================
//  RecycleBinPage
// ============================================================

RecycleBinPage::RecycleBinPage(QWidget* parent)
    : BasePage(QStringLiteral("回收站"), parent)
{
    buildUI();
    refreshData();

    connect(&AppContext::instance(), &AppContext::promptsChanged, this, [this]() { refreshData(); });
}

void RecycleBinPage::buildUI()
{
    // ---- 头部行：标题 + 描述 + 清空回收站按钮 ----
    auto* header = createHeaderRow(QStringLiteral("管理已删除的提示词，可恢复或永久删除"));
    auto* clearBtn = createSecondaryButton(QStringLiteral("清空回收站"), QStringLiteral("trash-2"));
    clearBtn->setMinimumHeight(36);
    clearBtn->setStyleSheet(QStringLiteral(
        "QPushButton#SecondaryButton { background-color: %1; border: 1px solid %2; "
        "border-radius: 6px; padding: 8px 16px; color: #ef4444; font-size: 13px; }"
        "QPushButton#SecondaryButton:hover { background-color: rgba(239,68,68,0.12); "
        "border-color: #ef4444; }")
        .arg(Brand::Card, Brand::Border));
    header->addWidget(clearBtn);
    contentLayout()->addLayout(header);

    connect(clearBtn, &QPushButton::clicked, this, &RecycleBinPage::onClearAll);

    // ---- 统计行 ----
    auto* statsLayout = new QHBoxLayout;
    statsLayout->setSpacing(16);
    m_statArchived = new StatCard(QStringLiteral("trash-2"), QStringLiteral("已归档"), QStringLiteral("—"), QString(), false);
    statsLayout->addWidget(m_statArchived);
    statsLayout->addStretch();
    contentLayout()->addLayout(statsLayout);

    // ---- 表格 ----
    m_table = new QTableWidget(0, 4);
    m_table->setObjectName(QStringLiteral("RecycleTable"));
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(false);
    m_table->verticalHeader()->setVisible(false);
    m_table->setStyleSheet(QStringLiteral(
        "QTableWidget { background-color: %1; border: 1px solid %2; border-radius: 8px; "
        "gridline-color: %2; color: %3; font-size: 13px; }"
        "QTableWidget::item { padding: 8px 6px; border: none; }"
        "QTableWidget::item:selected { background-color: rgba(129,140,248,0.18); color: %4; }"
        "QHeaderView::section { background-color: %5; color: %3; padding: 8px 6px; "
        "border: none; border-bottom: 1px solid %2; font-weight: 600; }")
        .arg(Brand::Card, Brand::Border, Brand::Foreground, Brand::PrimaryLight, Brand::Popover));

    QStringList headers = {
        QStringLiteral("名称"),
        QStringLiteral("类型"),
        QStringLiteral("删除时间"),
        QStringLiteral("操作")
    };
    m_table->setHorizontalHeaderLabels(headers);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setHighlightSections(false);

    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_table, &QTableWidget::customContextMenuRequested,
            this, &RecycleBinPage::onContextMenu);

    contentLayout()->addWidget(m_table, 1);

    // ---- 空状态 ----
    m_emptyLabel = new QLabel(QStringLiteral("回收站为空"));
    m_emptyLabel->setObjectName(QStringLiteral("MutedLabel"));
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setStyleSheet(QStringLiteral(
        "font-size: 15px; padding: 60px; color: %1;").arg(Brand::MutedForeground));
    m_emptyLabel->setVisible(false);
    contentLayout()->addWidget(m_emptyLabel);
}

void RecycleBinPage::refreshData()
{
    auto& db = DatabaseManager::instance();
    m_archived = db.archivedPrompts();

    // 更新统计
    m_statArchived->setValue(QString::number(m_archived.size()));

    // 填充表格
    populateTable(m_archived);

    // 切换空状态
    if (m_archived.isEmpty()) {
        m_table->setVisible(false);
        m_emptyLabel->setVisible(true);
    } else {
        m_table->setVisible(true);
        m_emptyLabel->setVisible(false);
    }
}

void RecycleBinPage::populateTable(const QList<Prompt>& prompts)
{
    m_table->setRowCount(0);
    m_table->setRowCount(prompts.size());

    for (int i = 0; i < prompts.size(); ++i) {
        const auto& p = prompts[i];

        // 名称
        auto* nameItem = new QTableWidgetItem(p.title.isEmpty() ? QStringLiteral("未命名") : p.title);
        nameItem->setData(Qt::UserRole, p.id);
        m_table->setItem(i, 0, nameItem);

        // 类型
        auto* typeItem = new QTableWidgetItem(typeToString(p.type));
        typeItem->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(i, 1, typeItem);

        // 删除时间
        QString timeStr = p.updatedAt.isValid()
            ? p.updatedAt.toString(QStringLiteral("yyyy-MM-dd HH:mm"))
            : QStringLiteral("—");
        auto* timeItem = new QTableWidgetItem(timeStr);
        timeItem->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(i, 2, timeItem);

        // 操作按钮
        m_table->setCellWidget(i, 3, createActionButtons(p.id));
    }
}

QWidget* RecycleBinPage::createActionButtons(const QString& promptId)
{
    auto* widget = new QWidget;
    auto* layout = new QHBoxLayout(widget);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->setSpacing(6);

    // 恢复按钮（绿色 play 图标）
    auto* restoreBtn = new QPushButton;
    restoreBtn->setIcon(IconLoader::load(QStringLiteral("play"), 14, QStringLiteral("#22c55e")));
    restoreBtn->setFixedSize(30, 30);
    restoreBtn->setCursor(Qt::PointingHandCursor);
    restoreBtn->setToolTip(QStringLiteral("恢复"));
    restoreBtn->setStyleSheet(QStringLiteral(
        "QPushButton { background-color: %1; border: 1px solid %2; border-radius: 6px; }"
        "QPushButton:hover { background-color: rgba(34,197,94,0.15); border-color: #22c55e; }")
        .arg(Brand::Popover, Brand::Border));
    layout->addWidget(restoreBtn);

    // 永久删除按钮（红色 trash-2 图标）
    auto* deleteBtn = new QPushButton;
    deleteBtn->setIcon(IconLoader::load(QStringLiteral("trash-2"), 14, QStringLiteral("#ef4444")));
    deleteBtn->setFixedSize(30, 30);
    deleteBtn->setCursor(Qt::PointingHandCursor);
    deleteBtn->setToolTip(QStringLiteral("永久删除"));
    deleteBtn->setStyleSheet(QStringLiteral(
        "QPushButton { background-color: %1; border: 1px solid %2; border-radius: 6px; }"
        "QPushButton:hover { background-color: rgba(239,68,68,0.15); border-color: #ef4444; }")
        .arg(Brand::Popover, Brand::Border));
    layout->addWidget(deleteBtn);

    connect(restoreBtn, &QPushButton::clicked, this, [this, promptId]() {
        restorePrompt(promptId);
    });
    connect(deleteBtn, &QPushButton::clicked, this, [this, promptId]() {
        purgePrompt(promptId);
    });

    return widget;
}

void RecycleBinPage::restorePrompt(const QString& id)
{
    if (DatabaseManager::instance().restorePrompt(id)) {
        emit AppContext::instance().promptsChanged();
        refreshData();
        QMessageBox::information(this, QStringLiteral("恢复成功"),
            QStringLiteral("提示词已恢复到列表中。"));
    } else {
        QMessageBox::warning(this, QStringLiteral("恢复失败"),
            QStringLiteral("无法恢复该提示词，请重试。"));
    }
}

void RecycleBinPage::purgePrompt(const QString& id)
{
    auto ret = QMessageBox::question(this, QStringLiteral("确认永久删除"),
        QStringLiteral("永久删除后无法恢复，确定要删除该提示词吗？"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    if (DatabaseManager::instance().deletePrompt(id)) {
        emit AppContext::instance().promptsChanged();
        refreshData();
    } else {
        QMessageBox::warning(this, QStringLiteral("删除失败"),
            QStringLiteral("无法删除该提示词，请重试。"));
    }
}

void RecycleBinPage::onClearAll()
{
    if (m_archived.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"),
            QStringLiteral("回收站已经是空的。"));
        return;
    }

    auto ret = QMessageBox::question(this, QStringLiteral("确认清空回收站"),
        QString(QStringLiteral("将永久删除回收站中的 %1 条提示词，此操作不可撤销。是否继续？"))
            .arg(m_archived.size()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    int success = 0;
    for (const auto& p : m_archived) {
        if (DatabaseManager::instance().deletePrompt(p.id))
            ++success;
    }

    emit AppContext::instance().promptsChanged();
    refreshData();
    QMessageBox::information(this, QStringLiteral("清空完成"),
        QString(QStringLiteral("已永久删除 %1 条提示词。")).arg(success));
}

void RecycleBinPage::onContextMenu(const QPoint& pos)
{
    QModelIndex index = m_table->indexAt(pos);
    if (!index.isValid()) return;

    int row = index.row();
    QTableWidgetItem* item = m_table->item(row, 0);
    if (!item) return;

    QString promptId = item->data(Qt::UserRole).toString();
    if (promptId.isEmpty()) return;

    auto* menu = new QMenu(this);
    menu->setStyleSheet(QStringLiteral(
        "QMenu { background-color: %1; border: 1px solid %2; border-radius: 8px; padding: 4px; }"
        "QMenu::item { padding: 6px 24px; border-radius: 4px; color: %3; }"
        "QMenu::item:selected { background-color: %4; color: %5; }")
        .arg(Brand::Popover, Brand::Border, Brand::Foreground, Brand::Primary, Brand::PrimaryFg));

    auto* restoreAction = menu->addAction(
        IconLoader::load(QStringLiteral("play"), 14, QStringLiteral("#22c55e")),
        QStringLiteral("恢复"));
    auto* deleteAction = menu->addAction(
        IconLoader::load(QStringLiteral("trash-2"), 14, QStringLiteral("#ef4444")),
        QStringLiteral("永久删除"));

    QAction* selected = menu->exec(m_table->viewport()->mapToGlobal(pos));

    if (selected == restoreAction) {
        restorePrompt(promptId);
    } else if (selected == deleteAction) {
        purgePrompt(promptId);
    }

    menu->deleteLater();
}