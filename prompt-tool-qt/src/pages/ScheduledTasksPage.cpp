// ScheduledTasksPage.cpp — 定时任务页面实现（接入 ScheduledTaskService + DatabaseManager 真实数据）

#include "ScheduledTasksPage.h"
#include "core/ScheduledTaskService.h"
#include "core/DatabaseManager.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"

#include <QTableWidget>
#include <QTableWidgetItem>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QTextEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QHeaderView>
#include <QAbstractItemView>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QHash>

// ============================================================
//  ScheduledTasksPage — 定时任务页面
// ============================================================

ScheduledTasksPage::ScheduledTasksPage(QWidget* parent)
    : BasePage("定时任务", parent)
    , m_table(nullptr)
    , m_statLabel(nullptr)
{
    buildUI();
}

void ScheduledTasksPage::buildUI()
{
    // 标题行：标题 + 描述 + 新建任务 + 刷新
    auto* header = createHeaderRow("管理定时自动执行生成任务");

    auto* addBtn = createPrimaryButton("新建任务", "plus");
    header->addWidget(addBtn);

    auto* refreshBtn = createSecondaryButton("刷新", "refresh");
    header->addWidget(refreshBtn);

    contentLayout()->addLayout(header);

    // 任务列表卡片
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);

    auto* title = new QLabel("任务列表");
    title->setObjectName("CardTitle");
    cardLayout->addWidget(title);

    auto* desc = new QLabel("管理定时自动执行生成任务，支持启用/禁用、立即执行与删除");
    desc->setObjectName("CardDescription");
    cardLayout->addWidget(desc);

    // 任务表格
    m_table = new QTableWidget(0, 7);
    m_table->setHorizontalHeaderLabels(
        {"任务名称", "关联提示词", "执行频率", "状态", "上次运行", "下次运行", "操作"});
    m_table->verticalHeader()->setVisible(false);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_table->setStyleSheet(QStringLiteral(
        "QTableWidget { background-color: %1; border: 1px solid %2; "
        "border-radius: %3px; gridline-color: %2; color: %4; }"
        "QHeaderView::section { background-color: %1; color: %5; border: none; "
        "border-bottom: 1px solid %2; padding: 8px 10px; font-weight: 600; }"
        "QTableWidget::item { padding: 6px 4px; }")
        .arg(Brand::Card, Brand::Border)
        .arg(Brand::RadiusSmall)
        .arg(Brand::Foreground)
        .arg(Brand::MutedForeground));

    m_table->horizontalHeader()->setStretchLastSection(false);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->setColumnWidth(1, 160);
    m_table->setColumnWidth(2, 120);
    m_table->setColumnWidth(3, 90);
    m_table->setColumnWidth(4, 140);
    m_table->setColumnWidth(5, 140);
    m_table->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Fixed);
    m_table->setColumnWidth(6, 340);
    m_table->setMinimumHeight(420);
    cardLayout->addWidget(m_table);

    // 底部统计行
    auto* statRow = new QHBoxLayout;
    statRow->setSpacing(8);

    auto* clockIcon = new QLabel;
    clockIcon->setPixmap(IconLoader::load("clock", 14, Brand::Primary).pixmap(14, 14));
    statRow->addWidget(clockIcon);

    m_statLabel = new QLabel("共 0 个任务，启用 0，禁用 0");
    m_statLabel->setObjectName("MutedLabel");
    statRow->addWidget(m_statLabel);
    statRow->addStretch();

    cardLayout->addLayout(statRow);

    contentLayout()->addWidget(card);
    contentLayout()->addStretch();

    // ---- 信号连接 ----
    connect(addBtn, &QPushButton::clicked, this, &ScheduledTasksPage::onAddTask);
    connect(refreshBtn, &QPushButton::clicked, this, &ScheduledTasksPage::onRefresh);

    // 任务列表变化 → 自动刷新（排队连接，避免在处理过程中重建表格）
    connect(ScheduledTaskService::instance(), &ScheduledTaskService::taskListChanged,
            this, &ScheduledTasksPage::refreshList, Qt::QueuedConnection);
}

void ScheduledTasksPage::refreshData()
{
    m_prompts = DatabaseManager::instance().allPrompts();
    populateTable();
}

void ScheduledTasksPage::refreshList()
{
    populateTable();
}

void ScheduledTasksPage::populateTable()
{
    if (!m_table) return;

    // 提示词标题缓存为空时尝试加载（应对刷新信号早于首次 showEvent 的情况）
    if (m_prompts.isEmpty())
        m_prompts = DatabaseManager::instance().allPrompts();

    m_table->setRowCount(0);

    const auto tasks = ScheduledTaskService::instance()->allTasks();
    int enabledCount = 0;
    for (const auto& t : tasks) {
        addTaskRow(t);
        if (t.enabled) ++enabledCount;
    }

    if (m_statLabel) {
        m_statLabel->setText(QString("共 %1 个任务，启用 %2，禁用 %3")
                                 .arg(tasks.size())
                                 .arg(enabledCount)
                                 .arg(tasks.size() - enabledCount));
    }
}

void ScheduledTasksPage::addTaskRow(const ScheduledTask& task)
{
    const int row = m_table->rowCount();
    m_table->insertRow(row);

    // 任务名称
    auto* nameItem = new QTableWidgetItem(task.name);
    nameItem->setData(Qt::UserRole, task.id);
    m_table->setItem(row, 0, nameItem);

    // 关联提示词
    auto* promptItem = new QTableWidgetItem(promptTitle(task.promptId));
    promptItem->setForeground(QColor(Brand::MutedForeground));
    promptItem->setToolTip(task.promptId);
    m_table->setItem(row, 1, promptItem);

    // 执行频率
    auto* cronItem = new QTableWidgetItem(cronToText(task.cronExpression));
    cronItem->setForeground(QColor(Brand::MutedForeground));
    m_table->setItem(row, 2, cronItem);

    // 状态
    auto* statusItem = new QTableWidgetItem(statusText(task.enabled));
    statusItem->setForeground(task.enabled ? QColor(Brand::Success)
                                           : QColor(Brand::MutedForeground));
    statusItem->setTextAlignment(Qt::AlignCenter);
    m_table->setItem(row, 3, statusItem);

    // 上次运行
    auto* lastItem = new QTableWidgetItem(
        task.lastRun.isValid() ? task.lastRun.toString("yyyy-MM-dd HH:mm")
                               : QStringLiteral("—"));
    lastItem->setForeground(QColor(Brand::MutedForeground));
    lastItem->setTextAlignment(Qt::AlignCenter);
    m_table->setItem(row, 4, lastItem);

    // 下次运行
    auto* nextItem = new QTableWidgetItem(
        task.nextRun.isValid() ? task.nextRun.toString("yyyy-MM-dd HH:mm")
                               : QStringLiteral("—"));
    nextItem->setForeground(QColor(Brand::MutedForeground));
    nextItem->setTextAlignment(Qt::AlignCenter);
    m_table->setItem(row, 5, nextItem);

    // 操作列：编辑 / 启用-禁用 / 立即执行 / 删除
    auto* opWidget = new QWidget;
    auto* opLayout = new QHBoxLayout(opWidget);
    opLayout->setContentsMargins(4, 2, 4, 2);
    opLayout->setSpacing(6);

    auto* editBtn = createSecondaryButton("编辑", "edit");
    editBtn->setFixedHeight(28);

    auto* toggleBtn = createSecondaryButton(task.enabled ? "禁用" : "启用");
    toggleBtn->setFixedHeight(28);

    auto* triggerBtn = new QPushButton("立即执行");
    triggerBtn->setObjectName("SecondaryButton");
    triggerBtn->setCursor(Qt::PointingHandCursor);
    triggerBtn->setIcon(IconLoader::load("play", 14, Brand::Primary));
    triggerBtn->setFixedHeight(28);

    auto* deleteBtn = new QPushButton("删除");
    deleteBtn->setObjectName("SecondaryButton");
    deleteBtn->setCursor(Qt::PointingHandCursor);
    deleteBtn->setIcon(IconLoader::load("trash", 14, Brand::Error.name()));
    deleteBtn->setFixedHeight(28);

    opLayout->addWidget(editBtn);
    opLayout->addWidget(toggleBtn);
    opLayout->addWidget(triggerBtn);
    opLayout->addWidget(deleteBtn);
    opLayout->addStretch();

    m_table->setCellWidget(row, 6, opWidget);

    const QString id = task.id;

    // 编辑：取出当前任务，预填对话框，确认后更新
    connect(editBtn, &QPushButton::clicked, this, [this, id]() {
        ScheduledTask current;
        bool found = false;
        const auto tasks = ScheduledTaskService::instance()->allTasks();
        for (const auto& t : tasks) {
            if (t.id == id) { current = t; found = true; break; }
        }
        if (!found) return;
        if (showTaskDialog(current, true))
            ScheduledTaskService::instance()->updateTask(current);
    });

    // 启用/禁用：依据按钮当前文本判断状态
    connect(toggleBtn, &QPushButton::clicked, this, [this, id, toggleBtn]() {
        const bool currentlyEnabled = (toggleBtn->text() == "禁用");
        if (currentlyEnabled)
            ScheduledTaskService::instance()->disableTask(id);
        else
            ScheduledTaskService::instance()->enableTask(id);
    });

    // 立即执行
    connect(triggerBtn, &QPushButton::clicked, this, [this, id]() {
        ScheduledTaskService::instance()->triggerNow(id);
        QMessageBox::information(this, "已触发", "任务已触发执行。");
    });

    // 删除：二次确认
    connect(deleteBtn, &QPushButton::clicked, this, [this, id]() {
        const auto ret = QMessageBox::question(
            this, "确认删除", "确定要删除该定时任务吗？",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (ret == QMessageBox::Yes)
            ScheduledTaskService::instance()->removeTask(id);
    });
}

void ScheduledTasksPage::onAddTask()
{
    if (m_prompts.isEmpty())
        m_prompts = DatabaseManager::instance().allPrompts();
    if (m_prompts.isEmpty()) {
        QMessageBox::information(this, "提示", "暂无可用提示词，请先在「提示词管理」中创建。");
        return;
    }

    ScheduledTask task;
    task.temperature = 0.7;
    task.maxTokens   = 2048;
    task.enabled     = true;
    task.runCount    = 0;

    if (showTaskDialog(task, false))
        ScheduledTaskService::instance()->addTask(task);
}

void ScheduledTasksPage::onRefresh()
{
    refreshData();
}

bool ScheduledTasksPage::showTaskDialog(ScheduledTask& outTask, bool isEdit)
{
    if (m_prompts.isEmpty())
        m_prompts = DatabaseManager::instance().allPrompts();
    if (m_prompts.isEmpty()) {
        QMessageBox::information(this, "提示", "暂无可用提示词，请先在「提示词管理」中创建。");
        return false;
    }

    QDialog dlg(this);
    dlg.setWindowTitle(isEdit ? QStringLiteral("编辑任务") : QStringLiteral("新建任务"));
    dlg.setMinimumWidth(460);

    auto* lay = new QVBoxLayout(&dlg);
    lay->setSpacing(10);
    lay->setContentsMargins(20, 20, 20, 20);

    // 任务名称
    auto* nameLabel = new QLabel(QStringLiteral("任务名称"), &dlg);
    nameLabel->setObjectName("SectionHeader");
    lay->addWidget(nameLabel);

    auto* nameEdit = new QLineEdit(&dlg);
    nameEdit->setPlaceholderText(QStringLiteral("输入任务名称"));
    lay->addWidget(nameEdit);

    // 关联提示词
    auto* promptLabel = new QLabel(QStringLiteral("关联提示词"), &dlg);
    promptLabel->setObjectName("SectionHeader");
    lay->addWidget(promptLabel);

    auto* promptCombo = new QComboBox(&dlg);
    for (const auto& p : m_prompts)
        promptCombo->addItem(p.title, p.id);
    lay->addWidget(promptCombo);

    // 用户输入（可选）
    auto* inputLabel = new QLabel(QStringLiteral("用户输入（可选）"), &dlg);
    inputLabel->setObjectName("SectionHeader");
    lay->addWidget(inputLabel);

    auto* inputEdit = new QTextEdit(&dlg);
    inputEdit->setPlaceholderText(QStringLiteral("输入用户内容，留空则仅使用提示词本身"));
    inputEdit->setMinimumHeight(100);
    lay->addWidget(inputEdit);

    // 执行频率（预设）
    auto* cronLabel = new QLabel(QStringLiteral("执行频率"), &dlg);
    cronLabel->setObjectName("SectionHeader");
    lay->addWidget(cronLabel);

    auto* cronCombo = new QComboBox(&dlg);
    cronCombo->addItem(QStringLiteral("每 30 分钟"), QStringLiteral("every_30m"));
    cronCombo->addItem(QStringLiteral("每 1 小时"),  QStringLiteral("every_1h"));
    cronCombo->addItem(QStringLiteral("每 2 小时"),  QStringLiteral("every_2h"));
    cronCombo->addItem(QStringLiteral("每 6 小时"),  QStringLiteral("every_6h"));
    cronCombo->addItem(QStringLiteral("每 12 小时"), QStringLiteral("every_12h"));
    cronCombo->addItem(QStringLiteral("每天 09:00"), QStringLiteral("daily_09:00"));
    lay->addWidget(cronCombo);

    // 参数行：温度 + 最大 Token 数
    auto* paramRow = new QHBoxLayout;
    paramRow->setSpacing(16);

    auto* tempCol = new QVBoxLayout;
    tempCol->setSpacing(4);
    auto* tempLabel = new QLabel(QStringLiteral("温度"), &dlg);
    tempLabel->setObjectName("SectionHeader");
    tempCol->addWidget(tempLabel);
    auto* tempSpin = new QDoubleSpinBox(&dlg);
    tempSpin->setRange(0.0, 2.0);
    tempSpin->setSingleStep(0.1);
    tempSpin->setDecimals(2);
    tempSpin->setValue(0.7);
    tempCol->addWidget(tempSpin);
    paramRow->addLayout(tempCol);

    auto* maxCol = new QVBoxLayout;
    maxCol->setSpacing(4);
    auto* maxLabel = new QLabel(QStringLiteral("最大 Token 数"), &dlg);
    maxLabel->setObjectName("SectionHeader");
    maxCol->addWidget(maxLabel);
    auto* maxSpin = new QSpinBox(&dlg);
    maxSpin->setRange(1, 32768);
    maxSpin->setSingleStep(128);
    maxSpin->setValue(2048);
    maxCol->addWidget(maxSpin);
    paramRow->addLayout(maxCol);

    lay->addLayout(paramRow);

    auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    lay->addWidget(btns);

    // 编辑模式预填
    if (isEdit) {
        nameEdit->setText(outTask.name);
        int pidx = promptCombo->findData(outTask.promptId);
        if (pidx >= 0) promptCombo->setCurrentIndex(pidx);
        inputEdit->setPlainText(outTask.userInput);
        int cidx = cronCombo->findData(outTask.cronExpression);
        if (cidx >= 0) cronCombo->setCurrentIndex(cidx);
        tempSpin->setValue(outTask.temperature);
        maxSpin->setValue(outTask.maxTokens);
    }

    // 校验：任务名称不能为空
    QObject::connect(btns, &QDialogButtonBox::accepted, &dlg, [&]() {
        if (nameEdit->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dlg, QStringLiteral("提示"),
                                 QStringLiteral("请输入任务名称。"));
            return;
        }
        dlg.accept();
    });
    QObject::connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() != QDialog::Accepted)
        return false;

    outTask.name           = nameEdit->text().trimmed();
    outTask.promptId       = promptCombo->currentData().toString();
    outTask.userInput      = inputEdit->toPlainText();
    outTask.cronExpression = cronCombo->currentData().toString();
    outTask.temperature    = tempSpin->value();
    outTask.maxTokens      = maxSpin->value();

    // 从所选提示词推导模型 ID
    for (const auto& p : m_prompts) {
        if (p.id == outTask.promptId) {
            outTask.modelId = p.modelId;
            break;
        }
    }

    return true;
}

QString ScheduledTasksPage::promptTitle(const QString& promptId) const
{
    for (const auto& p : m_prompts)
        if (p.id == promptId) return p.title;
    return promptId.isEmpty() ? QStringLiteral("—") : promptId;
}

QString ScheduledTasksPage::cronToText(const QString& cron)
{
    static const QHash<QString, QString> map = {
        {"every_30m",   QStringLiteral("每 30 分钟")},
        {"every_1h",    QStringLiteral("每 1 小时")},
        {"every_2h",    QStringLiteral("每 2 小时")},
        {"every_6h",    QStringLiteral("每 6 小时")},
        {"every_12h",   QStringLiteral("每 12 小时")},
        {"daily_09:00", QStringLiteral("每天 09:00")}
    };
    return map.value(cron, cron);
}

QString ScheduledTasksPage::statusText(bool enabled)
{
    return enabled ? QStringLiteral("已启用") : QStringLiteral("已禁用");
}
