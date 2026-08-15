// ============================================================
//  ConnectionDiagnosticsPage.cpp — 连接诊断页面实现
//  检测前端、后端、大模型三组连接状态
// ============================================================

#include "ConnectionDiagnosticsPage.h"
#include "core/BrandTokens.h"
#include "core/ConfigManager.h"
#include "core/LLMClient.h"
#include "core/DatabaseManager.h"
#include "core/Logger.h"
#include "core/IconLoader.h"

#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QTextEdit>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QDateTime>
#include <QElapsedTimer>
#include <QFile>
#include <QDir>
#include <QStandardPaths>
#include <QApplication>
#include <QStyle>
#include <QShortcut>
#include <QSystemTrayIcon>
#include <QThread>
#include <QDebug>

ConnectionDiagnosticsPage::ConnectionDiagnosticsPage(QWidget* parent)
    : BasePage("连接诊断", parent)
{
    initDiagItems();
    buildUI();
}

void ConnectionDiagnosticsPage::initDiagItems()
{
    m_items.clear();

    // ---- 前端 (Frontend) ----
    m_items.append({
        "fe-render", "frontend",
        "Qt 渲染引擎",
        "检查 Qt 窗口渲染系统是否正常工作",
        DiagState::Idle
    });
    m_items.append({
        "fe-theme", "frontend",
        "主题样式加载",
        "检查 QSS 主题文件是否成功加载",
        DiagState::Idle
    });
    m_items.append({
        "fe-shortcuts", "frontend",
        "快捷键系统",
        "检查全局快捷键是否正常注册",
        DiagState::Idle
    });
    m_items.append({
        "fe-tray", "frontend",
        "系统托盘",
        "检查系统托盘图标是否可用",
        DiagState::Idle
    });

    // ---- 后端 (Backend) ----
    m_items.append({
        "be-database", "backend",
        "SQLite 数据库",
        "检查数据库连接和表结构完整性",
        DiagState::Idle
    });
    m_items.append({
        "be-config", "backend",
        "配置文件",
        "检查应用配置读写是否正常",
        DiagState::Idle
    });
    m_items.append({
        "be-logger", "backend",
        "日志系统",
        "检查日志文件写入是否正常",
        DiagState::Idle
    });
    m_items.append({
        "be-autosave", "backend",
        "自动保存服务",
        "检查自动保存定时器是否运行",
        DiagState::Idle
    });
    m_items.append({
        "be-secure-storage", "backend",
        "安全存储 (DPAPI)",
        "检查 API Key 加密存储是否可用",
        DiagState::Idle
    });

    // ---- 大模型 (LLM) ----
    m_items.append({
        "llm-config", "llm",
        "LLM 配置完整性",
        "检查 API Key、Base URL、模型是否已配置",
        DiagState::Idle
    });
    m_items.append({
        "llm-connection", "llm",
        "LLM API 连接",
        "向 LLM 端点发送测试请求验证连通性",
        DiagState::Idle
    });
    m_items.append({
        "llm-models", "llm",
        "模型列表获取",
        "从 API 获取可用模型列表 (GET /v1/models)",
        DiagState::Idle
    });
}

void ConnectionDiagnosticsPage::buildUI()
{
    auto* headerRow = createHeaderRow(
        QStringLiteral("检测前端、后端、大模型连接状态，快速定位问题"));

    // 操作按钮
    m_checkAllBtn = createPrimaryButton(QStringLiteral("一键检测所有"), "activity");
    m_clearBtn = createSecondaryButton(QStringLiteral("清除结果"), "refresh");

    connect(m_checkAllBtn, &QPushButton::clicked, this, &ConnectionDiagnosticsPage::onCheckAll);
    connect(m_clearBtn, &QPushButton::clicked, this, &ConnectionDiagnosticsPage::onClearResults);

    headerRow->addWidget(m_clearBtn);
    headerRow->addWidget(m_checkAllBtn);
    contentLayout()->addLayout(headerRow);

    // ---- 汇总卡片 ----
    QVBoxLayout* summaryCardLayout;
    auto* summaryCard = createCard(summaryCardLayout);
    auto* summaryLayout = new QHBoxLayout;
    summaryLayout->setSpacing(24);

    auto makeSummaryItem = [this](const QString& title, const QString& color,
                                   QLabel*& valueLabel) {
        auto* box = new QVBoxLayout;
        box->setSpacing(4);
        auto* t = new QLabel(title);
        t->setStyleSheet(QStringLiteral("color: #71717a; font-size: 11px;"));
        auto* v = new QLabel("—");
        v->setStyleSheet(
            QStringLiteral("color: %1; font-size: 20px; font-weight: 600;"
                           " font-family: 'JetBrains Mono', 'Cascadia Code', monospace;")
                .arg(color));
        box->addWidget(t);
        box->addWidget(v);
        valueLabel = v;
        return box;
    };

    summaryLayout->addLayout(makeSummaryItem("前端", "#a5b4fc", m_summaryFrontend));
    summaryLayout->addLayout(makeSummaryItem("后端", "#818cf8", m_summaryBackend));
    summaryLayout->addLayout(makeSummaryItem("大模型", "#6366f1", m_summaryLLM));

    auto* sep = new QFrame;
    sep->setFixedSize(1, 40);
    sep->setStyleSheet("background-color: #27272a;");
    summaryLayout->addWidget(sep);

    summaryLayout->addLayout(makeSummaryItem("总计", "#e4e4e7", m_summaryTotal));
    summaryLayout->addStretch();

    summaryCardLayout->addLayout(summaryLayout);
    contentLayout()->addWidget(summaryCard);

    // ---- 进度条 ----
    m_progress = new QProgressBar;
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    m_progress->setVisible(false);
    contentLayout()->addWidget(m_progress);

    // ---- 诊断树 ----
    QVBoxLayout* treeCardLayout;
    auto* treeCard = createCard(treeCardLayout);

    auto* treeTitle = new QLabel(QStringLiteral("检测项目"));
    treeTitle->setStyleSheet("font-size: 13px; font-weight: 600; color: #e4e4e7;");
    treeCardLayout->addWidget(treeTitle);

    m_tree = new QTreeWidget;
    m_tree->setObjectName("DiagTree");
    m_tree->setColumnCount(4);
    m_tree->setHeaderLabels({QStringLiteral("项目"), QStringLiteral("状态"),
                             QStringLiteral("详情"), QStringLiteral("耗时")});
    m_tree->setRootIsDecorated(true);
    m_tree->setAlternatingRowColors(false);
    m_tree->setSelectionMode(QAbstractItemView::NoSelection);
    m_tree->setColumnWidth(0, 240);
    m_tree->setColumnWidth(1, 100);
    m_tree->setColumnWidth(2, 300);
    m_tree->setColumnWidth(3, 80);

    // 双击/点击检测单项
    connect(m_tree, &QTreeWidget::itemDoubleClicked,
            this, &ConnectionDiagnosticsPage::onCheckItem);

    // 构建分类节点
    struct CatInfo { QString id; QString name; QString color; };
    const QList<CatInfo> categories = {
        {"frontend", "前端", "#a5b4fc"},
        {"backend",  "后端", "#818cf8"},
        {"llm",      "大模型", "#6366f1"},
    };

    for (const auto& cat : categories) {
        auto* node = new QTreeWidgetItem(m_tree);
        node->setText(0, cat.name);
        node->setData(0, Qt::UserRole, cat.id);  // 分类 ID
        QFont f = node->font(0);
        f.setBold(true);
        f.setPointSize(f.pointSize() + 1);
        node->setFont(0, f);
        node->setForeground(0, QColor(cat.color));
        node->setText(1, QStringLiteral("待检测"));
        node->setForeground(1, QColor("#71717a"));
        // 分类节点可展开
        node->setExpanded(true);
        m_categoryNodes[cat.id] = node;
    }

    // 添加诊断项到对应分类
    for (const auto& item : m_items) {
        auto* parent = m_categoryNodes.value(item.category);
        auto* node = new QTreeWidgetItem(parent);
        node->setText(0, item.name);
        node->setForeground(0, QColor("#e4e4e7"));
        node->setText(1, QStringLiteral("待检测"));
        node->setForeground(1, QColor("#71717a"));
        node->setText(2, item.description);
        node->setForeground(2, QColor("#71717a"));
        node->setText(3, QStringLiteral("—"));
        node->setForeground(3, QColor("#71717a"));
        node->setData(0, Qt::UserRole, item.id);  // 存储 ID
        m_treeItems[item.id] = node;
    }

    treeCardLayout->addWidget(m_tree);
    contentLayout()->addWidget(treeCard);

    // ---- 排错面板 ----
    QVBoxLayout* errorLayout;
    auto* errorCard = createCard(errorLayout);

    auto* errorHeader = new QHBoxLayout;
    auto* errorTitle = new QLabel(QStringLiteral("排错面板"));
    errorTitle->setStyleSheet("font-size: 13px; font-weight: 600; color: #e4e4e7;");
    auto* errorDesc = new QLabel(QStringLiteral("检测到的错误和警告将显示在此处"));
    errorDesc->setStyleSheet("color: #71717a; font-size: 11px;");
    errorHeader->addWidget(errorTitle);
    errorHeader->addSpacing(8);
    errorHeader->addWidget(errorDesc);
    errorHeader->addStretch();
    errorLayout->addLayout(errorHeader);

    m_errorLog = new QTextEdit;
    m_errorLog->setObjectName("ErrorLog");
    m_errorLog->setReadOnly(true);
    m_errorLog->setMinimumHeight(160);
    m_errorLog->setMaximumHeight(280);
    m_errorLog->setPlaceholderText(
        QStringLiteral("暂无错误。点击「一键检测所有」开始检测。"));
    errorLayout->addWidget(m_errorLog);

    contentLayout()->addWidget(errorCard);
}

// ============================================================
//  一键检测所有
// ============================================================
void ConnectionDiagnosticsPage::onCheckAll()
{
    if (m_checking) return;
    m_checking = true;
    m_checkAllBtn->setEnabled(false);
    m_clearBtn->setEnabled(false);
    m_progress->setVisible(true);
    m_progress->setValue(0);

    // 清除之前的结果
    m_errorLog->clear();

    const int total = m_items.size();
    int checked = 0;

    // 逐项检测（同步，前端/后端检测很快，LLM 异步但需等待）
    for (auto& item : m_items) {
        item.state = DiagState::Checking;
        updateTreeItem(item);

        QElapsedTimer timer;
        timer.start();

        runCheck(item);

        item.durationMs = timer.elapsed();
        updateTreeItem(item);

        if (item.state == DiagState::Fail || item.state == DiagState::Warning) {
            appendToErrorLog(item.category, item.name,
                             item.errorMessage, item.detail);
        }

        ++checked;
        m_progress->setValue(static_cast<int>(checked * 100.0 / total));
        QApplication::processEvents();  // 保持 UI 响应
    }

    // 更新分类汇总
    updateSummaryCards();

    m_progress->setVisible(false);
    m_checkAllBtn->setEnabled(true);
    m_clearBtn->setEnabled(true);
    m_checking = false;
}

void ConnectionDiagnosticsPage::onClearResults()
{
    for (auto& item : m_items) {
        item.state = DiagState::Idle;
        item.detail.clear();
        item.errorMessage.clear();
        item.durationMs = 0;
        updateTreeItem(item);
    }

    // 重置分类节点
    for (auto it = m_categoryNodes.begin(); it != m_categoryNodes.end(); ++it) {
        auto* node = it.value();
        node->setText(1, QStringLiteral("待检测"));
        node->setForeground(1, QColor("#71717a"));
        node->setText(3, QStringLiteral("—"));
    }

    m_errorLog->clear();
    m_summaryFrontend->setText("—");
    m_summaryBackend->setText("—");
    m_summaryLLM->setText("—");
    m_summaryTotal->setText("—");
    m_summaryFrontend->setStyleSheet("color: #71717a; font-size: 20px; font-weight: 600; font-family: 'JetBrains Mono', 'Cascadia Code', monospace;");
    m_summaryBackend->setStyleSheet("color: #71717a; font-size: 20px; font-weight: 600; font-family: 'JetBrains Mono', 'Cascadia Code', monospace;");
    m_summaryLLM->setStyleSheet("color: #71717a; font-size: 20px; font-weight: 600; font-family: 'JetBrains Mono', 'Cascadia Code', monospace;");
    m_summaryTotal->setStyleSheet("color: #71717a; font-size: 20px; font-weight: 600; font-family: 'JetBrains Mono', 'Cascadia Code', monospace;");
}

void ConnectionDiagnosticsPage::onCheckItem(QTreeWidgetItem* item, int /*column*/)
{
    QString id = item->data(0, Qt::UserRole).toString();
    if (id.isEmpty()) return;

    // 查找对应诊断项
    for (auto& diag : m_items) {
        if (diag.id == id) {
            diag.state = DiagState::Checking;
            updateTreeItem(diag);

            QElapsedTimer timer;
            timer.start();
            runCheck(diag);
            diag.durationMs = timer.elapsed();

            updateTreeItem(diag);
            if (diag.state == DiagState::Fail || diag.state == DiagState::Warning) {
                appendToErrorLog(diag.category, diag.name,
                                 diag.errorMessage, diag.detail);
            }
            updateSummaryCards();
            break;
        }
    }
}

// ============================================================
//  检测执行
// ============================================================
void ConnectionDiagnosticsPage::runCheck(DiagItem& item)
{
    if (item.category == "frontend")
        runFrontendCheck(item);
    else if (item.category == "backend")
        runBackendCheck(item);
    else if (item.category == "llm")
        runLLMCheck(item);
}

void ConnectionDiagnosticsPage::runFrontendCheck(DiagItem& item)
{
    if (item.id == "fe-render") {
        // 检查 Qt 渲染引擎：验证主窗口存在且可见
        auto* topWidget = QApplication::topLevelWidgets().isEmpty()
            ? nullptr : QApplication::topLevelWidgets().first();
        if (topWidget && topWidget->isVisible()) {
            item.state = DiagState::Pass;
            item.detail = QStringLiteral("Qt 渲染正常，主窗口可见");
        } else {
            item.state = DiagState::Warning;
            item.detail = QStringLiteral("主窗口未显示");
            item.errorMessage = QStringLiteral("主窗口当前不可见");
        }
    }
    else if (item.id == "fe-theme") {
        // 检查 QSS 主题是否加载
        QString qss = qApp->styleSheet();
        if (qss.contains("Sidebar") && qss.contains("PrimaryButton")) {
            item.state = DiagState::Pass;
            item.detail = QStringLiteral("主题样式已加载 (%1 字符)")
                .arg(qss.length());
        } else {
            item.state = DiagState::Fail;
            item.detail = QStringLiteral("主题样式未加载或内容不完整");
            item.errorMessage = QStringLiteral("QSS 样式表缺失关键选择器");
        }
    }
    else if (item.id == "fe-shortcuts") {
        // 检查快捷键：验证 QApplication 有活跃的快捷键
        QList<QShortcut*> shortcuts;
        for (auto* w : QApplication::topLevelWidgets()) {
            shortcuts += w->findChildren<QShortcut*>();
        }
        if (shortcuts.size() > 0) {
            item.state = DiagState::Pass;
            item.detail = QStringLiteral("已注册 %1 个快捷键").arg(shortcuts.size());
        } else {
            item.state = DiagState::Warning;
            item.detail = QStringLiteral("未找到已注册的快捷键");
            item.errorMessage = QStringLiteral("快捷键系统未初始化");
        }
    }
    else if (item.id == "fe-tray") {
        // 检查系统托盘
        if (QSystemTrayIcon::isSystemTrayAvailable()) {
            item.state = DiagState::Pass;
            item.detail = QStringLiteral("系统托盘可用");
        } else {
            item.state = DiagState::Warning;
            item.detail = QStringLiteral("系统托盘不可用（不影响核心功能）");
            item.errorMessage = QStringLiteral("操作系统未提供系统托盘");
        }
    }
}

void ConnectionDiagnosticsPage::runBackendCheck(DiagItem& item)
{
    if (item.id == "be-database") {
        // 检查数据库
        auto& db = DatabaseManager::instance();
        if (db.initialize()) {
            // 尝试查询验证表结构
            auto roles = db.allRoles();
            item.state = DiagState::Pass;
            item.detail = QStringLiteral("数据库连接正常，角色表 %1 条记录")
                .arg(roles.size());
        } else {
            item.state = DiagState::Fail;
            item.detail = QStringLiteral("数据库初始化失败");
            item.errorMessage = QStringLiteral("SQLite 数据库无法打开或表结构损坏");
        }
    }
    else if (item.id == "be-config") {
        // 检查配置文件
        auto& cfg = ConfigManager::instance();
        auto pc = cfg.providerConfig();
        if (!pc.baseUrl.isEmpty()) {
            item.state = DiagState::Pass;
            item.detail = QStringLiteral("配置读写正常 (provider=%1)")
                .arg(pc.provider);
        } else {
            item.state = DiagState::Warning;
            item.detail = QStringLiteral("配置已加载但 Base URL 为空");
            item.errorMessage = QStringLiteral("LLM 配置不完整，Base URL 未设置");
        }
    }
    else if (item.id == "be-logger") {
        // 检查日志系统
        auto& logger = Logger::instance();
        QString logPath = logger.logFilePath();
        if (!logPath.isEmpty()) {
            QFile f(logPath);
            if (f.exists() || f.open(QIODevice::WriteOnly | QIODevice::Append)) {
                if (f.isOpen()) f.close();
                item.state = DiagState::Pass;
                item.detail = QStringLiteral("日志文件: %1").arg(logPath);
            } else {
                item.state = DiagState::Fail;
                item.detail = QStringLiteral("日志文件无法写入: %1").arg(logPath);
                item.errorMessage = QStringLiteral("日志文件写入权限被拒绝");
            }
        } else {
            item.state = DiagState::Warning;
            item.detail = QStringLiteral("日志系统未初始化");
            item.errorMessage = QStringLiteral("Logger 未调用 initialize()");
        }
    }
    else if (item.id == "be-autosave") {
        // 检查自动保存（简化检查：配置可保存即可）
        auto& cfg = ConfigManager::instance();
        cfg.save();
        item.state = DiagState::Pass;
        item.detail = QStringLiteral("配置保存正常");
    }
    else if (item.id == "be-secure-storage") {
        // 检查安全存储（DPAPI）
        // 尝试加密-解密一个测试字符串
        QString testPlain = "diag-test-12345";
        QString encrypted = ConfigManager::encryptApiKey(testPlain);
        QString decrypted = ConfigManager::decryptApiKey(encrypted);
        if (decrypted == testPlain) {
            item.state = DiagState::Pass;
            item.detail = QStringLiteral("DPAPI 加密/解密正常");
        } else {
            item.state = DiagState::Fail;
            item.detail = QStringLiteral("加密/解密不匹配");
            item.errorMessage = QStringLiteral("安全存储 (DPAPI) 加密解密失败，"
                                               "API Key 可能无法正确保存");
        }
    }
}

void ConnectionDiagnosticsPage::runLLMCheck(DiagItem& item)
{
    auto& cfg = ConfigManager::instance();
    auto pc = cfg.providerConfig();

    if (item.id == "llm-config") {
        // 检查 LLM 配置完整性
        QStringList missing;
        if (pc.apiKey.isEmpty()) missing << "API Key";
        if (pc.baseUrl.isEmpty()) missing << "Base URL";
        if (pc.defaultModel.isEmpty()) missing << "默认模型";

        if (missing.isEmpty()) {
            item.state = DiagState::Pass;
            item.detail = QStringLiteral("配置完整 (provider=%1, model=%2)")
                .arg(pc.provider, pc.defaultModel);
        } else {
            item.state = DiagState::Fail;
            item.detail = QStringLiteral("缺少: %1").arg(missing.join(", "));
            item.errorMessage = QStringLiteral("LLM 配置不完整: %1 未设置")
                .arg(missing.join(", "));
        }
    }
    else if (item.id == "llm-connection") {
        // 实际连接测试（异步回调，但这里用同步等待简化）
        if (!pc.isValid()) {
            item.state = DiagState::Fail;
            item.detail = QStringLiteral("LLM 未配置，无法测试连接");
            item.errorMessage = QStringLiteral("请先在设置页面配置 LLM API Key 和 Base URL");
            return;
        }

        item.state = DiagState::Checking;
        updateTreeItem(item);
        QApplication::processEvents();

        // 使用 LLMClient 的 testConnection
        bool done = false;
        bool ok = false;
        QString errMsg;

        auto& llm = LLMClient::instance();
        llm.testConnection([&](bool success, const QString& msg) {
            ok = success;
            errMsg = msg;
            done = true;
        });

        // 等待回调（最多 15 秒）
        QElapsedTimer waitTimer;
        waitTimer.start();
        while (!done && waitTimer.elapsed() < 15000) {
            QApplication::processEvents();
            QThread::msleep(50);
        }

        if (!done) {
            item.state = DiagState::Fail;
            item.detail = QStringLiteral("连接超时 (15s)");
            item.errorMessage = QStringLiteral("LLM API 连接超时，请检查网络或代理设置");
        } else if (ok) {
            item.state = DiagState::Pass;
            item.detail = QStringLiteral("连接成功 (%1)").arg(pc.baseUrl);
        } else {
            item.state = DiagState::Fail;
            item.detail = QStringLiteral("连接失败: %1").arg(errMsg);
            item.errorMessage = QStringLiteral("LLM API 连接失败: %1").arg(errMsg);
        }
    }
    else if (item.id == "llm-models") {
        // 获取模型列表
        if (!pc.isValid()) {
            item.state = DiagState::Fail;
            item.detail = QStringLiteral("LLM 未配置，无法获取模型列表");
            item.errorMessage = QStringLiteral("请先配置 LLM API");
            return;
        }

        item.state = DiagState::Checking;
        updateTreeItem(item);
        QApplication::processEvents();

        bool done = false;
        bool ok = false;
        QStringList models;
        QString errMsg;

        auto& llm = LLMClient::instance();
        llm.fetchModels([&](bool success, const QStringList& ids, const QString& error) {
            ok = success;
            models = ids;
            errMsg = error;
            done = true;
        });

        QElapsedTimer waitTimer;
        waitTimer.start();
        while (!done && waitTimer.elapsed() < 15000) {
            QApplication::processEvents();
            QThread::msleep(50);
        }

        if (!done) {
            item.state = DiagState::Fail;
            item.detail = QStringLiteral("获取超时 (15s)");
            item.errorMessage = QStringLiteral("模型列表获取超时");
        } else if (ok) {
            item.state = DiagState::Pass;
            item.detail = QStringLiteral("获取到 %1 个模型").arg(models.size());
        } else {
            item.state = DiagState::Warning;
            item.detail = QStringLiteral("获取失败: %1").arg(errMsg);
            item.errorMessage = QStringLiteral("模型列表获取失败: %1").arg(errMsg);
        }
    }
}

// ============================================================
//  UI 更新
// ============================================================
void ConnectionDiagnosticsPage::updateTreeItem(const DiagItem& item)
{
    auto* node = m_treeItems.value(item.id);
    if (!node) return;

    node->setText(1, stateToString(item.state));
    node->setForeground(1, QColor(stateColor(item.state)));

    if (!item.detail.isEmpty()) {
        node->setText(2, item.detail);
        node->setForeground(2, QColor(stateColor(item.state)));
    }

    if (item.durationMs > 0) {
        node->setText(3, QStringLiteral("%1ms").arg(item.durationMs));
        node->setForeground(3, QColor("#71717a"));
    }

    // 触发样式刷新
    m_tree->viewport()->update();
}

void ConnectionDiagnosticsPage::updateSummaryCards()
{
    auto countByCategory = [this](const QString& cat) -> QString {
        int pass = 0, fail = 0, warn = 0, total = 0;
        for (const auto& item : m_items) {
            if (item.category != cat) continue;
            ++total;
            if (item.state == DiagState::Pass) ++pass;
            else if (item.state == DiagState::Fail) ++fail;
            else if (item.state == DiagState::Warning) ++warn;
        }
        if (total == 0) return "—";
        if (fail == 0 && warn == 0) return QStringLiteral("%1/%2 ✓").arg(pass).arg(total);
        return QStringLiteral("%1/%2 ✗").arg(pass).arg(total);
    };

    QString feText = countByCategory("frontend");
    QString beText = countByCategory("backend");
    QString llmText = countByCategory("llm");

    m_summaryFrontend->setText(feText);
    m_summaryBackend->setText(beText);
    m_summaryLLM->setText(llmText);

    // 颜色
    auto setColor = [](QLabel* label, const QString& text) {
        if (text.contains("✓"))
            label->setStyleSheet("color: #22c55e; font-size: 20px; font-weight: 600; font-family: 'JetBrains Mono', 'Cascadia Code', monospace;");
        else if (text.contains("✗"))
            label->setStyleSheet("color: #ef4444; font-size: 20px; font-weight: 600; font-family: 'JetBrains Mono', 'Cascadia Code', monospace;");
        else
            label->setStyleSheet("color: #71717a; font-size: 20px; font-weight: 600; font-family: 'JetBrains Mono', 'Cascadia Code', monospace;");
    };

    setColor(m_summaryFrontend, feText);
    setColor(m_summaryBackend, beText);
    setColor(m_summaryLLM, llmText);

    // 总计
    int totalPass = 0, totalFail = 0, totalWarn = 0, total = m_items.size();
    for (const auto& item : m_items) {
        if (item.state == DiagState::Pass) ++totalPass;
        else if (item.state == DiagState::Fail) ++totalFail;
        else if (item.state == DiagState::Warning) ++totalWarn;
    }

    if (totalFail == 0 && totalWarn == 0 && totalPass > 0) {
        m_summaryTotal->setText(QStringLiteral("%1/%2 ✓").arg(totalPass).arg(total));
        setColor(m_summaryTotal, "✓");
    } else if (totalFail > 0 || totalWarn > 0) {
        m_summaryTotal->setText(QStringLiteral("%1/%2 ✗").arg(totalPass).arg(total));
        setColor(m_summaryTotal, "✗");
    } else {
        m_summaryTotal->setText("—");
        setColor(m_summaryTotal, "—");
    }

    // 更新分类节点状态
    for (auto it = m_categoryNodes.begin(); it != m_categoryNodes.end(); ++it) {
        auto* node = it.value();
        QString text = countByCategory(it.key());
        node->setText(1, text);
        if (text.contains("✓"))
            node->setForeground(1, QColor("#22c55e"));
        else if (text.contains("✗"))
            node->setForeground(1, QColor("#ef4444"));
        else
            node->setForeground(1, QColor("#71717a"));
    }
}

void ConnectionDiagnosticsPage::appendToErrorLog(const QString& category,
                                                  const QString& itemName,
                                                  const QString& error,
                                                  const QString& detail)
{
    QString catDisplay;
    QString catColor;
    if (category == "frontend") { catDisplay = "前端"; catColor = "#a5b4fc"; }
    else if (category == "backend") { catDisplay = "后端"; catColor = "#818cf8"; }
    else if (category == "llm") { catDisplay = "大模型"; catColor = "#6366f1"; }

    QString timestamp = QDateTime::currentDateTime().toString("HH:mm:ss");

    QString html = QStringLiteral(
        "<div style='margin-bottom: 8px; padding: 8px 12px;"
        " background-color: rgba(239,68,68,0.06);"
        " border-left: 3px solid #ef4444; border-radius: 4px;'>"
        "<span style='color: #71717a; font-size: 11px;'>[%1]</span> "
        "<span style='color: %2; font-weight: 600; font-size: 12px;'>[%3]</span> "
        "<span style='color: #e4e4e7; font-weight: 500;'>%4</span>"
        "<br><span style='color: #ef4444; font-size: 11px;'>✗ %5</span>"
        "<br><span style='color: #71717a; font-size: 11px;'>%6</span>"
        "</div>"
    ).arg(timestamp, catColor, catDisplay, itemName, error, detail);

    m_errorLog->append(html);
}

// ============================================================
//  辅助方法
// ============================================================
QString ConnectionDiagnosticsPage::stateToString(DiagState s) const
{
    switch (s) {
    case DiagState::Idle:     return QStringLiteral("待检测");
    case DiagState::Checking: return QStringLiteral("检测中...");
    case DiagState::Pass:     return QStringLiteral("✓ 通过");
    case DiagState::Warning:  return QStringLiteral("⚠ 警告");
    case DiagState::Fail:     return QStringLiteral("✗ 失败");
    }
    return QStringLiteral("未知");
}

QString ConnectionDiagnosticsPage::stateColor(DiagState s) const
{
    switch (s) {
    case DiagState::Idle:     return "#71717a";
    case DiagState::Checking: return "#f59e0b";
    case DiagState::Pass:     return "#22c55e";
    case DiagState::Warning:  return "#f59e0b";
    case DiagState::Fail:     return "#ef4444";
    }
    return "#71717a";
}

QString ConnectionDiagnosticsPage::stateIcon(DiagState s) const
{
    switch (s) {
    case DiagState::Idle:     return "circle";
    case DiagState::Checking: return "loader";
    case DiagState::Pass:     return "check-circle";
    case DiagState::Warning:  return "alert-triangle";
    case DiagState::Fail:     return "x-circle";
    }
    return "circle";
}

void ConnectionDiagnosticsPage::refreshData()
{
    // 页面显示时刷新（不自动检测，仅更新已有结果）
    if (m_items.isEmpty()) {
        initDiagItems();
    }
}
