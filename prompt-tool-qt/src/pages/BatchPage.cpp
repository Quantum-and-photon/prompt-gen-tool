// BatchPage.cpp — 批量操作页面实现（接入 BatchProcessor + DatabaseManager 真实数据）

#include "BatchPage.h"
#include "core/AppContext.h"
#include "core/BatchProcessor.h"
#include "core/DatabaseManager.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QFrame>
#include <QPushButton>
#include <QComboBox>
#include <QSlider>
#include <QSpinBox>
#include <QRadioButton>
#include <QButtonGroup>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QProgressBar>
#include <QDialog>
#include <QDialogButtonBox>
#include <QTextEdit>
#include <QMessageBox>
#include <QUuid>

// ============================================================
//  文件级辅助函数
// ============================================================

// 添加提示词到批量任务的对话框
static bool promptAddDialog(QWidget* parent, const QList<Prompt>& prompts,
                            QString& outPromptId, QString& outInput)
{
    if (prompts.isEmpty()) return false;

    QDialog dlg(parent);
    dlg.setWindowTitle("添加提示词到批量任务");
    dlg.setMinimumWidth(420);
    auto* lay = new QVBoxLayout(&dlg);
    lay->setSpacing(8);
    lay->setContentsMargins(20, 20, 20, 20);

    auto* comboLabel = new QLabel("选择提示词:", &dlg);
    lay->addWidget(comboLabel);

    auto* combo = new QComboBox(&dlg);
    for (const auto& p : prompts)
        combo->addItem(p.title, p.id);
    lay->addWidget(combo);

    auto* inputLabel = new QLabel("输入内容（可选）:", &dlg);
    lay->addWidget(inputLabel);

    auto* inputEdit = new QTextEdit(&dlg);
    inputEdit->setPlaceholderText("输入用户内容，留空则仅使用提示词本身");
    inputEdit->setMinimumHeight(120);
    lay->addWidget(inputEdit);

    auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    QObject::connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addWidget(btns);

    if (dlg.exec() == QDialog::Accepted) {
        outPromptId = combo->currentData().toString();
        outInput = inputEdit->toPlainText();
        return true;
    }
    return false;
}

// 在表格中新增一行任务
static void addBatchRow(QTableWidget* table, const QString& promptId,
                        const QString& name, const QString& input)
{
    if (!table) return;
    int row = table->rowCount();
    table->insertRow(row);

    auto* nameItem = new QTableWidgetItem(name);
    nameItem->setData(Qt::UserRole, promptId);        // 提示词 ID
    nameItem->setData(Qt::UserRole + 1, QString());   // 批次项 ID（启动时写入）
    table->setItem(row, 0, nameItem);

    auto* inputItem = new QTableWidgetItem(input.left(60) + (input.size() > 60 ? "..." : ""));
    inputItem->setData(Qt::UserRole, input);          // 完整输入
    inputItem->setToolTip(input);
    table->setItem(row, 1, inputItem);

    auto* statusItem = new QTableWidgetItem("排队中");
    statusItem->setForeground(QColor(Brand::Warning));
    table->setItem(row, 2, statusItem);

    auto* prog = new QProgressBar;
    prog->setRange(0, 100);
    prog->setValue(0);
    prog->setTextVisible(true);
    prog->setFormat("0%");
    prog->setFixedHeight(18);
    table->setCellWidget(row, 3, prog);

    auto* outItem = new QTableWidgetItem("-");
    outItem->setForeground(QColor(Brand::MutedForeground));
    table->setItem(row, 4, outItem);
}

// 根据生成状态更新某行的展示
static void setRowStatus(QTableWidget* table, int row, GenerationStatus status,
                         const QString& output, const QString& error)
{
    if (!table) return;
    QString statusText;
    QColor color;
    switch (status) {
    case GenerationStatus::Success:   statusText = "已完成"; color = Brand::Success; break;
    case GenerationStatus::Failed:    statusText = "失败";   color = Brand::Error;   break;
    case GenerationStatus::Cancelled: statusText = "已取消"; color = QColor(Brand::MutedForeground); break;
    case GenerationStatus::Running:   statusText = "处理中"; color = Brand::Info;    break;
    default:                          statusText = "排队中"; color = Brand::Warning; break;
    }

    if (auto* st = table->item(row, 2)) {
        st->setText(statusText);
        st->setForeground(color);
    }
    if (auto* pb = qobject_cast<QProgressBar*>(table->cellWidget(row, 3))) {
        int prog = (status == GenerationStatus::Success || status == GenerationStatus::Failed ||
                    status == GenerationStatus::Cancelled) ? 100 : 0;
        pb->setValue(prog);
        pb->setFormat(QString::number(prog) + "%");
    }
    if (auto* out = table->item(row, 4)) {
        QString txt;
        if (status == GenerationStatus::Failed) txt = error;
        else txt = output;
        if (txt.isEmpty()) txt = "-";
        out->setText(txt.left(80) + (txt.size() > 80 ? "..." : ""));
        out->setToolTip(txt);
        out->setForeground(status == GenerationStatus::Failed ? QColor(Brand::Error)
                                                              : QColor(Brand::Foreground));
    }
}

// 根据批次项 ID 查找表格行
static int findRowByItemId(QTableWidget* table, const QString& itemId)
{
    if (!table) return -1;
    for (int row = 0; row < table->rowCount(); ++row) {
        auto* nameItem = table->item(row, 0);
        if (nameItem && nameItem->data(Qt::UserRole + 1).toString() == itemId)
            return row;
    }
    return -1;
}

// 更新底部统计文本
static void updateBatchStat(QTableWidget* table, QLabel* label)
{
    if (!table || !label) return;
    int total = table->rowCount();
    int success = 0, failed = 0, cancelled = 0;
    for (int i = 0; i < total; ++i) {
        QString s = table->item(i, 2) ? table->item(i, 2)->text() : QString();
        if (s == "已完成") ++success;
        else if (s == "失败") ++failed;
        else if (s == "已取消") ++cancelled;
    }
    label->setText(QString("共 %1 项，成功 %2，失败 %3，取消 %4")
                       .arg(total).arg(success).arg(failed).arg(cancelled));
}

// ============================================================
//  BatchPage — 批量操作页面
// ============================================================

BatchPage::BatchPage(QWidget* parent)
    : BasePage("批量操作", parent)
    , m_opGroup(nullptr)
    , m_modelCombo(nullptr)
    , m_concurrencySlider(nullptr)
    , m_concurrencyLabel(nullptr)
    , m_timeoutSpin(nullptr)
    , m_formatCombo(nullptr)
    , m_taskTable(nullptr)
    , m_totalProgress(nullptr)
    , m_statLabel(nullptr)
{
    buildUI();
}

void BatchPage::buildUI()
{
    // 标题行：标题 + 描述 + 添加提示词 + 开始批量处理 + 取消
    auto* header = createHeaderRow("批量生成、检查、导出与标签管理");

    auto* addBtn = createSecondaryButton("添加提示词", "plus");
    header->addWidget(addBtn);

    auto* startBtn = createPrimaryButton("开始批量处理", "play");
    header->addWidget(startBtn);

    auto* cancelBtn = createSecondaryButton("取消", "close");
    cancelBtn->setEnabled(false);
    header->addWidget(cancelBtn);

    contentLayout()->addLayout(header);

    // 主体：左配置 + 右任务列表
    auto* mainLayout = new QHBoxLayout;
    mainLayout->setSpacing(16);

    auto* configColumn = new QVBoxLayout;
    configColumn->setSpacing(16);
    setupConfigPanel(configColumn);
    mainLayout->addLayout(configColumn, 0);

    auto* taskColumn = new QVBoxLayout;
    taskColumn->setSpacing(16);
    setupTaskPanel(taskColumn);
    mainLayout->addLayout(taskColumn, 1);

    contentLayout()->addLayout(mainLayout);
    contentLayout()->addStretch();

    // ---- 信号连接 ----
    auto& bp = BatchProcessor::instance();

    connect(addBtn, &QPushButton::clicked, this, [this]() {
        auto prompts = DatabaseManager::instance().allPrompts();
        if (prompts.isEmpty()) {
            QMessageBox::information(this, "提示", "暂无可用提示词，请先在「提示词管理」中创建。");
            return;
        }
        QString pid, input;
        if (promptAddDialog(this, prompts, pid, input)) {
            QString name = pid;
            for (const auto& p : prompts) {
                if (p.id == pid) { name = p.title; break; }
            }
            addBatchRow(m_taskTable, pid, name, input);
            updateBatchStat(m_taskTable, m_statLabel);
        }
    });

    connect(startBtn, &QPushButton::clicked, this, [this, startBtn, cancelBtn]() {
        if (!m_taskTable || m_taskTable->rowCount() == 0) {
            QMessageBox::information(this, "提示", "请先添加提示词到批量任务。");
            return;
        }
        if (BatchProcessor::instance().isRunning())
            return;

        // 构建批次项
        QList<BatchItem> items;
        for (int row = 0; row < m_taskTable->rowCount(); ++row) {
            auto* nameItem = m_taskTable->item(row, 0);
            auto* inputItem = m_taskTable->item(row, 1);
            if (!nameItem) continue;
            BatchItem bi;
            bi.promptId = nameItem->data(Qt::UserRole).toString();
            bi.userInput = inputItem ? inputItem->data(Qt::UserRole).toString() : QString();
            bi.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            nameItem->setData(Qt::UserRole + 1, bi.id);
            // 重置该行为排队中
            setRowStatus(m_taskTable, row, GenerationStatus::Pending, QString(), QString());
            items.append(bi);
        }

        startBtn->setEnabled(false);
        cancelBtn->setEnabled(true);
        if (m_totalProgress) m_totalProgress->setValue(0);

        BatchProcessor::instance().startBatch(items, false);
    });

    connect(cancelBtn, &QPushButton::clicked, this, [this]() {
        BatchProcessor::instance().cancelBatch();
    });

    connect(&bp, &BatchProcessor::batchStarted, this, [this](int total) {
        Q_UNUSED(total);
        if (m_totalProgress) m_totalProgress->setValue(0);
        updateBatchStat(m_taskTable, m_statLabel);
    });

    connect(&bp, &BatchProcessor::progressChanged, this, [this](int percent) {
        if (m_totalProgress) m_totalProgress->setValue(percent);
        updateBatchStat(m_taskTable, m_statLabel);
    });

    connect(&bp, &BatchProcessor::itemCompleted, this, [this](const BatchItem& item) {
        int row = findRowByItemId(m_taskTable, item.id);
        if (row >= 0)
            setRowStatus(m_taskTable, row, item.status, item.output, item.error);
        updateBatchStat(m_taskTable, m_statLabel);
    });

    connect(&bp, &BatchProcessor::batchCompleted, this, [this, startBtn, cancelBtn](const BatchResult& result) {
        if (m_totalProgress) m_totalProgress->setValue(100);
        if (m_statLabel)
            m_statLabel->setText(QString("批次完成 · 共 %1 项，成功 %2，失败 %3，取消 %4")
                                     .arg(result.total).arg(result.success)
                                     .arg(result.failed).arg(result.cancelled));
        startBtn->setEnabled(true);
        cancelBtn->setEnabled(false);
    });
}

void BatchPage::setupConfigPanel(QVBoxLayout* parentLayout)
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    card->setFixedWidth(300);

    auto* title = new QLabel("配置");
    title->setObjectName("CardTitle");
    cardLayout->addWidget(title);

    // --- 操作类型 ---
    auto* opLabel = new QLabel("操作类型");
    opLabel->setObjectName("SectionHeader");
    cardLayout->addWidget(opLabel);

    m_opGroup = new QButtonGroup(card);
    m_opGroup->setExclusive(true);
    QStringList ops = {"批量生成", "批量安全检查", "批量导出", "批量标签"};
    QVBoxLayout* opLayout = new QVBoxLayout;
    opLayout->setSpacing(8);
    for (int i = 0; i < ops.size(); ++i) {
        auto* rb = new QRadioButton(ops[i]);
        if (i == 0) rb->setChecked(true);
        m_opGroup->addButton(rb, i);
        opLayout->addWidget(rb);
    }
    cardLayout->addLayout(opLayout);

    // --- 模型选择 ---
    auto* modelLabel = new QLabel("模型选择");
    modelLabel->setObjectName("SectionHeader");
    cardLayout->addWidget(modelLabel);

    m_modelCombo = new QComboBox;
    m_modelCombo->addItems({"GPT-4 Turbo", "Claude 3.5 Sonnet", "Gemini 1.5 Pro"});
    cardLayout->addWidget(m_modelCombo);

    // --- 并发数 ---
    auto* concLabelRow = new QHBoxLayout;
    auto* concLabel = new QLabel("并发数");
    concLabel->setObjectName("SectionHeader");
    m_concurrencyLabel = new QLabel("3");
    m_concurrencyLabel->setObjectName("MonoLabel");
    concLabelRow->addWidget(concLabel);
    concLabelRow->addStretch();
    concLabelRow->addWidget(m_concurrencyLabel);
    cardLayout->addLayout(concLabelRow);

    m_concurrencySlider = new QSlider(Qt::Horizontal);
    m_concurrencySlider->setMinimum(1);
    m_concurrencySlider->setMaximum(10);
    m_concurrencySlider->setValue(3);
    connect(m_concurrencySlider, &QSlider::valueChanged,
            this, &BatchPage::onConcurrencyChanged);
    cardLayout->addWidget(m_concurrencySlider);

    // --- 超时设置 ---
    auto* timeoutLabel = new QLabel("超时设置（秒）");
    timeoutLabel->setObjectName("SectionHeader");
    cardLayout->addWidget(timeoutLabel);

    m_timeoutSpin = new QSpinBox;
    m_timeoutSpin->setRange(10, 600);
    m_timeoutSpin->setValue(60);
    m_timeoutSpin->setSingleStep(10);
    cardLayout->addWidget(m_timeoutSpin);

    // --- 输出格式 ---
    auto* formatLabel = new QLabel("输出格式");
    formatLabel->setObjectName("SectionHeader");
    cardLayout->addWidget(formatLabel);

    m_formatCombo = new QComboBox;
    m_formatCombo->addItems({"JSON", "CSV", "Markdown"});
    cardLayout->addWidget(m_formatCombo);

    cardLayout->addStretch();

    parentLayout->addWidget(card);
}

void BatchPage::setupTaskPanel(QVBoxLayout* parentLayout)
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);

    auto* title = new QLabel("任务列表");
    title->setObjectName("CardTitle");
    cardLayout->addWidget(title);

    auto* desc = new QLabel("添加提示词并执行批量处理，实时查看进度与结果");
    desc->setObjectName("CardDescription");
    cardLayout->addWidget(desc);

    // 任务表格（动态行）
    m_taskTable = new QTableWidget(0, 5);
    m_taskTable->setHorizontalHeaderLabels({"提示词", "输入", "状态", "进度", "输出"});
    m_taskTable->verticalHeader()->setVisible(false);
    m_taskTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_taskTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_taskTable->horizontalHeader()->setStretchLastSection(true);
    m_taskTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_taskTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_taskTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    m_taskTable->setColumnWidth(3, 180);
    m_taskTable->setMinimumHeight(360);
    connect(m_taskTable, &QTableWidget::itemSelectionChanged,
            this, &BatchPage::onTaskSelectionChanged);

    cardLayout->addWidget(m_taskTable);

    // 底部：总进度条 + 统计文本 + 清空
    auto* footerLayout = new QVBoxLayout;
    footerLayout->setSpacing(8);

    m_totalProgress = new QProgressBar;
    m_totalProgress->setRange(0, 100);
    m_totalProgress->setValue(0);
    m_totalProgress->setTextVisible(false);
    m_totalProgress->setFixedHeight(8);
    footerLayout->addWidget(m_totalProgress);

    auto* statRow = new QHBoxLayout;
    m_statLabel = new QLabel("共 0 项，成功 0，失败 0，取消 0");
    m_statLabel->setObjectName("MutedLabel");
    statRow->addWidget(m_statLabel);
    statRow->addStretch();

    auto* clearBtn = createSecondaryButton("清空列表", "trash");
    connect(clearBtn, &QPushButton::clicked, this, [this]() {
        if (BatchProcessor::instance().isRunning()) {
            QMessageBox::information(this, "提示", "批量处理进行中，无法清空列表。");
            return;
        }
        if (m_taskTable) m_taskTable->setRowCount(0);
        updateBatchStat(m_taskTable, m_statLabel);
    });
    statRow->addWidget(clearBtn);

    footerLayout->addLayout(statRow);

    cardLayout->addLayout(footerLayout);

    parentLayout->addWidget(card);
}

void BatchPage::onConcurrencyChanged(int value)
{
    if (m_concurrencyLabel)
        m_concurrencyLabel->setText(QString::number(value));
}

void BatchPage::onTaskSelectionChanged()
{
    // 选中行变化时更新统计摘要，便于查看当前批次整体状态
    updateBatchStat(m_taskTable, m_statLabel);
}
