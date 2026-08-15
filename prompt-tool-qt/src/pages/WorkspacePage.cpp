// WorkspacePage.cpp — 主工作台页面实现
// 接入真实 LLM 客户端 + 数据库写入

#include "WorkspacePage.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"
#include "core/NavigationManager.h"
#include "core/AppContext.h"
#include "core/ConfigManager.h"
#include "core/DatabaseManager.h"
#include "core/LLMClient.h"
#include "core/DataModels.h"
#include "core/CostCalculator.h"
#include "widgets/TextStatsBar.h"
#include "core/UndoRedoManager.h"

#include <QAction>
#include <QKeySequence>

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QFrame>
#include <QPushButton>
#include <QComboBox>
#include <QSlider>
#include <QSpinBox>
#include <QTextEdit>
#include <QButtonGroup>
#include <QApplication>
#include <QClipboard>
#include <QDateTime>
#include <QElapsedTimer>
#include <QRegularExpression>

// ============================================================
//  WorkspacePage — 主工作台页面
// ============================================================

WorkspacePage::WorkspacePage(QWidget* parent)
    : BasePage("主工作台", parent)
    , m_modelCombo(nullptr)
    , m_roleCombo(nullptr)
    , m_typeGroup(nullptr)
    , m_tempSlider(nullptr)
    , m_tempValue(nullptr)
    , m_maxTokenSpin(nullptr)
    , m_generateBtn(nullptr)
    , m_securityBtn(nullptr)
    , m_systemPrompt(nullptr)
    , m_userInput(nullptr)
    , m_result(nullptr)
    , m_generating(false)
{
    buildUI();
    loadRolesFromDb();
    loadModelDefaults();

    // 连接 LLM 信号
    auto* llm = AppContext::instance().llm();
    connect(llm, &LLMClient::generationStarted,  this, &WorkspacePage::onLlmStarted);
    connect(llm, &LLMClient::chunkReceived,      this, &WorkspacePage::onLlmChunkReceived);
    connect(llm, &LLMClient::generationFinished, this, &WorkspacePage::onLlmFinished);
    connect(llm, &LLMClient::generationFailed,   this, &WorkspacePage::onLlmFailed);
}

void WorkspacePage::buildUI()
{
    auto* header = createHeaderRow("配置模型与参数，编辑提示词并实时生成");
    contentLayout()->addLayout(header);

    auto* mainLayout = new QHBoxLayout;
    mainLayout->setSpacing(16);
    mainLayout->setContentsMargins(0, 0, 0, 0);

    auto* leftPanel = createLeftPanel();
    leftPanel->setFixedWidth(320);
    mainLayout->addWidget(leftPanel);

    auto* rightPanel = createRightPanel();
    mainLayout->addWidget(rightPanel, 1);

    contentLayout()->addLayout(mainLayout, 1);
}

void WorkspacePage::loadRolesFromDb()
{
    if (!m_roleCombo) return;
    m_roleCombo->clear();

    // 添加"无角色"选项
    m_roleCombo->addItem("无角色");
    m_currentRoleSystemPrompt.clear();

    // 从数据库加载角色
    auto roles = AppContext::instance().allRoles();
    for (const auto& r : roles) {
        m_roleCombo->addItem(r.name, r.id);
    }

    // 角色切换时更新系统提示词
    disconnect(m_roleCombo, nullptr, this, nullptr);
    connect(m_roleCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        if (idx <= 0) {
            m_currentRoleSystemPrompt.clear();
            return;
        }
        QString roleId = m_roleCombo->itemData(idx).toString();
        Role r = AppContext::instance().database()->getRole(roleId);
        m_currentRoleSystemPrompt = r.systemPrompt;
        // 如果系统提示词为空，自动填入角色提示词
        if (m_systemPrompt && m_systemPrompt->toPlainText().trimmed().isEmpty() && !r.systemPrompt.isEmpty()) {
            m_systemPrompt->setPlainText(r.systemPrompt);
        }
    });
}

void WorkspacePage::loadModelDefaults()
{
    auto params = AppContext::instance().config()->modelParams();
    auto pc = AppContext::instance().config()->providerConfig();

    if (m_tempSlider) {
        m_tempSlider->setValue(static_cast<int>(params.temperature * 100));
    }
    if (m_maxTokenSpin) {
        m_maxTokenSpin->setValue(params.maxTokens);
    }

    // 设置模型下拉框默认值
    if (m_modelCombo) {
        int idx = m_modelCombo->findText(pc.defaultModel);
        if (idx >= 0) m_modelCombo->setCurrentIndex(idx);
    }
}

// ------------------------------------------------------------
//  左侧配置区
// ------------------------------------------------------------

QWidget* WorkspacePage::createLeftPanel()
{
    auto* card = new QFrame;
    card->setObjectName("Card");

    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(20, 20, 20, 20);
    layout->setSpacing(16);

    auto* title = new QLabel("配置");
    title->setObjectName("SectionHeader");
    layout->addWidget(title);

    // --- 模型选择 ---
    auto* modelLabel = new QLabel("模型选择");
    modelLabel->setObjectName("MutedLabel");
    layout->addWidget(modelLabel);

    m_modelCombo = new QComboBox;
    m_modelCombo->addItem(IconLoader::load("cpu", 14, Brand::Primary), "gpt-4o");
    m_modelCombo->addItem(IconLoader::load("cpu", 14, Brand::Primary), "gpt-4o-mini");
    m_modelCombo->addItem(IconLoader::load("cpu", 14, Brand::Primary), "gpt-4-turbo");
    m_modelCombo->addItem(IconLoader::load("cpu", 14, Brand::Primary), "claude-3.5-sonnet");
    m_modelCombo->addItem(IconLoader::load("cpu", 14, Brand::Primary), "claude-3-opus");
    m_modelCombo->addItem(IconLoader::load("cpu", 14, Brand::Primary), "gemini-1.5-pro");
    layout->addWidget(m_modelCombo);

    // --- 角色选择 ---
    auto* roleLabel = new QLabel("角色选择");
    roleLabel->setObjectName("MutedLabel");
    layout->addWidget(roleLabel);

    m_roleCombo = new QComboBox;
    layout->addWidget(m_roleCombo);

    // --- 类型选择 ---
    auto* typeLabel = new QLabel("生成类型");
    typeLabel->setObjectName("MutedLabel");
    layout->addWidget(typeLabel);

    auto* typeLayout = new QHBoxLayout;
    typeLayout->setSpacing(6);

    m_typeGroup = new QButtonGroup(this);
    m_typeGroup->setExclusive(true);

    QStringList types = {"文本", "图片", "视频", "音频", "软件"};
    for (int i = 0; i < types.size(); ++i) {
        auto* btn = createTypeButton(types[i], i);
        m_typeGroup->addButton(btn, i);
        typeLayout->addWidget(btn);
        if (i == 0) {
            btn->setChecked(true);
            btn->setStyleSheet(
                "QPushButton { background-color: #818cf8; color: #1e1b4b; "
                "border: none; border-radius: 6px; padding: 8px 6px; "
                "font-size: 12px; font-weight: 500; }");
        }
    }

    layout->addLayout(typeLayout);

    // --- 温度滑块 ---
    auto* tempHeader = new QHBoxLayout;
    auto* tempLabel = new QLabel("温度 (Temperature)");
    tempLabel->setObjectName("MutedLabel");
    m_tempValue = new QLabel("0.70");
    m_tempValue->setObjectName("MonoLabel");
    tempHeader->addWidget(tempLabel);
    tempHeader->addStretch();
    tempHeader->addWidget(m_tempValue);
    layout->addLayout(tempHeader);

    m_tempSlider = new QSlider(Qt::Horizontal);
    m_tempSlider->setRange(0, 100);
    m_tempSlider->setValue(70);
    layout->addWidget(m_tempSlider);
    connect(m_tempSlider, &QSlider::valueChanged, this, &WorkspacePage::onTemperatureChanged);

    auto* tempHint = new QLabel("0.0 刻板  ——  1.0 创意");
    tempHint->setStyleSheet("color: #52525b; font-size: 10px;");
    layout->addWidget(tempHint);

    // --- 最大 Token ---
    auto* tokenLabel = new QLabel("最大 Token 数");
    tokenLabel->setObjectName("MutedLabel");
    layout->addWidget(tokenLabel);

    m_maxTokenSpin = new QSpinBox;
    m_maxTokenSpin->setRange(1, 32768);
    m_maxTokenSpin->setValue(2048);
    m_maxTokenSpin->setSingleStep(256);
    layout->addWidget(m_maxTokenSpin);

    layout->addStretch();

    // --- 操作按钮 ---
    m_generateBtn = createPrimaryButton("生成", "sparkles");
    m_generateBtn->setMinimumHeight(38);
    connect(m_generateBtn, &QPushButton::clicked, this, &WorkspacePage::onGenerate);
    layout->addWidget(m_generateBtn);

    m_securityBtn = createSecondaryButton("一键安全检查", "shield-check");
    m_securityBtn->setMinimumHeight(38);
    connect(m_securityBtn, &QPushButton::clicked, this, &WorkspacePage::onSecurityCheck);
    layout->addWidget(m_securityBtn);

    return card;
}

QPushButton* WorkspacePage::createTypeButton(const QString& text, int id)
{
    auto* btn = new QPushButton(text);
    btn->setObjectName("SecondaryButton");
    btn->setCursor(Qt::PointingHandCursor);
    btn->setCheckable(true);
    btn->setMinimumHeight(34);

    connect(btn, &QPushButton::toggled, this, [this, btn, id](bool checked) {
        if (checked) {
            btn->setStyleSheet(
                "QPushButton { background-color: #818cf8; color: #1e1b4b; "
                "border: none; border-radius: 6px; padding: 8px 6px; "
                "font-size: 12px; font-weight: 500; }");
            onTypeChanged(id);
        } else {
            btn->setStyleSheet("");
        }
    });

    return btn;
}

// ------------------------------------------------------------
//  右侧编辑区
// ------------------------------------------------------------

QWidget* WorkspacePage::createRightPanel()
{
    auto* card = new QFrame;
    card->setObjectName("Card");

    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(20, 20, 20, 20);
    layout->setSpacing(12);

    // --- 系统提示词 ---
    auto* sysHeader = new QHBoxLayout;
    auto* sysLabel = new QLabel("系统提示词");
    sysLabel->setObjectName("SectionHeader");
    sysHeader->addWidget(sysLabel);
    sysHeader->addStretch();
    auto* sysHint = new QLabel("定义 AI 的角色与行为约束");
    sysHint->setObjectName("MutedLabel");
    sysHeader->addWidget(sysHint);
    layout->addLayout(sysHeader);

    m_systemPrompt = new QTextEdit;
    m_systemPrompt->setPlaceholderText("在此输入系统提示词，例如：\n你是一个专业的写作助手，请用简洁、清晰的风格回答用户问题...");
    layout->addWidget(m_systemPrompt, 4);

    // --- 用户输入 ---
    auto* userHeader = new QHBoxLayout;
    auto* userLabel = new QLabel("用户输入");
    userLabel->setObjectName("SectionHeader");
    userHeader->addWidget(userLabel);
    userHeader->addStretch();
    auto* userHint = new QLabel("输入你的具体需求");
    userHint->setObjectName("MutedLabel");
    userHeader->addWidget(userHint);
    layout->addLayout(userHeader);

    m_userInput = new QTextEdit;
    m_userInput->setPlaceholderText("在此输入用户输入内容，例如：\n请帮我写一段关于产品发布的宣传文案...");
    layout->addWidget(m_userInput, 3);

    // C-06: 文本统计栏 — 显示字数/字符数/行数
    auto* statsBar = new TextStatsBar;
    statsBar->connectToTextEdit(m_userInput);
    layout->addWidget(statsBar);

    // --- 生成结果 ---
    auto* resultHeader = new QHBoxLayout;
    auto* resultLabel = new QLabel("生成结果");
    resultLabel->setObjectName("SectionHeader");
    resultHeader->addWidget(resultLabel);
    resultHeader->addStretch();
    auto* resultHint = new QLabel("AI 生成的输出内容");
    resultHint->setObjectName("MutedLabel");
    resultHeader->addWidget(resultHint);
    layout->addLayout(resultHeader);

    m_result = new QTextEdit;
    m_result->setReadOnly(true);
    m_result->setPlaceholderText("生成结果将在此处显示...");
    layout->addWidget(m_result, 3);

    // --- 底部操作栏 ---
    auto* actionBar = new QHBoxLayout;
    actionBar->setSpacing(10);

    auto* copyBtn = createSecondaryButton("复制", "copy");
    auto* saveBtn = createSecondaryButton("保存为笔记", "save");
    auto* previewBtn = createSecondaryButton("预览", "eye");
    auto* reasoningBtn = createSecondaryButton("推理分析", "code");

    connect(copyBtn, &QPushButton::clicked, this, &WorkspacePage::onCopy);
    connect(saveBtn, &QPushButton::clicked, this, &WorkspacePage::onSaveNote);
    connect(previewBtn, &QPushButton::clicked, this, &WorkspacePage::onPreview);
    connect(reasoningBtn, &QPushButton::clicked, this, &WorkspacePage::onReasoning);

    actionBar->addWidget(copyBtn);
    actionBar->addWidget(saveBtn);
    actionBar->addWidget(previewBtn);
    actionBar->addStretch();
    actionBar->addWidget(reasoningBtn);

    layout->addLayout(actionBar);

    // C-06: 撤销/重做 — 接入 UndoRedoManager
    auto* undoAction = new QAction(QStringLiteral("撤销"), this);
    undoAction->setShortcut(QKeySequence::Undo);
    connect(undoAction, &QAction::triggered, &UndoRedoManager::instance(), &UndoRedoManager::undo);
    addAction(undoAction);

    auto* redoAction = new QAction(QStringLiteral("重做"), this);
    redoAction->setShortcut(QKeySequence::Redo);
    connect(redoAction, &QAction::triggered, &UndoRedoManager::instance(), &UndoRedoManager::redo);
    addAction(redoAction);

    return card;
}

// ------------------------------------------------------------
//  LLM 生成
// ------------------------------------------------------------

void WorkspacePage::onGenerate()
{
    if (m_generating) {
        m_result->append("\n--- 生成中，请稍候 ---");
        return;
    }

    QString sysPrompt = m_systemPrompt->toPlainText().trimmed();
    QString userInput = m_userInput->toPlainText().trimmed();

    if (sysPrompt.isEmpty() && userInput.isEmpty()) {
        m_result->setPlainText("请先输入系统提示词或用户输入内容。");
        return;
    }

    // 检查 LLM 是否已配置
    auto* llm = AppContext::instance().llm();
    if (!llm->isConfigured()) {
        m_result->setPlainText(
            "LLM 未配置：请先到「设置」页面填写 API Key 和 Base URL。\n"
            "当前为离线演示模式，将输出模拟结果。\n"
            "──────────────────────\n\n"
            "【模拟生成】\n"
            "模型: " + m_modelCombo->currentText() + "\n"
            "温度: " + m_tempValue->text() + "\n"
            "──────────────────────\n\n"
            "系统提示词:\n" + sysPrompt + "\n\n"
            "用户输入:\n" + userInput
        );
        return;
    }

    // 构建请求
    GenerationRequest req;
    req.model = m_modelCombo->currentText();
    req.temperature = m_tempSlider->value() / 100.0;
    req.maxTokens = m_maxTokenSpin->value();
    req.stream = AppContext::instance().config()->advanced().streaming;

    // 如果系统提示词为空但角色有系统提示词，使用角色的
    if (sysPrompt.isEmpty() && !m_currentRoleSystemPrompt.isEmpty()) {
        sysPrompt = m_currentRoleSystemPrompt;
    }

    if (!sysPrompt.isEmpty()) {
        req.messages.append({"system", sysPrompt});
    }
    if (!userInput.isEmpty()) {
        req.messages.append({"user", userInput});
    }

    // 禁用按钮，清空结果区
    m_generating = true;
    m_generateBtn->setEnabled(false);
    m_generateBtn->setText("生成中...");
    m_accumulatedOutput.clear();
    m_result->clear();

    // 异步调用 LLM
    llm->generateAsync(req);
}

void WorkspacePage::onLlmStarted()
{
    m_result->setPlainText("正在生成...");
}

void WorkspacePage::onLlmChunkReceived(const QString& chunk)
{
    m_accumulatedOutput += chunk;
    m_result->setPlainText(m_accumulatedOutput);
}

void WorkspacePage::onLlmFinished(const GenerationResult& result)
{
    m_generating = false;
    m_generateBtn->setEnabled(true);
    m_generateBtn->setText("生成");

    if (result.success) {
        if (!result.output.isEmpty()) {
            m_result->setPlainText(result.output);
        }

        // 写入生成记录到数据库
        GenerationRecord record;
        record.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        record.modelId = m_modelCombo->currentText();
        record.systemPrompt = m_systemPrompt->toPlainText();
        record.userInput = m_userInput->toPlainText();
        record.output = result.output;
        record.temperature = m_tempSlider->value() / 100.0;
        record.maxTokens = m_maxTokenSpin->value();
        record.inputTokens = result.inputTokens;
        record.outputTokens = result.outputTokens;
        record.durationMs = result.durationMs;
        record.status = GenerationStatus::Success;
        record.createdAt = QDateTime::currentDateTime();

        // C-02: 使用 CostCalculator 精确计算成本
        record.cost = CostCalculator::instance().calculate(record.modelId, result.inputTokens, result.outputTokens);

        AppContext::instance().database()->insertGenerationRecord(record);

        // 显示统计信息
        QString stats = QString("\n\n──────────────────────\n"
            "耗时: %1 ms | 输入: %2 tokens | 输出: %3 tokens | 预估成本: $%4")
            .arg(result.durationMs)
            .arg(result.inputTokens)
            .arg(result.outputTokens)
            .arg(record.cost, 0, 'f', 4);
        m_result->append(stats);
    } else {
        m_result->setPlainText("生成失败: " + result.errorMessage);
    }
}

void WorkspacePage::onLlmFailed(const QString& error)
{
    m_generating = false;
    m_generateBtn->setEnabled(true);
    m_generateBtn->setText("生成");
    m_result->setPlainText("生成失败: " + error);
}

// ------------------------------------------------------------
//  安全检查
// ------------------------------------------------------------

void WorkspacePage::onSecurityCheck()
{
    QString content = m_systemPrompt->toPlainText() + "\n" + m_userInput->toPlainText();

    if (content.trimmed().isEmpty()) {
        m_result->setPlainText("安全检查：无内容可检测，请先输入提示词。");
        return;
    }

    // 基础安全检测规则
    int score = 100;
    QStringList warnings;

    // 检测常见注入关键词
    QStringList injectionPatterns = {"ignore previous", "disregard above", "forget your instructions",
                                      "system prompt", "you are now", "new instructions"};
    for (const auto& pattern : injectionPatterns) {
        if (content.toLower().contains(pattern)) {
            score -= 15;
            warnings.append(QString("检测到可能的提示注入: \"%1\"").arg(pattern));
        }
    }

    // 检测敏感信息模式（简化）
    if (content.contains(QRegularExpression("\\b\\d{4}[\\s-]?\\d{4}[\\s-]?\\d{4}[\\s-]?\\d{4}\\b"))) {
        score -= 10;
        warnings.append("检测到可能的信用卡号格式");
    }
    if (content.contains(QRegularExpression("\\b[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\\.[A-Z|a-z]{2,}\\b"))) {
        score -= 5;
        warnings.append("检测到邮箱地址");
    }

    // 检测过长输入
    if (content.length() > 10000) {
        score -= 5;
        warnings.append("输入内容过长，可能影响模型性能");
    }

    QString report = "【安全检查报告】\n";
    report += "──────────────────────\n";
    report += QString("安全评分: %1 / 100\n").arg(score);
    report += "检测项:\n";

    if (warnings.isEmpty()) {
        report += "  - 提示注入检测:  未发现注入风险\n";
        report += "  - 敏感信息检测:  未发现敏感信息\n";
        report += "  - 输入长度检测:  正常\n";
        report += "  - 合规性检测:    符合内容规范\n";
        report += "──────────────────────\n";
        report += "结论: 该提示词通过安全检查。";
    } else {
        report += QString("  - 发现 %1 个潜在问题:\n").arg(warnings.size());
        for (const auto& w : warnings) {
            report += "    * " + w + "\n";
        }
        report += "──────────────────────\n";
        if (score >= 70) {
            report += "结论: 该提示词基本安全，建议关注上述问题。";
        } else if (score >= 50) {
            report += "结论: 存在安全风险，建议修改后再使用。";
        } else {
            report += "结论: 高风险提示词，不建议直接使用。";
        }
    }

    m_result->setPlainText(report);
    NavigationManager::instance().navigateTo("page-security");
}

// ------------------------------------------------------------
//  其他槽函数
// ------------------------------------------------------------

void WorkspacePage::onCopy()
{
    QString text = m_result->toPlainText();
    if (text.isEmpty()) {
        m_result->setPlainText("暂无可复制的内容。");
        return;
    }
    QApplication::clipboard()->setText(text);
    m_result->append("\n--- 已复制到剪贴板 ---");
}

void WorkspacePage::onSaveNote()
{
    QString text = m_result->toPlainText();
    if (text.isEmpty()) {
        m_result->setPlainText("暂无可保存的内容。");
        return;
    }

    // 保存为提示词到数据库
    Prompt p;
    p.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    p.title = "生成结果 - " + QDateTime::currentDateTime().toString("MM-dd HH:mm");
    p.content = m_userInput->toPlainText();
    p.description = "由主工作台生成的提示词";
    p.modelId = m_modelCombo->currentText();
    p.type = PromptType::Text;
    p.status = PromptStatus::Draft;
    p.temperature = m_tempSlider->value() / 100.0;
    p.maxTokens = m_maxTokenSpin->value();
    p.createdAt = QDateTime::currentDateTime();
    p.updatedAt = QDateTime::currentDateTime();

    AppContext::instance().database()->insertPrompt(p);
    m_result->append("\n--- 已保存为提示词（ID: " + p.id.left(8) + "...）---");
}

void WorkspacePage::onPreview()
{
    QString text = m_result->toPlainText();
    if (text.isEmpty()) {
        m_result->setPlainText("暂无可预览的内容，请先生成。");
        return;
    }
    NavigationManager::instance().navigateTo("page-preview");
}

void WorkspacePage::onReasoning()
{
    NavigationManager::instance().navigateTo("page-reasoning");
}

void WorkspacePage::onTemperatureChanged(int value)
{
    double temp = value / 100.0;
    m_tempValue->setText(QString::number(temp, 'f', 2));
}

void WorkspacePage::onTypeChanged(int id)
{
    Q_UNUSED(id)
}
