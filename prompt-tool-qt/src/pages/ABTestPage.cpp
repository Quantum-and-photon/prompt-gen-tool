// ============================================================
//  ABTestPage.cpp — A/B 测试管理页面实现
//  测试列表（表格）+ 变体详情对比对话框（并排展示 + 设为获胜）
// ============================================================

#include "ABTestPage.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/ABTestService.h"

#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QAbstractItemView>
#include <QComboBox>
#include <QLineEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QMenu>
#include <QAction>

// ============================================================
//  Helper functions
// ============================================================

namespace {
    QString formatTokens(int tokens)
    {
        if (tokens <= 0) return QStringLiteral("0");
        if (tokens >= 1000) return QStringLiteral("%1K").arg(tokens / 1000.0, 0, 'f', 1);
        return QString::number(tokens);
    }

    QString formatCost(double cost)
    {
        if (cost <= 0) return QStringLiteral("—");
        return QStringLiteral("$%1").arg(cost, 0, 'f', 4);
    }

    QString formatDuration(int ms)
    {
        if (ms <= 0) return QStringLiteral("—");
        if (ms < 1000) return QStringLiteral("%1 ms").arg(ms);
        return QStringLiteral("%1 s").arg(ms / 1000.0, 0, 'f', 2);
    }
}

// ============================================================
//  ABTestPage
// ============================================================

ABTestPage::ABTestPage(QWidget* parent)
    : BasePage(QStringLiteral("A/B 测试"), parent)
{
    buildUI();
    refreshData();

    auto* svc = ABTestService::instance();
    connect(svc, &ABTestService::testCreated, this, [this](const ABTest&) { refreshData(); });
    connect(svc, &ABTestService::testUpdated, this, [this](const ABTest&) { refreshData(); });
    connect(svc, &ABTestService::testDeleted, this, [this](const QString&) { refreshData(); });
    connect(svc, &ABTestService::winnerSet,   this, [this](const QString&, const QString&) { refreshData(); });
}

// ------------------------------------------------------------
//  构建 UI
// ------------------------------------------------------------

void ABTestPage::buildUI()
{
    // ---- 头部行：标题 + 描述 + 新建 + 刷新按钮 ----
    auto* header = createHeaderRow(QStringLiteral("对比不同参数/模型的生成效果"));
    auto* newBtn = createPrimaryButton(QStringLiteral("新建测试"), QStringLiteral("plus"));
    newBtn->setMinimumHeight(36);
    auto* refreshBtn = createSecondaryButton(QStringLiteral("刷新"), QStringLiteral("refresh-cw"));
    refreshBtn->setMinimumHeight(36);
    header->addWidget(newBtn);
    header->addWidget(refreshBtn);
    contentLayout()->addLayout(header);

    connect(refreshBtn, &QPushButton::clicked, this, &ABTestPage::onRefresh);
    connect(newBtn, &QPushButton::clicked, this, [this]() {
        QMessageBox::information(this, QStringLiteral("新建 A/B 测试"),
            QStringLiteral("A/B 测试在生成界面创建：选择同一提示词，配置多个变体"
                           "（不同模型/参数）后并排运行即可生成对比测试。"));
    });

    // ---- 筛选栏：搜索框 + 状态下拉 ----
    auto* filterBar = new QHBoxLayout;
    filterBar->setSpacing(12);

    m_searchEdit = new QLineEdit;
    m_searchEdit->setObjectName(QStringLiteral("SearchInput"));
    m_searchEdit->setPlaceholderText(QStringLiteral("搜索测试标题..."));
    m_searchEdit->addAction(IconLoader::load(QStringLiteral("search"), 14, Brand::MutedForeground),
                            QLineEdit::LeadingPosition);
    m_searchEdit->setMinimumHeight(34);
    m_searchEdit->setClearButtonEnabled(true);
    filterBar->addWidget(m_searchEdit, 1);

    m_filterCombo = new QComboBox;
    m_filterCombo->setObjectName(QStringLiteral("FilterCombo"));
    m_filterCombo->setMinimumHeight(34);
    m_filterCombo->setMinimumWidth(140);
    m_filterCombo->addItem(QStringLiteral("全部测试"));
    m_filterCombo->addItem(QStringLiteral("已设获胜"));
    m_filterCombo->addItem(QStringLiteral("未设获胜"));
    filterBar->addWidget(m_filterCombo);

    contentLayout()->addLayout(filterBar);

    connect(m_searchEdit, &QLineEdit::textChanged, this, &ABTestPage::onSearchChanged);
    connect(m_filterCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) { onFilterChanged(); });

    // ---- 表格 ----
    m_table = new QTableWidget(0, 5);
    m_table->setObjectName(QStringLiteral("ABTestTable"));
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
        QStringLiteral("测试标题"),
        QStringLiteral("变体数量"),
        QStringLiteral("创建时间"),
        QStringLiteral("获胜变体"),
        QStringLiteral("操作")
    };
    m_table->setHorizontalHeaderLabels(headers);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setHighlightSections(false);

    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_table, &QTableWidget::customContextMenuRequested,
            this, &ABTestPage::onContextMenu);

    contentLayout()->addWidget(m_table, 1);

    // ---- 空状态 ----
    m_emptyLabel = new QLabel(QStringLiteral("暂无 A/B 测试记录"));
    m_emptyLabel->setObjectName(QStringLiteral("MutedLabel"));
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setStyleSheet(QStringLiteral(
        "font-size: 15px; padding: 60px; color: %1;").arg(Brand::MutedForeground));
    m_emptyLabel->setVisible(false);
    contentLayout()->addWidget(m_emptyLabel);
}

// ------------------------------------------------------------
//  刷新数据
// ------------------------------------------------------------

void ABTestPage::refreshData()
{
    m_tests = ABTestService::instance()->allTests();
    populateTable();
}

void ABTestPage::populateTable()
{
    // 应用搜索与筛选
    const int filterIdx = m_filterCombo ? m_filterCombo->currentIndex() : 0;
    QList<ABTest> filtered;
    for (const auto& t : m_tests) {
        if (!m_searchText.isEmpty() &&
            !t.title.contains(m_searchText, Qt::CaseInsensitive))
            continue;
        if (filterIdx == 1 && t.winnerVariantId.isEmpty()) continue; // 已设获胜
        if (filterIdx == 2 && !t.winnerVariantId.isEmpty()) continue; // 未设获胜
        filtered.append(t);
    }

    m_table->setRowCount(0);
    m_table->setRowCount(filtered.size());

    for (int i = 0; i < filtered.size(); ++i) {
        const auto& test = filtered[i];

        // 测试标题
        auto* titleItem = new QTableWidgetItem(
            test.title.isEmpty() ? QStringLiteral("未命名测试") : test.title);
        titleItem->setData(Qt::UserRole, test.id);
        m_table->setItem(i, 0, titleItem);

        // 变体数量
        auto* countItem = new QTableWidgetItem(QString::number(test.variants.size()));
        countItem->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(i, 1, countItem);

        // 创建时间
        const QString timeStr = test.createdAt.isValid()
            ? test.createdAt.toString(QStringLiteral("yyyy-MM-dd HH:mm"))
            : QStringLiteral("—");
        auto* timeItem = new QTableWidgetItem(timeStr);
        timeItem->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(i, 2, timeItem);

        // 获胜变体
        auto* winnerItem = new QTableWidgetItem(winnerLabel(test));
        winnerItem->setTextAlignment(Qt::AlignCenter);
        if (!test.winnerVariantId.isEmpty())
            winnerItem->setForeground(QColor(Brand::Success));
        m_table->setItem(i, 3, winnerItem);

        // 操作按钮
        m_table->setCellWidget(i, 4, createActionButtons(test.id));
    }

    // 切换空状态
    if (filtered.isEmpty()) {
        m_table->setVisible(false);
        m_emptyLabel->setVisible(true);
    } else {
        m_table->setVisible(true);
        m_emptyLabel->setVisible(false);
    }
}

QString ABTestPage::winnerLabel(const ABTest& test) const
{
    if (test.winnerVariantId.isEmpty())
        return QStringLiteral("未设置");
    for (const auto& v : test.variants) {
        if (v.id == test.winnerVariantId)
            return v.label.isEmpty() ? v.modelId : v.label;
    }
    return QStringLiteral("已删除");
}

// ------------------------------------------------------------
//  行内操作按钮
// ------------------------------------------------------------

QWidget* ABTestPage::createActionButtons(const QString& testId)
{
    auto* widget = new QWidget;
    auto* layout = new QHBoxLayout(widget);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->setSpacing(6);

    // 查看详情按钮
    auto* viewBtn = new QPushButton;
    viewBtn->setIcon(IconLoader::load(QStringLiteral("eye"), 14, Brand::Primary));
    viewBtn->setFixedSize(30, 30);
    viewBtn->setCursor(Qt::PointingHandCursor);
    viewBtn->setToolTip(QStringLiteral("查看详情"));
    viewBtn->setStyleSheet(QStringLiteral(
        "QPushButton { background-color: %1; border: 1px solid %2; border-radius: 6px; }"
        "QPushButton:hover { background-color: rgba(129,140,248,0.15); border-color: %3; }")
        .arg(Brand::Popover, Brand::Border, Brand::Primary));
    layout->addWidget(viewBtn);

    // 删除按钮
    auto* delBtn = new QPushButton;
    delBtn->setIcon(IconLoader::load(QStringLiteral("trash-2"), 14, Brand::Error.name()));
    delBtn->setFixedSize(30, 30);
    delBtn->setCursor(Qt::PointingHandCursor);
    delBtn->setToolTip(QStringLiteral("删除"));
    delBtn->setStyleSheet(QStringLiteral(
        "QPushButton { background-color: %1; border: 1px solid %2; border-radius: 6px; }"
        "QPushButton:hover { background-color: rgba(239,68,68,0.15); border-color: %3; }")
        .arg(Brand::Popover, Brand::Border, Brand::Error.name()));
    layout->addWidget(delBtn);

    connect(viewBtn, &QPushButton::clicked, this, [this, testId]() {
        showDetailDialog(testId);
    });
    connect(delBtn, &QPushButton::clicked, this, [this, testId]() {
        deleteTest(testId);
    });

    return widget;
}

// ------------------------------------------------------------
//  详情对话框：变体并排对比
// ------------------------------------------------------------

void ABTestPage::showDetailDialog(const QString& testId)
{
    // 循环：设置获胜后重建对话框以反映最新状态
    for (;;) {
        ABTest test = ABTestService::instance()->getTest(testId);
        if (test.id.isEmpty()) {
            QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("未找到该测试。"));
            return;
        }

        QDialog dlg(this);
        dlg.setWindowTitle(QStringLiteral("A/B 测试详情"));
        dlg.setMinimumSize(900, 600);
        dlg.setStyleSheet(QStringLiteral(
            "QDialog { background-color: %1; }"
            "QLabel { color: %2; }")
            .arg(Brand::Background, Brand::Foreground));

        auto* layout = new QVBoxLayout(&dlg);
        layout->setContentsMargins(20, 20, 20, 20);
        layout->setSpacing(12);

        // ---- 标题 ----
        auto* titleLabel = new QLabel(test.title.isEmpty()
            ? QStringLiteral("未命名测试") : test.title);
        titleLabel->setStyleSheet(QStringLiteral(
            "font-size: 18px; font-weight: 600; color: %1;").arg(Brand::Foreground));
        layout->addWidget(titleLabel);

        // ---- 用户输入卡片 ----
        if (!test.userInput.isEmpty()) {
            QVBoxLayout* inputLayout;
            auto* inputCard = createCard(inputLayout);
            inputLayout->setContentsMargins(12, 12, 12, 12);
            inputLayout->setSpacing(6);

            auto* inputTitle = new QLabel(QStringLiteral("用户输入"));
            inputTitle->setStyleSheet(QStringLiteral(
                "font-size: 12px; font-weight: 600; color: %1;").arg(Brand::MutedForeground));
            inputLayout->addWidget(inputTitle);

            auto* inputLabel = new QLabel(test.userInput);
            inputLabel->setWordWrap(true);
            inputLabel->setStyleSheet(QStringLiteral(
                "color: %1; font-size: 13px;").arg(Brand::Foreground));
            inputLayout->addWidget(inputLabel);

            layout->addWidget(inputCard);
        }

        // ---- 元信息行 ----
        auto* metaRow = new QHBoxLayout;
        metaRow->setSpacing(16);
        const QString timeStr = test.createdAt.isValid()
            ? test.createdAt.toString(QStringLiteral("yyyy-MM-dd HH:mm"))
            : QStringLiteral("—");
        auto* timeMeta = new QLabel(QStringLiteral("创建时间：%1").arg(timeStr));
        timeMeta->setStyleSheet(QStringLiteral(
            "color: %1; font-size: 12px;").arg(Brand::MutedForeground));
        auto* countMeta = new QLabel(QStringLiteral("变体数量：%1").arg(test.variants.size()));
        countMeta->setStyleSheet(QStringLiteral(
            "color: %1; font-size: 12px;").arg(Brand::MutedForeground));
        metaRow->addWidget(timeMeta);
        metaRow->addWidget(countMeta);
        metaRow->addStretch();
        layout->addLayout(metaRow);

        // ---- 变体并排对比区 ----
        if (test.variants.isEmpty()) {
            auto* empty = new QLabel(QStringLiteral("该测试暂无变体数据"));
            empty->setAlignment(Qt::AlignCenter);
            empty->setStyleSheet(QStringLiteral(
                "color: %1; font-size: 14px; padding: 40px;").arg(Brand::MutedForeground));
            layout->addWidget(empty, 1);
        } else {
            auto* scroll = new QScrollArea;
            scroll->setWidgetResizable(true);
            scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
            scroll->setStyleSheet(QStringLiteral(
                "QScrollArea { background-color: transparent; border: none; }"
                "QScrollBar:vertical { background: %1; width: 8px; border-radius: 4px; }"
                "QScrollBar::handle:vertical { background: %2; border-radius: 4px; }"
                "QScrollBar:horizontal { background: %1; height: 8px; border-radius: 4px; }"
                "QScrollBar::handle:horizontal { background: %2; border-radius: 4px; }")
                .arg(Brand::Background, Brand::Border));

            auto* variantsContainer = new QWidget;
            variantsContainer->setStyleSheet(QStringLiteral("background: transparent;"));
            auto* variantsLayout = new QHBoxLayout(variantsContainer);
            variantsLayout->setContentsMargins(0, 0, 0, 0);
            variantsLayout->setSpacing(16);
            variantsLayout->addStretch();

            for (const auto& v : test.variants) {
                variantsLayout->addWidget(
                    buildVariantCard(v, test.winnerVariantId, test.id, &dlg), 0, Qt::AlignTop);
            }
            variantsLayout->addStretch();

            scroll->setWidget(variantsContainer);
            layout->addWidget(scroll, 1);
        }

        // ---- 关闭按钮 ----
        auto* btnBox = new QDialogButtonBox(QDialogButtonBox::Close);
        btnBox->button(QDialogButtonBox::Close)->setText(QStringLiteral("关闭"));
        layout->addWidget(btnBox);
        connect(btnBox, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

        // 执行对话框：Accepted 表示已设置获胜，需重建
        if (dlg.exec() != QDialog::Accepted)
            break;
    }
}

// ------------------------------------------------------------
//  构建单个变体卡片
// ------------------------------------------------------------

QWidget* ABTestPage::buildVariantCard(const ABTestVariant& variant, const QString& winnerId,
                                       const QString& testId, QDialog* dialogParent)
{
    const bool isWinner = (variant.id == winnerId);
    const bool success = variant.success;

    auto* card = new QFrame;
    card->setObjectName(QStringLiteral("VariantCard"));
    card->setMinimumWidth(260);
    card->setMaximumWidth(340);
    const QString borderColor = isWinner ? Brand::Primary : Brand::Border;
    card->setStyleSheet(QStringLiteral(
        "QFrame#VariantCard { background-color: %1; border: 1px solid %2; border-radius: %3; }")
        .arg(Brand::Card, borderColor).arg(Brand::RadiusSmall));

    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(14, 14, 14, 14);
    cardLayout->setSpacing(8);

    // ---- 头部：标签 + 获胜标记 ----
    auto* headerRow = new QHBoxLayout;
    headerRow->setSpacing(6);

    auto* labelLbl = new QLabel(variant.label.isEmpty()
        ? QStringLiteral("变体") : variant.label);
    labelLbl->setStyleSheet(QStringLiteral(
        "font-size: 14px; font-weight: 600; color: %1;").arg(Brand::Foreground));
    headerRow->addWidget(labelLbl);

    if (isWinner) {
        auto* winnerTag = new QLabel(QStringLiteral("获胜"));
        winnerTag->setAlignment(Qt::AlignCenter);
        winnerTag->setStyleSheet(QStringLiteral(
            "background-color: %1; color: %2; border-radius: %3; "
            "padding: 2px 8px; font-size: 11px; font-weight: 600;")
            .arg(Brand::Primary, Brand::PrimaryFg).arg(Brand::RadiusSmall));
        headerRow->addWidget(winnerTag);
    }
    headerRow->addStretch();
    cardLayout->addLayout(headerRow);

    // 模型
    auto* modelLbl = new QLabel(variant.modelId.isEmpty()
        ? QStringLiteral("未知模型") : variant.modelId);
    modelLbl->setStyleSheet(QStringLiteral(
        "color: %1; font-size: 12px;").arg(Brand::MutedForeground));
    cardLayout->addWidget(modelLbl);

    // ---- 状态徽章（成功=绿 / 失败=红） ----
    const QColor& statusColor = success ? Brand::Success : Brand::Error;
    auto* statusBadge = new QLabel(success ? QStringLiteral("成功") : QStringLiteral("失败"));
    statusBadge->setAlignment(Qt::AlignCenter);
    statusBadge->setStyleSheet(QStringLiteral(
        "background-color: rgba(%1, %2, %3, 0.18); color: %4; border-radius: %5; "
        "padding: 3px 10px; font-size: 12px; font-weight: 600;")
        .arg(statusColor.red()).arg(statusColor.green()).arg(statusColor.blue())
        .arg(statusColor.name()).arg(Brand::RadiusSmall));
    cardLayout->addWidget(statusBadge);

    // ---- 指标网格 ----
    auto* metricsGrid = new QGridLayout;
    metricsGrid->setSpacing(4);
    metricsGrid->setContentsMargins(0, 0, 0, 0);

    auto addMetric = [&metricsGrid](int row, int col, const QString& label, const QString& value) {
        auto* l = new QLabel(label);
        l->setStyleSheet(QStringLiteral(
            "color: %1; font-size: 11px;").arg(Brand::MutedForeground));
        auto* v = new QLabel(value);
        v->setStyleSheet(QStringLiteral(
            "color: %1; font-size: 12px; font-weight: 600;").arg(Brand::Foreground));
        metricsGrid->addWidget(l, row, col);
        metricsGrid->addWidget(v, row + 1, col);
    };

    addMetric(0, 0, QStringLiteral("温度"),      QString::number(variant.temperature, 'f', 2));
    addMetric(0, 1, QStringLiteral("最大Token"),  QString::number(variant.maxTokens));
    addMetric(2, 0, QStringLiteral("输入Token"),  formatTokens(variant.inputTokens));
    addMetric(2, 1, QStringLiteral("输出Token"),  formatTokens(variant.outputTokens));
    addMetric(4, 0, QStringLiteral("花费"),       formatCost(variant.cost));
    addMetric(4, 1, QStringLiteral("耗时"),       formatDuration(variant.durationMs));

    cardLayout->addLayout(metricsGrid);

    // ---- 输出内容 ----
    auto* outputTitle = new QLabel(QStringLiteral("生成输出"));
    outputTitle->setStyleSheet(QStringLiteral(
        "color: %1; font-size: 11px; font-weight: 600;").arg(Brand::MutedForeground));
    cardLayout->addWidget(outputTitle);

    auto* outputScroll = new QScrollArea;
    outputScroll->setWidgetResizable(true);
    outputScroll->setStyleSheet(QStringLiteral(
        "QScrollArea { background-color: %1; border: 1px solid %2; border-radius: %3; }"
        "QScrollBar:vertical { background: transparent; width: 6px; border-radius: 3px; }"
        "QScrollBar::handle:vertical { background: %2; border-radius: 3px; }")
        .arg(Brand::Popover, Brand::Border).arg(Brand::RadiusSmall));

    const QString outputText = success
        ? (variant.output.isEmpty() ? QStringLiteral("（无输出内容）") : variant.output)
        : (variant.errorMessage.isEmpty() ? QStringLiteral("（未知错误）") : variant.errorMessage);
    auto* outputLabel = new QLabel(outputText);
    outputLabel->setWordWrap(true);
    outputLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    outputLabel->setStyleSheet(QStringLiteral(
        "color: %1; font-size: 12px; padding: 8px; background: transparent;")
        .arg(success ? Brand::Foreground : Brand::Error.name()));
    outputScroll->setWidget(outputLabel);
    outputScroll->setMinimumHeight(120);
    outputScroll->setMaximumHeight(220);
    cardLayout->addWidget(outputScroll, 1);

    // ---- 设为获胜按钮 ----
    auto* winnerBtn = new QPushButton;
    winnerBtn->setMinimumHeight(32);
    if (isWinner) {
        winnerBtn->setText(QStringLiteral("当前获胜"));
        winnerBtn->setEnabled(false);
        winnerBtn->setIcon(IconLoader::load(QStringLiteral("star"), 14, Brand::PrimaryFg));
        winnerBtn->setStyleSheet(QStringLiteral(
            "QPushButton { background-color: %1; border: 1px solid %1; border-radius: %2; "
            "color: %3; padding: 6px 12px; font-size: 12px; font-weight: 600; }"
            "QPushButton:disabled { color: %3; }")
            .arg(Brand::Primary).arg(Brand::RadiusSmall).arg(Brand::PrimaryFg));
    } else {
        winnerBtn->setText(QStringLiteral("设为获胜"));
        winnerBtn->setCursor(Qt::PointingHandCursor);
        winnerBtn->setIcon(IconLoader::load(QStringLiteral("star"), 14, Brand::Primary));
        winnerBtn->setStyleSheet(QStringLiteral(
            "QPushButton { background-color: %1; border: 1px solid %2; border-radius: %3; "
            "color: %4; padding: 6px 12px; font-size: 12px; }"
            "QPushButton:hover { background-color: %5; border-color: %5; color: %6; }")
            .arg(Brand::Card, Brand::Border).arg(Brand::RadiusSmall)
            .arg(Brand::Foreground, Brand::Primary, Brand::PrimaryFg));
    }
    cardLayout->addWidget(winnerBtn);

    // 绑定设为获胜
    if (!isWinner && dialogParent) {
        const QString variantId = variant.id;
        connect(winnerBtn, &QPushButton::clicked, dialogParent,
                [this, testId, variantId, dialogParent]() {
            if (ABTestService::instance()->setWinner(testId, variantId)) {
                QMessageBox::information(dialogParent, QStringLiteral("设置成功"),
                    QStringLiteral("已将该变体设为获胜变体。"));
                dialogParent->done(QDialog::Accepted);
            } else {
                QMessageBox::warning(dialogParent, QStringLiteral("设置失败"),
                    QStringLiteral("无法设置获胜变体，请重试。"));
            }
        });
    }

    return card;
}

// ------------------------------------------------------------
//  删除测试
// ------------------------------------------------------------

void ABTestPage::deleteTest(const QString& testId)
{
    const auto ret = QMessageBox::question(this, QStringLiteral("确认删除"),
        QStringLiteral("确定要删除该 A/B 测试吗？此操作不可撤销。"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    if (ABTestService::instance()->deleteTest(testId)) {
        refreshData();
        QMessageBox::information(this, QStringLiteral("删除成功"),
            QStringLiteral("A/B 测试已删除。"));
    } else {
        QMessageBox::warning(this, QStringLiteral("删除失败"),
            QStringLiteral("无法删除该测试，请重试。"));
    }
}

// ------------------------------------------------------------
//  右键菜单
// ------------------------------------------------------------

void ABTestPage::onContextMenu(const QPoint& pos)
{
    const QModelIndex index = m_table->indexAt(pos);
    if (!index.isValid()) return;

    const int row = index.row();
    QTableWidgetItem* item = m_table->item(row, 0);
    if (!item) return;

    const QString testId = item->data(Qt::UserRole).toString();
    if (testId.isEmpty()) return;

    auto* menu = new QMenu(this);
    menu->setStyleSheet(QStringLiteral(
        "QMenu { background-color: %1; border: 1px solid %2; border-radius: 8px; padding: 4px; }"
        "QMenu::item { padding: 6px 24px; border-radius: 4px; color: %3; }"
        "QMenu::item:selected { background-color: %4; color: %5; }")
        .arg(Brand::Popover, Brand::Border, Brand::Foreground, Brand::Primary, Brand::PrimaryFg));

    auto* viewAction = menu->addAction(
        IconLoader::load(QStringLiteral("eye"), 14, Brand::Primary),
        QStringLiteral("查看详情"));
    auto* deleteAction = menu->addAction(
        IconLoader::load(QStringLiteral("trash-2"), 14, Brand::Error.name()),
        QStringLiteral("删除"));

    QAction* selected = menu->exec(m_table->viewport()->mapToGlobal(pos));

    if (selected == viewAction)
        showDetailDialog(testId);
    else if (selected == deleteAction)
        deleteTest(testId);

    menu->deleteLater();
}

// ------------------------------------------------------------
//  槽函数
// ------------------------------------------------------------

void ABTestPage::onRefresh()
{
    refreshData();
}

void ABTestPage::onSearchChanged(const QString& text)
{
    m_searchText = text.trimmed();
    populateTable();
}

void ABTestPage::onFilterChanged()
{
    populateTable();
}
