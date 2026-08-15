// ApiLogsPage.cpp — API 日志页面实现

#include "ApiLogsPage.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"
#include "core/ExportService.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QFrame>
#include <QPushButton>
#include <QComboBox>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QTextEdit>
#include <QFileDialog>
#include <QDate>
#include <QMessageBox>
#include <algorithm>

// ============================================================
//  File-local state for filtering and pagination
// ============================================================

namespace {
    QList<GenerationRecord> s_allRecords;
    QList<GenerationRecord> s_filteredRecords;
    QPushButton* s_prevBtn = nullptr;
    QPushButton* s_nextBtn = nullptr;
    const int kItemsPerPage = 10;
    int s_currentPage = 1;
}

// ============================================================
//  Helper functions
// ============================================================

static QList<GenerationRecord> filterRecords(const QList<GenerationRecord>& all,
                                             int statusFilter,
                                             const QString& modelFilter,
                                             int timeFilter)
{
    QList<GenerationRecord> result;
    QDate today = QDate::currentDate();

    for (const auto& r : all) {
        // Status filter: 0=all, 1=success, 2=failed, 3=cancelled
        if (statusFilter == 1 && r.status != GenerationStatus::Success) continue;
        if (statusFilter == 2 && r.status != GenerationStatus::Failed) continue;
        if (statusFilter == 3 && r.status != GenerationStatus::Cancelled) continue;

        // Model filter
        if (!modelFilter.isEmpty() && r.modelId != modelFilter) continue;

        // Time filter: 0=today, 1=last 7 days, 2=last 30 days
        if (timeFilter == 0) {
            if (r.createdAt.date() != today) continue;
        } else if (timeFilter == 1) {
            if (r.createdAt.date() < today.addDays(-7)) continue;
        } else if (timeFilter == 2) {
            if (r.createdAt.date() < today.addDays(-30)) continue;
        }

        result.append(r);
    }
    return result;
}

static void populateTable(QTableWidget* table, const QList<GenerationRecord>& records,
                          int page, int itemsPerPage)
{
    table->setRowCount(0);

    QFont monoFont(QStringLiteral("JetBrains Mono, Cascadia Code, Consolas, monospace"));
    monoFont.setStyleHint(QFont::Monospace);

    int start = (page - 1) * itemsPerPage;
    int end = qMin(start + itemsPerPage, records.size());

    for (int i = start; i < end; ++i) {
        const auto& r = records[i];
        int row = table->rowCount();
        table->insertRow(row);

        // 时间（Mono 字体）
        auto* timeItem = new QTableWidgetItem(
            r.createdAt.toString("MM-dd HH:mm:ss"));
        timeItem->setFont(monoFont);
        timeItem->setForeground(QColor(Brand::MutedForeground));
        table->setItem(row, 0, timeItem);

        // 请求 ID（Mono 字体）
        auto* idItem = new QTableWidgetItem(r.id);
        idItem->setFont(monoFont);
        idItem->setForeground(QColor(Brand::MutedForeground));
        table->setItem(row, 1, idItem);

        // 模型
        table->setItem(row, 2, new QTableWidgetItem(
            r.modelId.isEmpty() ? QStringLiteral("默认模型") : r.modelId));

        // 输入 Token
        auto* inTokenItem = new QTableWidgetItem(QString::number(r.inputTokens));
        inTokenItem->setFont(monoFont);
        table->setItem(row, 3, inTokenItem);

        // 输出 Token
        auto* outTokenItem = new QTableWidgetItem(QString::number(r.outputTokens));
        outTokenItem->setFont(monoFont);
        table->setItem(row, 4, outTokenItem);

        // 延迟
        QString latencyStr;
        if (r.durationMs >= 1000)
            latencyStr = QString::number(r.durationMs / 1000.0, 'f', 1) + "s";
        else
            latencyStr = QString::number(r.durationMs) + "ms";
        auto* latencyItem = new QTableWidgetItem(latencyStr);
        latencyItem->setFont(monoFont);
        table->setItem(row, 5, latencyItem);

        // 状态（彩色）
        QString statusText = r.statusString();
        QColor statusColor;
        QString statusType;
        if (r.status == GenerationStatus::Success) {
            statusColor = Brand::Success;
            statusType = "success";
        } else if (r.status == GenerationStatus::Failed) {
            statusColor = Brand::Error;
            statusType = "error";
        } else if (r.status == GenerationStatus::Cancelled) {
            statusColor = Brand::Warning;
            statusType = "warning";
        } else if (r.status == GenerationStatus::Running) {
            statusColor = Brand::Info;
            statusType = "info";
        } else {
            statusColor = QColor(Brand::MutedForeground);
            statusType = "default";
        }
        auto* statusItem = new QTableWidgetItem(statusText);
        statusItem->setForeground(statusColor);
        statusItem->setData(Qt::UserRole, statusType);
        table->setItem(row, 6, statusItem);

        // 错误信息
        table->setItem(row, 7, new QTableWidgetItem(
            r.errorMessage.isEmpty() ? QStringLiteral("—") : r.errorMessage));
    }
}

static void refreshTable(QTableWidget* table, QLabel* pageLabel)
{
    int totalRecords = s_filteredRecords.size();
    int totalPages = qMax(1, (totalRecords + kItemsPerPage - 1) / kItemsPerPage);

    if (s_currentPage < 1) s_currentPage = 1;
    if (s_currentPage > totalPages) s_currentPage = totalPages;

    populateTable(table, s_filteredRecords, s_currentPage, kItemsPerPage);
    pageLabel->setText(QString("第 %1 / %2 页").arg(s_currentPage).arg(totalPages));

    if (s_prevBtn)
        s_prevBtn->setEnabled(s_currentPage > 1);
    if (s_nextBtn)
        s_nextBtn->setEnabled(s_currentPage < totalPages);
}

static void applyFiltersAndRefresh(QTableWidget* table, QLabel* pageLabel,
                                   QComboBox* statusCombo, QComboBox* modelCombo,
                                   QComboBox* timeCombo)
{
    int statusFilter = statusCombo->currentIndex();
    QString modelFilter = (modelCombo->currentIndex() == 0)
                          ? QString() : modelCombo->currentText();
    int timeFilter = timeCombo->currentIndex();

    s_filteredRecords = filterRecords(s_allRecords, statusFilter, modelFilter, timeFilter);
    s_currentPage = 1;
    refreshTable(table, pageLabel);
}

// ============================================================
//  ApiLogsPage — API 日志页面
// ============================================================

ApiLogsPage::ApiLogsPage(QWidget* parent)
    : BasePage("API 日志", parent)
    , m_filterStatus(nullptr)
    , m_filterModel(nullptr)
    , m_filterTime(nullptr)
    , m_logTable(nullptr)
    , m_requestHeaders(nullptr)
    , m_requestBody(nullptr)
    , m_responseBody(nullptr)
    , m_toggleDetailBtn(nullptr)
    , m_detailExpanded(true)
    , m_pageLabel(nullptr)
    , m_pageBarLayout(nullptr)
    , m_currentPage(1)
{
    buildUI();
}

void ApiLogsPage::buildUI()
{
    // 从数据库获取真实生成记录
    s_allRecords = DatabaseManager::instance().recentGenerations(100);
    s_filteredRecords = s_allRecords;
    s_currentPage = 1;

    // 标题行：标题 + 描述 + 筛选下拉 + 清空 + 导出
    auto* header = createHeaderRow("查看 API 请求日志、状态码与响应详情");

    m_filterStatus = new QComboBox;
    m_filterStatus->addItems({"全部状态", "成功", "失败", "已取消"});
    m_filterStatus->setObjectName("FilterCombo");
    header->addWidget(m_filterStatus);

    m_filterModel = new QComboBox;
    m_filterModel->addItem("全部模型");
    // 从记录中动态填充模型列表
    QSet<QString> modelSet;
    for (const auto& r : s_allRecords) {
        if (!r.modelId.isEmpty())
            modelSet.insert(r.modelId);
    }
    for (const QString& m : modelSet)
        m_filterModel->addItem(m);
    m_filterModel->setObjectName("FilterCombo");
    header->addWidget(m_filterModel);

    m_filterTime = new QComboBox;
    m_filterTime->addItems({"今日", "近 7 天", "近 30 天"});
    m_filterTime->setObjectName("FilterCombo");
    header->addWidget(m_filterTime);

    auto* clearBtn = createSecondaryButton("清空日志", "trash");
    header->addWidget(clearBtn);

    auto* exportBtn = createSecondaryButton("导出日志", "download");
    header->addWidget(exportBtn);

    contentLayout()->addLayout(header);

    setupStatBar();
    setupLogTable();
    setupDetailPanel();

    contentLayout()->addStretch();

    // 连接筛选信号 — 筛选条件改变时重新过滤并刷新表格
    connect(m_filterStatus, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this]() {
                applyFiltersAndRefresh(m_logTable, m_pageLabel,
                                       m_filterStatus, m_filterModel, m_filterTime);
            });
    connect(m_filterModel, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this]() {
                applyFiltersAndRefresh(m_logTable, m_pageLabel,
                                       m_filterStatus, m_filterModel, m_filterTime);
            });
    connect(m_filterTime, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this]() {
                applyFiltersAndRefresh(m_logTable, m_pageLabel,
                                       m_filterStatus, m_filterModel, m_filterTime);
            });

    // 清空日志按钮 — 清空表格显示
    connect(clearBtn, &QPushButton::clicked, this, [this]() {
        m_logTable->setRowCount(0);
        m_requestHeaders->clear();
        m_requestBody->clear();
        m_responseBody->clear();
        m_pageLabel->setText("第 0 / 0 页");
        if (s_prevBtn) s_prevBtn->setEnabled(false);
        if (s_nextBtn) s_nextBtn->setEnabled(false);
    });

    // 导出日志按钮 — 使用 ExportService 导出生成历史
    connect(exportBtn, &QPushButton::clicked, this, [this]() {
        if (s_filteredRecords.isEmpty()) {
            QMessageBox::information(this, QStringLiteral("提示"),
                                     QStringLiteral("没有可导出的日志记录。"));
            return;
        }
        QString filePath = QFileDialog::getSaveFileName(
            this, QStringLiteral("导出 API 日志"),
            QStringLiteral("api_logs.json"),
            "JSON Files (*.json);;Markdown Files (*.md);;Text Files (*.txt)");
        if (filePath.isEmpty())
            return;

        QString format = QStringLiteral("json");
        if (filePath.endsWith(QStringLiteral(".md"), Qt::CaseInsensitive))
            format = QStringLiteral("markdown");
        else if (filePath.endsWith(QStringLiteral(".txt"), Qt::CaseInsensitive))
            format = QStringLiteral("txt");

        bool success = ExportService::instance().exportHistory(
            s_filteredRecords, filePath, format);

        if (success)
            QMessageBox::information(this, QStringLiteral("导出成功"),
                                     QStringLiteral("日志已导出至：\n%1").arg(filePath));
        else
            QMessageBox::warning(this, QStringLiteral("导出失败"),
                                 QStringLiteral("无法导出日志，请检查文件路径。"));
    });
}

void ApiLogsPage::setupStatBar()
{
    auto* bar = new QFrame;
    bar->setObjectName("Card");
    auto* barLayout = new QHBoxLayout(bar);
    barLayout->setContentsMargins(20, 16, 20, 16);
    barLayout->setSpacing(24);

    // 从全部记录计算真实统计
    int totalRequests = s_allRecords.size();
    int successCount = 0;
    qint64 totalDuration = 0;
    int durationCount = 0;

    for (const auto& r : s_allRecords) {
        if (r.status == GenerationStatus::Success)
            ++successCount;
        if (r.durationMs > 0) {
            totalDuration += r.durationMs;
            ++durationCount;
        }
    }

    double successRate = totalRequests > 0
                         ? (successCount * 100.0 / totalRequests) : 0.0;
    double avgLatency = durationCount > 0
                        ? (totalDuration / 1000.0 / durationCount) : 0.0;

    struct Stat {
        QString label;
        QString value;
    };
    QList<Stat> stats = {
        {"总请求",   QString::number(totalRequests)},
        {"成功率",   QString::number(successRate, 'f', 1) + "%"},
        {"平均延迟", QString::number(avgLatency, 'f', 1) + "s"},
    };

    for (int i = 0; i < stats.size(); ++i) {
        const auto& s = stats[i];

        auto* cellLayout = new QVBoxLayout;
        cellLayout->setSpacing(4);

        auto* label = new QLabel(s.label);
        label->setObjectName("MutedLabel");
        cellLayout->addWidget(label);

        auto* valueLabel = new QLabel(s.value);
        valueLabel->setObjectName("H1Label");
        cellLayout->addWidget(valueLabel);

        barLayout->addLayout(cellLayout);

        if (i < stats.size() - 1) {
            auto* sep = new QFrame;
            sep->setFrameShape(QFrame::VLine);
            sep->setObjectName("VSep");
            barLayout->addWidget(sep);
        }
    }
    barLayout->addStretch();

    contentLayout()->addWidget(bar);
}

void ApiLogsPage::setupLogTable()
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);

    auto* title = new QLabel("请求日志");
    title->setObjectName("CardTitle");
    cardLayout->addWidget(title);

    auto* desc = new QLabel("点击行查看请求与响应详情");
    desc->setObjectName("CardDescription");
    cardLayout->addWidget(desc);

    m_logTable = new QTableWidget(0, 8);
    m_logTable->setHorizontalHeaderLabels(
        {"时间", "请求 ID", "模型", "输入Token", "输出Token", "延迟", "状态", "错误信息"});
    m_logTable->verticalHeader()->setVisible(false);
    m_logTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_logTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_logTable->horizontalHeader()->setStretchLastSection(true);
    m_logTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_logTable->setMinimumHeight(340);
    connect(m_logTable, &QTableWidget::itemSelectionChanged,
            this, &ApiLogsPage::onLogSelectionChanged);

    cardLayout->addWidget(m_logTable);

    // 分页控件（直接挂入日志卡片）
    setupPagination();
    cardLayout->addLayout(m_pageBarLayout);

    // 初始填充表格
    refreshTable(m_logTable, m_pageLabel);

    contentLayout()->addWidget(card);
}

void ApiLogsPage::setupDetailPanel()
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);

    // 折叠按钮行
    auto* headerRow = new QHBoxLayout;
    auto* title = new QLabel("请求详情");
    title->setObjectName("CardTitle");
    headerRow->addWidget(title);

    headerRow->addStretch();

    m_toggleDetailBtn = new QPushButton;
    m_toggleDetailBtn->setObjectName("SecondaryButton");
    m_toggleDetailBtn->setCursor(Qt::PointingHandCursor);
    m_toggleDetailBtn->setIcon(IconLoader::chevronDown(14));
    m_toggleDetailBtn->setText("收起");
    connect(m_toggleDetailBtn, &QPushButton::clicked,
            this, &ApiLogsPage::onToggleDetail);
    headerRow->addWidget(m_toggleDetailBtn);

    cardLayout->addLayout(headerRow);

    auto* desc = new QLabel("选中日志行后查看请求头、请求体与响应体");
    desc->setObjectName("CardDescription");
    cardLayout->addWidget(desc);

    QFont monoFont(QStringLiteral("JetBrains Mono, Cascadia Code, Consolas, monospace"));
    monoFont.setStyleHint(QFont::Monospace);
    monoFont.setPointSize(9);

    // 请求头
    auto* headerLabel = new QLabel("请求头");
    headerLabel->setObjectName("SectionHeader");
    cardLayout->addWidget(headerLabel);

    m_requestHeaders = new QTextEdit;
    m_requestHeaders->setObjectName("MonoLabel");
    m_requestHeaders->setFont(monoFont);
    m_requestHeaders->setReadOnly(true);
    m_requestHeaders->setMaximumHeight(100);
    cardLayout->addWidget(m_requestHeaders);

    // 请求体
    auto* bodyLabel = new QLabel("请求体");
    bodyLabel->setObjectName("SectionHeader");
    cardLayout->addWidget(bodyLabel);

    m_requestBody = new QTextEdit;
    m_requestBody->setObjectName("MonoLabel");
    m_requestBody->setFont(monoFont);
    m_requestBody->setReadOnly(true);
    m_requestBody->setMaximumHeight(140);
    cardLayout->addWidget(m_requestBody);

    // 响应体
    auto* respLabel = new QLabel("响应体");
    respLabel->setObjectName("SectionHeader");
    cardLayout->addWidget(respLabel);

    m_responseBody = new QTextEdit;
    m_responseBody->setObjectName("MonoLabel");
    m_responseBody->setFont(monoFont);
    m_responseBody->setReadOnly(true);
    m_responseBody->setMaximumHeight(180);
    cardLayout->addWidget(m_responseBody);

    contentLayout()->addWidget(card);
}

void ApiLogsPage::setupPagination()
{
    m_pageBarLayout = new QHBoxLayout;
    m_pageBarLayout->setContentsMargins(0, 0, 0, 0);
    m_pageBarLayout->setSpacing(8);

    s_prevBtn = new QPushButton("上一页");
    s_prevBtn->setObjectName("SecondaryButton");
    s_prevBtn->setCursor(Qt::PointingHandCursor);

    m_pageLabel = new QLabel("第 1 / 1 页");
    m_pageLabel->setObjectName("MutedLabel");

    s_nextBtn = new QPushButton("下一页");
    s_nextBtn->setObjectName("SecondaryButton");
    s_nextBtn->setCursor(Qt::PointingHandCursor);

    m_pageBarLayout->addStretch();
    m_pageBarLayout->addWidget(s_prevBtn);
    m_pageBarLayout->addWidget(m_pageLabel);
    m_pageBarLayout->addWidget(s_nextBtn);

    // 分页按钮连接
    connect(s_prevBtn, &QPushButton::clicked, this, [this]() {
        if (s_currentPage > 1) {
            --s_currentPage;
            refreshTable(m_logTable, m_pageLabel);
        }
    });
    connect(s_nextBtn, &QPushButton::clicked, this, [this]() {
        int totalPages = qMax(1, (s_filteredRecords.size() + kItemsPerPage - 1) / kItemsPerPage);
        if (s_currentPage < totalPages) {
            ++s_currentPage;
            refreshTable(m_logTable, m_pageLabel);
        }
    });
}

void ApiLogsPage::onLogSelectionChanged()
{
    if (!m_logTable)
        return;

    int row = m_logTable->currentRow();
    if (row < 0)
        return;

    // 从表格中读取选中行的基本信息
    QString requestId = m_logTable->item(row, 1)->text();
    QString model = m_logTable->item(row, 2)->text();
    QString status = m_logTable->item(row, 6)->text();

    // 从当前页的过滤记录中找到对应的记录
    int start = (s_currentPage - 1) * kItemsPerPage;
    int recordIdx = start + row;
    if (recordIdx < 0 || recordIdx >= s_filteredRecords.size())
        return;

    const GenerationRecord& r = s_filteredRecords[recordIdx];

    // 请求头
    m_requestHeaders->setPlainText(
        "X-Request-Id: " + r.id + "\n"
        "Model: " + (r.modelId.isEmpty() ? QStringLiteral("default") : r.modelId) + "\n"
        "Temperature: " + QString::number(r.temperature) + "\n"
        "Max Tokens: " + QString::number(r.maxTokens) + "\n"
        "Timestamp: " + r.createdAt.toString(Qt::ISODate));

    // 请求体（用户输入）
    m_requestBody->setPlainText(r.userInput.isEmpty()
        ? QStringLiteral("(无用户输入)")
        : r.userInput);

    // 响应体
    if (r.status == GenerationStatus::Success) {
        m_responseBody->setPlainText(r.output.isEmpty()
            ? QStringLiteral("(空响应)")
            : r.output);
    } else if (r.status == GenerationStatus::Failed) {
        m_responseBody->setPlainText(
            "Error: " + r.errorMessage + "\n\n"
            "Status: " + r.statusString() + "\n"
            "Duration: " + QString::number(r.durationMs) + "ms");
    } else if (r.status == GenerationStatus::Cancelled) {
        m_responseBody->setPlainText(
            "Status: 已取消\n"
            "Duration: " + QString::number(r.durationMs) + "ms");
    } else {
        m_responseBody->setPlainText(
            "Status: " + r.statusString() + "\n"
            "Input Tokens: " + QString::number(r.inputTokens) + "\n"
            "Output Tokens: " + QString::number(r.outputTokens) + "\n"
            "Cost: " + QString::number(r.cost, 'f', 4));
    }
}

void ApiLogsPage::onToggleDetail()
{
    m_detailExpanded = !m_detailExpanded;

    // 切换折叠按钮图标与文字
    m_toggleDetailBtn->setIcon(m_detailExpanded
                               ? IconLoader::chevronDown(14)
                               : IconLoader::chevronRight(14));
    m_toggleDetailBtn->setText(m_detailExpanded ? "收起" : "展开");

    m_requestHeaders->setVisible(m_detailExpanded);
    m_requestBody->setVisible(m_detailExpanded);
    m_responseBody->setVisible(m_detailExpanded);
}
