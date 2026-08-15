// ExportCenterPage.cpp — 导出中心页面实现
// 使用 ExportService / DatabaseManager 替代硬编码模拟数据

#include "ExportCenterPage.h"
#include "widgets/StatCard.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"
#include "core/ExportService.h"
#include "core/NotificationService.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QFrame>
#include <QPushButton>
#include <QRadioButton>
#include <QButtonGroup>
#include <QCheckBox>
#include <QTextEdit>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QFont>
#include <QBrush>
#include <QFileDialog>
#include <QMessageBox>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>

// ---- helpers ----

namespace {
    QString formatFileSize(qint64 bytes)
    {
        if (bytes >= 1024 * 1024)
            return QStringLiteral("%1 MB").arg(QString::number(bytes / (1024.0 * 1024.0), 'f', 1));
        if (bytes >= 1024)
            return QStringLiteral("%1 KB").arg(QString::number(bytes / 1024.0, 'f', 1));
        return QStringLiteral("%1 B").arg(bytes);
    }

    QString estimateSize(const QList<Prompt>& prompts, const QString& format,
                         ExportService& svc)
    {
        if (prompts.isEmpty())
            return QStringLiteral("~0 B");

        // Generate content for the first prompt to estimate per-prompt size
        QString sample;
        if (format == QStringLiteral("json"))
            sample = svc.promptToJson(prompts.first());
        else if (format == QStringLiteral("markdown"))
            sample = svc.promptToMarkdown(prompts.first());
        else if (format == QStringLiteral("txt"))
            sample = svc.promptToText(prompts.first());
        else
            sample = svc.promptToHtml(prompts.first());

        qint64 perPrompt = sample.toUtf8().size();
        qint64 total = perPrompt * prompts.size();
        return QStringLiteral("~") + formatFileSize(total);
    }

    QString typeToString(PromptType type)
    {
        switch (type) {
        case PromptType::Text:     return QStringLiteral("文本");
        case PromptType::Image:    return QStringLiteral("图像");
        case PromptType::Video:    return QStringLiteral("视频");
        case PromptType::Audio:    return QStringLiteral("音频");
        case PromptType::Software: return QStringLiteral("软件");
        }
        return QStringLiteral("文本");
    }
}

// ============================ ExportCenterPage ============================

ExportCenterPage::ExportCenterPage(QWidget* parent)
    : BasePage("导出中心", parent)
{
    buildUI();
    refreshData();

    // Connect to ExportService completion signal
    connect(&ExportService::instance(), &ExportService::exportCompleted,
            this, &ExportCenterPage::onExportCompleted);

    // Refresh when prompts change
    connect(&AppContext::instance(), &AppContext::promptsChanged,
            this, [this]() { refreshData(); });
}

void ExportCenterPage::buildUI()
{
    buildHeader(contentLayout());

    auto* mainLayout = new QHBoxLayout;
    mainLayout->setSpacing(16);
    contentLayout()->addLayout(mainLayout, 1);

    buildLeftConfig(mainLayout);
    buildRightArea(mainLayout);
}

void ExportCenterPage::buildHeader(QVBoxLayout* parent)
{
    auto* header = createHeaderRow("批量导出提示词，支持多种格式与自定义范围");
    parent->addLayout(header);

    // 3 个统计卡片 — 使用真实数据库统计
    auto* grid = new QGridLayout;
    grid->setSpacing(16);

    int promptCnt = DatabaseManager::instance().promptCount();
    int favCnt    = DatabaseManager::instance().favoriteCount();
    int genCnt    = DatabaseManager::instance().generationCount();

    auto* c1 = new StatCard("database", "可导出提示词", QString::number(promptCnt),
                            QString("收藏 %1").arg(favCnt), true);
    auto* c2 = new StatCard("star", "收藏夹提示词", QString::number(favCnt),
                            QString("占比 %1%").arg(promptCnt > 0 ? favCnt * 100 / promptCnt : 0), true);
    auto* c3 = new StatCard("history", "生成记录", QString::number(genCnt),
                            "可导出历史", true);
    grid->addWidget(c1, 0, 0);
    grid->addWidget(c2, 0, 1);
    grid->addWidget(c3, 0, 2);
    for (int c = 0; c < 3; ++c)
        grid->setColumnStretch(c, 1);
    parent->addLayout(grid);
}

void ExportCenterPage::buildLeftConfig(QHBoxLayout* root)
{
    auto* leftFrame = new QFrame;
    leftFrame->setObjectName("Card");
    leftFrame->setFixedWidth(360);
    leftFrame->setStyleSheet(QStringLiteral(
        "QRadioButton { color: %1; font-size: 13px; spacing: 8px; }"
        "QCheckBox { color: %1; font-size: 13px; spacing: 8px; }")
        .arg(Brand::Foreground));

    auto* leftLayout = new QVBoxLayout(leftFrame);
    leftLayout->setContentsMargins(20, 20, 20, 20);
    leftLayout->setSpacing(16);

    // 1. 导出范围
    auto* scopeTitle = new QLabel("导出范围");
    scopeTitle->setObjectName("SectionHeader");
    leftLayout->addWidget(scopeTitle);

    m_scopeGroup = new QButtonGroup(this);
    m_scopeGroup->setExclusive(true);
    const QStringList scopes = {"全部提示词", "仅收藏夹", "最近30天", "自定义选择"};
    for (int i = 0; i < scopes.size(); ++i) {
        auto* rb = new QRadioButton(scopes[i]);
        rb->setCursor(Qt::PointingHandCursor);
        if (i == 0) rb->setChecked(true);
        m_scopeGroup->addButton(rb, i);
        leftLayout->addWidget(rb);
    }

    // 2. 导出格式 2x2 网格 — 匹配 ExportService 支持的格式
    auto* fmtTitle = new QLabel("导出格式");
    fmtTitle->setObjectName("SectionHeader");
    leftLayout->addWidget(fmtTitle);

    m_formatGroup = new QButtonGroup(this);
    m_formatGroup->setExclusive(true);

    auto* fmtGrid = new QGridLayout;
    fmtGrid->setSpacing(10);
    struct Fmt { QString icon; QString name; QString desc; };
    const QList<Fmt> fmts = {
        {"code",      "JSON",     "结构化数据，便于程序解析"},
        {"file-text", "Markdown", "可读性强，适合文档分享"},
        {"file-text", "TXT",      "纯文本格式，兼容性最佳"},
        {"grid",      "HTML",     "网页格式，支持样式排版"}
    };
    for (int i = 0; i < fmts.size(); ++i) {
        auto* card = createFormatCard(fmts[i].icon, fmts[i].name,
                                      fmts[i].desc, QString(), i, i == 0);
        fmtGrid->addWidget(card, i / 2, i % 2);
    }
    for (int c = 0; c < 2; ++c)
        fmtGrid->setColumnStretch(c, 1);
    leftLayout->addLayout(fmtGrid);

    // 3. 导出选项
    auto* optTitle = new QLabel("导出选项");
    optTitle->setObjectName("SectionHeader");
    leftLayout->addWidget(optTitle);

    const QStringList opts = {"包含生成历史", "包含安全报告", "包含版本信息",
                              "包含使用统计", "压缩为 ZIP"};
    for (int i = 0; i < opts.size(); ++i) {
        auto* cb = new QCheckBox(opts[i]);
        cb->setCursor(Qt::PointingHandCursor);
        if (i == 0 || i == 2) cb->setChecked(true);
        leftLayout->addWidget(cb);
    }

    leftLayout->addStretch();

    // 4. 状态标签
    m_statusLabel = new QLabel;
    m_statusLabel->setObjectName("MutedLabel");
    m_statusLabel->setStyleSheet(
        QStringLiteral("QLabel { color: %1; font-size: 12px; }").arg(Brand::MutedForeground));
    leftLayout->addWidget(m_statusLabel);

    // 5. 底部预估 + 按钮
    auto* estRow = new QHBoxLayout;
    estRow->setSpacing(8);
    auto* estIcon = new QLabel;
    estIcon->setPixmap(IconLoader::load("database", 14, Brand::MutedForeground).pixmap(14, 14));
    estRow->addWidget(estIcon);
    m_estimateLabel = new QLabel("预估总量：—");
    m_estimateLabel->setObjectName("MonoLabel");
    estRow->addWidget(m_estimateLabel);
    estRow->addStretch();
    leftLayout->addLayout(estRow);

    auto* btnRow = new QHBoxLayout;
    btnRow->setSpacing(10);
    auto* exportBtn = createPrimaryButton("开始导出", "download");
    auto* cancelBtn = createSecondaryButton("重置");
    btnRow->addWidget(exportBtn, 1);
    btnRow->addWidget(cancelBtn);
    leftLayout->addLayout(btnRow);

    root->addWidget(leftFrame);

    connect(exportBtn, &QPushButton::clicked, this, &ExportCenterPage::onExport);
    connect(cancelBtn, &QPushButton::clicked, this, &ExportCenterPage::onCancel);
    connect(m_scopeGroup, &QButtonGroup::idClicked, this, &ExportCenterPage::onScopeChanged);
    connect(m_formatGroup, &QButtonGroup::idClicked, this, &ExportCenterPage::onFormatClicked);
}

QWidget* ExportCenterPage::createFormatCard(const QString& icon, const QString& name,
                                            const QString& desc, const QString& /*size*/,
                                            int id, bool selected)
{
    auto* card = new QFrame;
    card->setObjectName("FormatCard");
    card->setCursor(Qt::PointingHandCursor);

    auto applyStyle = [card](bool on) {
        card->setStyleSheet(QStringLiteral(
            "QFrame#FormatCard { background-color: %1; border: 1px solid %2; border-radius: 10px; }"
            "QFrame#FormatCard:hover { border-color: #3f3f46; }")
            .arg(on ? QStringLiteral("rgba(129,140,248,0.10)") : Brand::Card,
                 on ? Brand::Primary : Brand::Border));
    };
    applyStyle(selected);

    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(6);

    auto* topRow = new QHBoxLayout;
    topRow->setSpacing(8);
    auto* iconLbl = new QLabel;
    iconLbl->setPixmap(IconLoader::load(icon, 18, Brand::Primary).pixmap(18, 18));
    topRow->addWidget(iconLbl);
    auto* nameLbl = new QLabel(name);
    nameLbl->setStyleSheet(QStringLiteral(
        "QLabel { color: %1; font-size: 14px; font-weight: 700; }").arg(Brand::Foreground));
    topRow->addWidget(nameLbl);
    topRow->addStretch();
    auto* radio = new QRadioButton;
    radio->setCursor(Qt::PointingHandCursor);
    if (selected) radio->setChecked(true);
    m_formatGroup->addButton(radio, id);
    topRow->addWidget(radio);
    layout->addLayout(topRow);

    auto* descLbl = new QLabel(desc);
    descLbl->setWordWrap(true);
    descLbl->setStyleSheet(QStringLiteral(
        "QLabel { color: %1; font-size: 12px; }").arg(Brand::MutedForeground));
    layout->addWidget(descLbl);

    connect(radio, &QRadioButton::toggled, this, [applyStyle](bool on) { applyStyle(on); });

    return card;
}

void ExportCenterPage::buildRightArea(QHBoxLayout* root)
{
    auto* rightLayout = new QVBoxLayout;
    rightLayout->setSpacing(16);

    // 上方：格式预览
    QVBoxLayout* previewLayout;
    auto* previewCard = createCard(previewLayout);
    auto* previewTitle = new QLabel("格式预览");
    previewTitle->setObjectName("SectionHeader");
    previewLayout->addWidget(previewTitle);
    auto* previewDesc = new QLabel("基于实际提示词数据生成的格式示例");
    previewDesc->setObjectName("MutedLabel");
    previewLayout->addWidget(previewDesc);
    setupPreview(previewLayout);
    rightLayout->addWidget(previewCard, 1);

    // 下方：导出历史
    QVBoxLayout* historyLayout;
    auto* historyCard = createCard(historyLayout);
    auto* historyTitle = new QLabel("导出历史");
    historyTitle->setObjectName("SectionHeader");
    historyLayout->addWidget(historyTitle);
    auto* historyDesc = new QLabel("本次会话中的导出记录");
    historyDesc->setObjectName("MutedLabel");
    historyLayout->addWidget(historyDesc);
    setupHistory(historyLayout);
    rightLayout->addWidget(historyCard, 1);

    root->addLayout(rightLayout, 1);
}

void ExportCenterPage::setupPreview(QVBoxLayout* cardLayout)
{
    m_preview = new QTextEdit;
    m_preview->setReadOnly(true);
    m_preview->setObjectName("JsonPreview");
    QFont monoFont;
    QStringList monoFamilies = Brand::FontMono.split(',', Qt::SkipEmptyParts);
    for (auto& f : monoFamilies) f = f.trimmed();
    monoFont.setFamilies(monoFamilies);
    monoFont.setPointSize(10);
    monoFont.setStyleHint(QFont::Monospace);
    m_preview->setFont(monoFont);

    cardLayout->addWidget(m_preview, 1);
}

void ExportCenterPage::setupHistory(QVBoxLayout* cardLayout)
{
    m_history = new QTableWidget(0, 6);
    m_history->setObjectName("HistoryTable");
    m_history->setHorizontalHeaderLabels(
        {"文件名", "格式", "条数", "大小", "状态", "时间"});
    m_history->verticalHeader()->setVisible(false);
    m_history->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_history->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_history->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_history->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_history->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_history->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_history->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_history->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    m_history->setMinimumHeight(220);

    // Show empty state
    m_history->insertRow(0);
    auto* emptyItem = new QTableWidgetItem("暂无导出记录");
    emptyItem->setTextAlignment(Qt::AlignCenter);
    emptyItem->setForeground(QBrush(QColor(Brand::MutedForeground)));
    m_history->setItem(0, 0, emptyItem);
    m_history->setSpan(0, 0, 1, 6);

    cardLayout->addWidget(m_history);
}

// ---- data logic ----

void ExportCenterPage::refreshData()
{
    updatePreview();
    updateEstimate();
}

QString ExportCenterPage::currentFormatString() const
{
    int id = m_formatGroup ? m_formatGroup->checkedId() : 0;
    switch (id) {
    case 0:  return QStringLiteral("json");
    case 1:  return QStringLiteral("markdown");
    case 2:  return QStringLiteral("txt");
    case 3:  return QStringLiteral("html");
    default: return QStringLiteral("json");
    }
}

QString ExportCenterPage::currentFormatName() const
{
    int id = m_formatGroup ? m_formatGroup->checkedId() : 0;
    switch (id) {
    case 0:  return QStringLiteral("JSON");
    case 1:  return QStringLiteral("Markdown");
    case 2:  return QStringLiteral("TXT");
    case 3:  return QStringLiteral("HTML");
    default: return QStringLiteral("JSON");
    }
}

QList<Prompt> ExportCenterPage::currentScopePrompts() const
{
    int scopeId = m_scopeGroup ? m_scopeGroup->checkedId() : 0;
    auto& db = DatabaseManager::instance();

    switch (scopeId) {
    case 0:  // 全部提示词
        return db.allPrompts();
    case 1:  // 仅收藏夹
        return db.favoritedPrompts();
    case 2: {  // 最近30天
        QDateTime cutoff = QDateTime::currentDateTime().addDays(-30);
        QList<Prompt> result;
        for (const auto& p : db.allPrompts()) {
            if (p.updatedAt.isValid() && p.updatedAt >= cutoff)
                result.append(p);
        }
        return result;
    }
    case 3:  // 自定义选择 — 暂返回全部，可后续扩展选择器
        return db.allPrompts();
    default:
        return db.allPrompts();
    }
}

void ExportCenterPage::updatePreview()
{
    if (!m_preview)
        return;

    QList<Prompt> prompts = currentScopePrompts();
    if (prompts.isEmpty()) {
        m_preview->setPlainText(QStringLiteral("# 暂无可导出的提示词\n\n数据库中没有提示词数据。"));
        return;
    }

    // Use the first prompt as a preview sample
    const Prompt& sample = prompts.first();
    QString format = currentFormatString();
    auto& svc = ExportService::instance();

    QString content;
    if (format == QStringLiteral("json"))
        content = svc.promptToJson(sample);
    else if (format == QStringLiteral("markdown"))
        content = svc.promptToMarkdown(sample);
    else if (format == QStringLiteral("txt"))
        content = svc.promptToText(sample);
    else
        content = svc.promptToHtml(sample);

    // Truncate very long previews
    if (content.length() > 5000) {
        content = content.left(5000) + QStringLiteral("\n\n... (预览已截断，完整内容将在导出文件中呈现)");
    }

    m_preview->setPlainText(content);
}

void ExportCenterPage::updateEstimate()
{
    QList<Prompt> prompts = currentScopePrompts();
    auto& svc = ExportService::instance();
    QString format = currentFormatString();

    if (prompts.isEmpty()) {
        m_estimateLabel->setText(QStringLiteral("预估总量：0 条 · ~0 B"));
        return;
    }

    QString sizeEst = estimateSize(prompts, format, svc);
    m_estimateLabel->setText(QStringLiteral("预估总量：%1 条 · %2")
                                 .arg(prompts.size())
                                 .arg(sizeEst));
}

void ExportCenterPage::addHistoryEntry(const QString& fileName, const QString& format,
                                       int count, const QString& size, bool success)
{
    if (!m_history)
        return;

    // Remove the empty-state row if present
    if (m_history->rowCount() == 1) {
        auto* item = m_history->item(0, 0);
        if (item && item->text() == QStringLiteral("暂无导出记录")) {
            m_history->removeRow(0);
        }
    }

    int row = m_history->rowCount();
    m_history->insertRow(row);

    QFileInfo fi(fileName);
    m_history->setItem(row, 0, new QTableWidgetItem(fi.fileName()));

    auto* fmtItem = new QTableWidgetItem(format);
    fmtItem->setTextAlignment(Qt::AlignCenter);
    m_history->setItem(row, 1, fmtItem);

    auto* countItem = new QTableWidgetItem(QString::number(count));
    countItem->setTextAlignment(Qt::AlignCenter);
    m_history->setItem(row, 2, countItem);

    m_history->setItem(row, 3, new QTableWidgetItem(size));

    auto* statusItem = new QTableWidgetItem(success ? QStringLiteral("已完成") : QStringLiteral("失败"));
    statusItem->setForeground(QBrush(success ? QColor(Brand::Success) : QColor(Brand::Error)));
    statusItem->setTextAlignment(Qt::AlignCenter);
    m_history->setItem(row, 4, statusItem);

    m_history->setItem(row, 5, new QTableWidgetItem(
        QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm"))));

    m_history->setRowHeight(row, 40);

    // Scroll to the new row
    m_history->scrollToItem(m_history->item(row, 0));
}

// ---- slots ----

void ExportCenterPage::onExport()
{
    QList<Prompt> prompts = currentScopePrompts();

    if (prompts.isEmpty()) {
        NotificationService::instance().notifyWarning("导出", "当前范围内没有可导出的提示词");
        return;
    }

    QString format = currentFormatString();
    QString formatName = currentFormatName();

    // Build default file name
    QString defaultExt;
    if (format == QStringLiteral("json"))        defaultExt = QStringLiteral(".json");
    else if (format == QStringLiteral("markdown")) defaultExt = QStringLiteral(".md");
    else if (format == QStringLiteral("txt"))    defaultExt = QStringLiteral(".txt");
    else                                         defaultExt = QStringLiteral(".html");

    QString defaultName = QStringLiteral("prompts_export_%1%2")
                             .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")))
                             .arg(defaultExt);

    // For batch export, ask user to choose a directory; for single prompt, ask for a file
    QString savePath;

    if (prompts.size() == 1) {
        savePath = QFileDialog::getSaveFileName(
            this, QStringLiteral("导出提示词"), defaultName,
            QStringLiteral("%1 文件 (*%2);;所有文件 (*.*)").arg(formatName).arg(defaultExt));
    } else {
        savePath = QFileDialog::getExistingDirectory(
            this, QStringLiteral("选择导出目录"),
            QDir::homePath());
    }

    if (savePath.isEmpty())
        return;

    m_statusLabel->setText(QStringLiteral("正在导出 %1 条提示词为 %2 格式...")
                               .arg(prompts.size())
                               .arg(formatName));
    m_statusLabel->setStyleSheet(
        QStringLiteral("QLabel { color: %1; font-size: 12px; }").arg(Brand::Primary));

    bool success = false;
    QString resultPath;

    auto& svc = ExportService::instance();

    if (prompts.size() == 1) {
        // Single prompt — export to file
        success = svc.exportToFile(prompts.first(), savePath, format);
        resultPath = savePath;
    } else {
        // Batch — export to directory
        success = svc.exportBatch(prompts, savePath, format);
        resultPath = savePath;
    }

    // Calculate size
    QString sizeStr;
    if (success) {
        if (prompts.size() == 1) {
            QFileInfo fi(savePath);
            sizeStr = formatFileSize(fi.size());
        } else {
            // Sum sizes of all files in the output directory matching the format
            QDir dir(savePath);
            qint64 total = 0;
            QStringList filters;
            if (format == QStringLiteral("json"))        filters << "*.json";
            else if (format == QStringLiteral("markdown")) filters << "*.md";
            else if (format == QStringLiteral("txt"))    filters << "*.txt";
            else                                         filters << "*.html";
            for (const auto& entry : dir.entryInfoList(filters, QDir::Files)) {
                total += entry.size();
            }
            sizeStr = formatFileSize(total);
        }
    } else {
        sizeStr = QStringLiteral("—");
    }

    // Add history entry
    addHistoryEntry(resultPath, formatName, prompts.size(), sizeStr, success);

    // Update status
    if (success) {
        m_statusLabel->setText(QStringLiteral("导出成功：%1").arg(resultPath));
        m_statusLabel->setStyleSheet(
            QStringLiteral("QLabel { color: %1; font-size: 12px; }")
                .arg(QStringLiteral("#22c55e")));
    } else {
        m_statusLabel->setText(QStringLiteral("导出失败，请检查文件路径和权限"));
        m_statusLabel->setStyleSheet(
            QStringLiteral("QLabel { color: %1; font-size: 12px; }")
                .arg(QStringLiteral("#ef4444")));
    }
}

void ExportCenterPage::onCancel()
{
    // Reset scope to "all prompts"
    if (m_scopeGroup->button(0))
        m_scopeGroup->button(0)->setChecked(true);

    // Reset format to JSON
    if (m_formatGroup->button(0))
        m_formatGroup->button(0)->setChecked(true);

    // Clear status
    m_statusLabel->setText(QString());
    m_statusLabel->setStyleSheet(
        QStringLiteral("QLabel { color: %1; font-size: 12px; }").arg(Brand::MutedForeground));

    refreshData();
}

void ExportCenterPage::onScopeChanged(int /*id*/)
{
    updateEstimate();
    updatePreview();
}

void ExportCenterPage::onFormatClicked(int /*id*/)
{
    updateEstimate();
    updatePreview();
}

void ExportCenterPage::onExportCompleted(const QString& filePath, bool success)
{
    if (success) {
        NotificationService::instance().notifySuccess(
            QStringLiteral("导出完成"),
            QStringLiteral("文件已保存至：%1").arg(filePath));
    } else {
        NotificationService::instance().notifyError(
            QStringLiteral("导出失败"),
            QStringLiteral("导出过程中发生错误，请重试"));
    }
}
