// PlaygroundPage.cpp — 提示词测试场实现

#include "PlaygroundPage.h"
#include "core/AppContext.h"
#include "core/DatabaseManager.h"
#include "core/LLMClient.h"
#include "core/ConfigManager.h"
#include "core/BrandTokens.h"
#include "core/IconLoader.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QFrame>
#include <QPushButton>
#include <QComboBox>
#include <QSlider>
#include <QSpinBox>
#include <QTextEdit>
#include <QLineEdit>
#include <QScrollArea>
#include <QScrollBar>
#include <QLayout>
#include <QApplication>
#include <QClipboard>
#include <QDateTime>

// ============================================================
//  文件作用域：流式生成状态
// ============================================================

static QLabel*  s_streamingLabel   = nullptr;
static QString  s_accumulatedResponse;

// ============================================================
//  PlaygroundPage — 提示词测试场
// ============================================================

PlaygroundPage::PlaygroundPage(QWidget* parent)
    : BasePage("提示词测试场", parent)
    , m_modelCombo(nullptr)
    , m_tempSlider(nullptr)
    , m_tempValue(nullptr)
    , m_maxTokenSpin(nullptr)
    , m_systemPrompt(nullptr)
    , m_chatScroll(nullptr)
    , m_chatLayout(nullptr)
    , m_inputEdit(nullptr)
    , m_sendBtn(nullptr)
    , m_tokenStat(nullptr)
    , m_latencyStat(nullptr)
    , m_costStat(nullptr)
{
    buildUI();

    // Connect LLM signals (inline to avoid header changes)
    auto& llm = LLMClient::instance();

    connect(&llm, &LLMClient::generationStarted, this, [this]() {
        m_sendBtn->setText("取消");
        m_sendBtn->setObjectName("SecondaryButton");
        m_sendBtn->setIcon(IconLoader::load("x", 14, "#71717a"));
        s_accumulatedResponse.clear();
    });

    connect(&llm, &LLMClient::chunkReceived, this, [this](const QString& chunk) {
        s_accumulatedResponse += chunk;
        if (s_streamingLabel) {
            s_streamingLabel->setText(s_accumulatedResponse);
            QScrollBar* bar = m_chatScroll->verticalScrollBar();
            bar->setValue(bar->maximum());
        }
    });

    connect(&llm, &LLMClient::generationFinished, this, [this](const GenerationResult& result) {
        m_sendBtn->setText("发送");
        m_sendBtn->setObjectName("PrimaryButton");
        m_sendBtn->setIcon(IconLoader::load("send", 14, Brand::PrimaryFg));

        if (s_streamingLabel) {
            QString finalText;
            if (result.success && !result.output.isEmpty()) {
                finalText = result.output;
            } else if (!s_accumulatedResponse.isEmpty()) {
                finalText = s_accumulatedResponse;
            } else {
                finalText = QStringLiteral("(无输出)");
            }
            s_streamingLabel->setText(finalText);
            // Update history with final response
            if (!m_history.isEmpty() && m_history.last().startsWith("[AI 助手]")) {
                m_history.last() = QStringLiteral("[AI 助手] ") + finalText;
            }
            s_streamingLabel = nullptr;
        }

        const int totalTokens = result.inputTokens + result.outputTokens;
        const double latency = result.durationMs / 1000.0;
        const double cost = (result.inputTokens * 0.00001 + result.outputTokens * 0.00003);
        updateStats(totalTokens, latency, cost);

        s_accumulatedResponse.clear();
    });

    connect(&llm, &LLMClient::generationFailed, this, [this](const QString& error) {
        m_sendBtn->setText("发送");
        m_sendBtn->setObjectName("PrimaryButton");
        m_sendBtn->setIcon(IconLoader::load("send", 14, Brand::PrimaryFg));

        if (s_streamingLabel) {
            s_streamingLabel->setText(QStringLiteral("生成失败：%1").arg(error));
            s_streamingLabel = nullptr;
        }

        s_accumulatedResponse.clear();
    });

    connect(&llm, &LLMClient::generationCancelled, this, [this]() {
        m_sendBtn->setText("发送");
        m_sendBtn->setObjectName("PrimaryButton");
        m_sendBtn->setIcon(IconLoader::load("send", 14, Brand::PrimaryFg));

        if (s_streamingLabel) {
            if (!s_accumulatedResponse.isEmpty()) {
                s_streamingLabel->setText(s_accumulatedResponse + QStringLiteral("\n\n(已取消)"));
            } else {
                s_streamingLabel->setText(QStringLiteral("(已取消)"));
            }
            s_streamingLabel = nullptr;
        }

        s_accumulatedResponse.clear();
    });
}

void PlaygroundPage::buildUI()
{
    // ---- 顶部操作栏：返回 + 标题 + 清空 + 保存结果(Primary) ----
    auto* topBar = new QHBoxLayout;
    topBar->setSpacing(12);

    auto* backBtn  = createSecondaryButton("返回", "arrow-left");
    auto* titleLbl = new QLabel("提示词测试场");
    titleLbl->setObjectName("H1Label");
    auto* clearBtn = createSecondaryButton("清空", "refresh-cw");
    auto* saveBtn  = createPrimaryButton("保存结果", "save");

    topBar->addWidget(backBtn);
    topBar->addSpacing(4);
    topBar->addWidget(titleLbl);
    topBar->addStretch();
    topBar->addWidget(clearBtn);
    topBar->addWidget(saveBtn);
    contentLayout()->addLayout(topBar);

    connect(backBtn,  &QPushButton::clicked, this, &PlaygroundPage::onBack);
    connect(clearBtn, &QPushButton::clicked, this, &PlaygroundPage::onClear);
    connect(saveBtn,  &QPushButton::clicked, this, &PlaygroundPage::onSaveResult);

    // ---- 主区域：左配置(280) + 右对话(flex 1) ----
    auto* mainLayout = new QHBoxLayout;
    mainLayout->setSpacing(16);
    mainLayout->setContentsMargins(0, 0, 0, 0);

    auto* leftPanel = createLeftConfigPanel();
    leftPanel->setFixedWidth(280);
    mainLayout->addWidget(leftPanel);

    auto* rightPanel = createRightChatPanel();
    mainLayout->addWidget(rightPanel, 1);

    contentLayout()->addLayout(mainLayout, 1);
}

// ------------------------------------------------------------
//  左侧配置区
// ------------------------------------------------------------

QWidget* PlaygroundPage::createLeftConfigPanel()
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);

    auto* title = new QLabel("配置");
    title->setObjectName("SectionHeader");
    cardLayout->addWidget(title);

    // --- 模型选择 ---
    auto* modelLabel = new QLabel("模型选择");
    modelLabel->setObjectName("MutedLabel");
    cardLayout->addWidget(modelLabel);

    m_modelCombo = new QComboBox;

    // Load model from config
    auto providerCfg = ConfigManager::instance().providerConfig();
    if (!providerCfg.defaultModel.isEmpty()) {
        m_modelCombo->addItem(IconLoader::load("cpu", 14, Brand::Primary), providerCfg.defaultModel);
    }
    // Also check AppContext for current model
    QString currentModel = AppContext::instance().currentModelId();
    if (!currentModel.isEmpty() && m_modelCombo->findText(currentModel) == -1) {
        m_modelCombo->addItem(IconLoader::load("cpu", 14, Brand::Primary), currentModel);
    }
    // Fallback defaults if nothing configured
    if (m_modelCombo->count() == 0) {
        m_modelCombo->addItem(IconLoader::load("cpu", 14, Brand::Primary), "gpt-4");
        m_modelCombo->addItem(IconLoader::load("cpu", 14, Brand::Primary), "gpt-3.5-turbo");
        m_modelCombo->addItem(IconLoader::load("cpu", 14, Brand::Primary), "claude-3-5-sonnet");
    }
    cardLayout->addWidget(m_modelCombo);

    // --- 温度滑块 ---
    auto* tempHeader = new QHBoxLayout;
    auto* tempLabel = new QLabel("温度 (Temperature)");
    tempLabel->setObjectName("MutedLabel");
    m_tempValue = new QLabel("0.70");
    m_tempValue->setObjectName("MonoLabel");
    tempHeader->addWidget(tempLabel);
    tempHeader->addStretch();
    tempHeader->addWidget(m_tempValue);
    cardLayout->addLayout(tempHeader);

    m_tempSlider = new QSlider(Qt::Horizontal);
    m_tempSlider->setRange(0, 100);
    // Initialize from config
    auto modelParams = ConfigManager::instance().modelParams();
    m_tempSlider->setValue(static_cast<int>(modelParams.temperature * 100));
    m_tempValue->setText(QString::number(modelParams.temperature, 'f', 2));
    cardLayout->addWidget(m_tempSlider);
    connect(m_tempSlider, &QSlider::valueChanged, this, &PlaygroundPage::onTemperatureChanged);

    auto* tempHint = new QLabel("0.0 刻板  ——  1.0 创意");
    tempHint->setStyleSheet("color: #52525b; font-size: 10px;");
    cardLayout->addWidget(tempHint);

    // --- Max Token ---
    auto* tokenLabel = new QLabel("Max Token");
    tokenLabel->setObjectName("MutedLabel");
    cardLayout->addWidget(tokenLabel);

    m_maxTokenSpin = new QSpinBox;
    m_maxTokenSpin->setRange(1, 32768);
    m_maxTokenSpin->setValue(modelParams.maxTokens);
    m_maxTokenSpin->setSingleStep(256);
    cardLayout->addWidget(m_maxTokenSpin);

    // --- 系统提示词（小） ---
    auto* sysLabel = new QLabel("系统提示词");
    sysLabel->setObjectName("MutedLabel");
    cardLayout->addWidget(sysLabel);

    m_systemPrompt = new QTextEdit;
    m_systemPrompt->setPlaceholderText("定义 AI 的角色与行为约束...");
    m_systemPrompt->setMaximumHeight(160);

    // Load current prompt content as system prompt if available
    QString promptId = AppContext::instance().currentPromptId();
    if (!promptId.isEmpty()) {
        Prompt p = DatabaseManager::instance().getPrompt(promptId);
        if (!p.id.isEmpty() && !p.content.isEmpty()) {
            m_systemPrompt->setPlainText(p.content);
        }
    }

    cardLayout->addWidget(m_systemPrompt);

    cardLayout->addStretch();
    return card;
}

// ------------------------------------------------------------
//  右侧对话区
// ------------------------------------------------------------

QWidget* PlaygroundPage::createRightChatPanel()
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);

    // 标题行
    auto* titleRow = new QHBoxLayout;
    auto* title = new QLabel("对话");
    title->setObjectName("SectionHeader");
    auto* hint = new QLabel("多轮对话测试，支持上下文连续");
    hint->setObjectName("MutedLabel");
    titleRow->addWidget(title);
    titleRow->addStretch();
    titleRow->addWidget(hint);
    cardLayout->addLayout(titleRow);

    // 对话历史区
    m_chatScroll = new QScrollArea;
    m_chatScroll->setWidgetResizable(true);
    m_chatScroll->setObjectName("ChatScroll");
    m_chatScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto* chatContainer = new QWidget;
    m_chatLayout = new QVBoxLayout(chatContainer);
    m_chatLayout->setContentsMargins(0, 0, 0, 0);
    m_chatLayout->setSpacing(12);
    m_chatLayout->addStretch();
    m_chatScroll->setWidget(chatContainer);
    cardLayout->addWidget(m_chatScroll, 1);

    // 底部输入区
    auto* inputRow = new QHBoxLayout;
    inputRow->setSpacing(10);
    m_inputEdit = new QLineEdit;
    m_inputEdit->setPlaceholderText("输入消息，按 Enter 发送...");
    m_inputEdit->setMinimumHeight(38);
    inputRow->addWidget(m_inputEdit, 1);
    m_sendBtn = createPrimaryButton("发送", "send");
    m_sendBtn->setMinimumHeight(38);
    inputRow->addWidget(m_sendBtn);
    cardLayout->addLayout(inputRow);

    connect(m_sendBtn,   &QPushButton::clicked, this, &PlaygroundPage::onSend);
    connect(m_inputEdit, &QLineEdit::returnPressed, this, &PlaygroundPage::onSend);

    // 统计行：Token 用量 / 响应时间 / 费用
    auto* statsRow = new QHBoxLayout;
    statsRow->setSpacing(16);
    m_tokenStat   = new QLabel("Token 用量: 0");
    m_latencyStat = new QLabel("响应时间: 0.00s");
    m_costStat    = new QLabel("费用: $0.0000");
    m_tokenStat->setObjectName("MutedLabel");
    m_latencyStat->setObjectName("MutedLabel");
    m_costStat->setObjectName("MonoLabel");
    statsRow->addWidget(m_tokenStat);
    statsRow->addStretch();
    statsRow->addWidget(m_latencyStat);
    statsRow->addStretch();
    statsRow->addWidget(m_costStat);
    cardLayout->addLayout(statsRow);

    // 初始欢迎消息
    addMessageBubble("你好！我是提示词测试助手。请在下方输入你的问题，开始多轮对话测试。", false);
    updateStats(0, 0.0, 0.0);

    return card;
}

// ------------------------------------------------------------
//  对话气泡
// ------------------------------------------------------------

void PlaygroundPage::addMessageBubble(const QString& text, bool isUser)
{
    m_history.append((isUser ? QStringLiteral("[用户] ") : QStringLiteral("[AI 助手] ")) + text);

    auto* bubble = new QFrame;
    bubble->setObjectName(isUser ? "UserBubble" : "AiBubble");
    if (isUser) {
        bubble->setStyleSheet(
            "QFrame#UserBubble { background-color: #312e81; border-radius: 10px; }"
            "QLabel { color: #e0e7ff; }");
    } else {
        bubble->setStyleSheet(
            "QFrame#AiBubble { background-color: #1a1a26; border-radius: 10px; }"
            "QLabel { color: #e4e4e7; }");
    }
    bubble->setMaximumWidth(560);

    auto* bubbleLayout = new QHBoxLayout(bubble);
    bubbleLayout->setContentsMargins(14, 10, 14, 10);
    bubbleLayout->setSpacing(10);

    auto* iconLbl = new QLabel;
    iconLbl->setPixmap(IconLoader::load(isUser ? "user" : "sparkles", 16,
                                        isUser ? QStringLiteral("#a5b4fc") : Brand::Primary)
                           .pixmap(16, 16));
    bubbleLayout->addWidget(iconLbl, 0, Qt::AlignTop);

    auto* contentBox = new QVBoxLayout;
    contentBox->setSpacing(2);
    auto* roleLbl = new QLabel(isUser ? QStringLiteral("用户") : QStringLiteral("AI 助手"));
    roleLbl->setStyleSheet("color: #71717a; font-size: 11px;");
    auto* msgLbl = new QLabel(text);
    msgLbl->setWordWrap(true);
    msgLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
    contentBox->addWidget(roleLbl);
    contentBox->addWidget(msgLbl);
    bubbleLayout->addLayout(contentBox, 1);

    // Store AI message label for streaming updates
    if (!isUser) {
        s_streamingLabel = msgLbl;
    }

    // 对齐：用户靠右，AI 靠左
    auto* rowLayout = new QHBoxLayout;
    rowLayout->setContentsMargins(0, 0, 0, 0);
    if (isUser) {
        rowLayout->addStretch(1);
        rowLayout->addWidget(bubble, 0, Qt::AlignRight);
    } else {
        rowLayout->addWidget(bubble, 0, Qt::AlignLeft);
        rowLayout->addStretch(1);
    }

    // 插入到尾部 stretch 之前
    const int idx = m_chatLayout->count() - 1; // 末尾 stretch 的索引
    m_chatLayout->insertLayout(qMax(idx, 0), rowLayout);

    // 滚动到底部
    QMetaObject::invokeMethod(this, [this]() {
        QScrollBar* bar = m_chatScroll->verticalScrollBar();
        bar->setValue(bar->maximum());
    }, Qt::QueuedConnection);
}

void PlaygroundPage::updateStats(int tokens, double latencySec, double cost)
{
    m_tokenStat->setText(QString("Token 用量: %1").arg(tokens));
    m_latencyStat->setText(QString("响应时间: %1s").arg(latencySec, 0, 'f', 2));
    m_costStat->setText(QString("费用: $%1").arg(cost, 0, 'f', 4));
}

// ------------------------------------------------------------
//  槽函数
// ------------------------------------------------------------

void PlaygroundPage::onBack()
{
    navigateTo("page-workspace");
}

void PlaygroundPage::onTemperatureChanged(int value)
{
    double temp = value / 100.0;
    m_tempValue->setText(QString::number(temp, 'f', 2));
}

void PlaygroundPage::onSend()
{
    // If currently generating, cancel instead
    if (LLMClient::instance().isGenerating()) {
        LLMClient::instance().cancel();
        return;
    }

    const QString text = m_inputEdit->text().trimmed();
    if (text.isEmpty()) return;

    // Check if LLM is configured
    if (!LLMClient::instance().isConfigured()) {
        addMessageBubble(QStringLiteral("LLM 未配置。请在设置页面配置 API Key 和 Base URL 后再使用测试场。"), false);
        return;
    }

    // Add user message
    addMessageBubble(text, true);
    m_inputEdit->clear();

    // Create AI bubble for streaming response
    s_accumulatedResponse.clear();
    addMessageBubble(QStringLiteral("生成中..."), false);

    // Build generation request
    GenerationRequest req;

    // Model: use configured default, or combo text
    auto providerCfg = ConfigManager::instance().providerConfig();
    req.model = providerCfg.defaultModel.isEmpty()
                    ? m_modelCombo->currentText()
                    : providerCfg.defaultModel;

    // System prompt
    const QString sysText = m_systemPrompt->toPlainText().trimmed();
    if (!sysText.isEmpty()) {
        ChatMessage sysMsg;
        sysMsg.role = "system";
        sysMsg.content = sysText;
        req.messages.append(sysMsg);
    }

    // User message
    ChatMessage userMsg;
    userMsg.role = "user";
    userMsg.content = text;
    req.messages.append(userMsg);

    // Parameters
    req.temperature = m_tempSlider->value() / 100.0;
    req.maxTokens = m_maxTokenSpin->value();
    req.stream = true;

    // Start async generation
    LLMClient::instance().generateAsync(req);
}

void PlaygroundPage::onClear()
{
    // 移除所有消息行（保留尾部 stretch）
    while (m_chatLayout->count() > 1) {
        QLayoutItem* item = m_chatLayout->takeAt(0);
        if (auto* l = item->layout()) {
            for (int i = l->count() - 1; i >= 0; --i) {
                QLayoutItem* child = l->takeAt(i);
                if (child->widget()) child->widget()->deleteLater();
                delete child;
            }
        }
        delete item;
    }
    m_history.clear();
    s_streamingLabel = nullptr;
    s_accumulatedResponse.clear();
    updateStats(0, 0.0, 0.0);
}

void PlaygroundPage::onSaveResult()
{
    if (m_history.isEmpty()) {
        m_inputEdit->setPlaceholderText("当前对话为空，无结果可保存。");
        return;
    }
    const QString exportText = QString(
        "【提示词测试场 · 对话记录】\n导出时间：%1\n模型：%2\n温度：%3\n──────────────────────\n\n%4")
        .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss"))
        .arg(m_modelCombo->currentText())
        .arg(m_tempValue->text())
        .arg(m_history.join("\n\n"));
    QApplication::clipboard()->setText(exportText);
    m_inputEdit->setPlaceholderText("对话结果已复制到剪贴板，可粘贴保存。");
}
