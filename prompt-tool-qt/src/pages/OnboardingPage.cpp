// OnboardingPage.cpp — 首次启动引导向导 (4 步)

#include "OnboardingPage.h"
#include "core/BrandTokens.h"
#include "core/ConfigManager.h"
#include "core/LLMClient.h"
#include "core/NavigationManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QFrame>
#include <QApplication>
#include <QScreen>
#include <QGuiApplication>
#include <QRegularExpression>

// ============================================================
//  Constructor
// ============================================================

OnboardingPage::OnboardingPage(QWidget* parent)
    : QWidget(parent)
{
    setWindowTitle("欢迎使用 PromptGen Tool");
    setFixedSize(660, 580);
    buildUI();
}

// ============================================================
//  Stylesheet
// ============================================================

static QString onboardingQss()
{
    return QStringLiteral(
        "QWidget#OnboardingRoot { background-color: %1; }"
        "QLabel { color: %2; font-family: %3; }"
        "QLabel#StepLabel { color: %4; font-size: 13px; }"
        "QLabel#AppTitle { color: %2; font-size: 30px; font-weight: bold; }"
        "QLabel#AppDesc { color: %4; font-size: 15px; }"
        "QLabel#SectionTitle { color: %2; font-size: 20px; font-weight: bold; }"
        "QLabel#SectionDesc { color: %4; font-size: 14px; }"
        "QLabel#FieldLabel { color: %5; font-size: 13px; font-weight: bold; }"
        "QLabel#TestResult { font-size: 13px; }"
        "QLabel#SuccessIcon { font-size: 56px; }"
        "QLabel#SuccessTitle { color: %2; font-size: 26px; font-weight: bold; }"
        "QLabel#SuccessDesc { color: %4; font-size: 15px; }"
        "QLabel#HintLabel { color: %4; font-size: 12px; }"
        "QProgressBar {"
        "  background-color: %6;"
        "  border: none;"
        "  border-radius: 3px;"
        "  max-height: 6px;"
        "  text-align: center;"
        "  color: transparent;"
        "}"
        "QProgressBar::chunk {"
        "  background-color: %7;"
        "  border-radius: 3px;"
        "}"
        "QComboBox {"
        "  background-color: %8;"
        "  border: 1px solid %6;"
        "  border-radius: 8px;"
        "  padding: 10px 14px;"
        "  color: %2;"
        "  font-size: 14px;"
        "  min-width: 280px;"
        "}"
        "QComboBox:hover { border-color: %7; }"
        "QComboBox::drop-down { border: none; width: 30px; }"
        "QComboBox QAbstractItemView {"
        "  background-color: %9;"
        "  border: 1px solid %6;"
        "  border-radius: 8px;"
        "  selection-background-color: %7;"
        "  selection-color: %10;"
        "  color: %2;"
        "  padding: 4px;"
        "  outline: none;"
        "}"
        "QLineEdit {"
        "  background-color: %8;"
        "  border: 1px solid %6;"
        "  border-radius: 8px;"
        "  padding: 10px 14px;"
        "  color: %2;"
        "  font-size: 14px;"
        "  selection-background-color: %7;"
        "}"
        "QLineEdit:focus { border-color: %7; }"
        "QPushButton#PrimaryBtn {"
        "  background-color: %7;"
        "  color: %10;"
        "  border: none;"
        "  border-radius: 8px;"
        "  padding: 11px 28px;"
        "  font-size: 14px;"
        "  font-weight: bold;"
        "}"
        "QPushButton#PrimaryBtn:hover { background-color: %11; }"
        "QPushButton#PrimaryBtn:pressed { background-color: %12; }"
        "QPushButton#PrimaryBtn:disabled {"
        "  background-color: %6;"
        "  color: %4;"
        "}"
        "QPushButton#SecondaryBtn {"
        "  background-color: transparent;"
        "  color: %5;"
        "  border: 1px solid %6;"
        "  border-radius: 8px;"
        "  padding: 11px 28px;"
        "  font-size: 14px;"
        "}"
        "QPushButton#SecondaryBtn:hover {"
        "  border-color: %7;"
        "  color: %2;"
        "}"
        "QPushButton#SecondaryBtn:disabled { color: %6; }"
        "QPushButton#SkipBtn {"
        "  background-color: transparent;"
        "  color: %4;"
        "  border: none;"
        "  font-size: 13px;"
        "  padding: 6px 12px;"
        "}"
        "QPushButton#SkipBtn:hover { color: %2; }"
        "QPushButton#TestBtn {"
        "  background-color: %9;"
        "  color: %2;"
        "  border: 1px solid %6;"
        "  border-radius: 8px;"
        "  padding: 9px 18px;"
        "  font-size: 13px;"
        "}"
        "QPushButton#TestBtn:hover { border-color: %7; }"
        "QPushButton#TestBtn:disabled { color: %4; }"
    )
    .arg(Brand::Background)        // 1
    .arg(Brand::Foreground)        // 2
    .arg(Brand::FontSans)          // 3
    .arg(Brand::MutedForeground)   // 4
    .arg("#a1a1aa")                // 5  (field label color)
    .arg(Brand::Border)            // 6
    .arg(Brand::Primary)           // 7
    .arg(Brand::Card)              // 8
    .arg(Brand::Popover)           // 9
    .arg(Brand::PrimaryFg)         // 10
    .arg(Brand::PrimaryLight)      // 11
    .arg(Brand::PrimaryDark);      // 12
}

// ============================================================
//  Provider descriptions
// ============================================================

static QString providerDescription(const QString& key)
{
    if (key == "openai")    return QStringLiteral("使用 GPT-4o / GPT-4 / GPT-3.5 等模型，兼容 OpenAI API 格式。需要 OpenAI API Key。");
    if (key == "anthropic") return QStringLiteral("使用 Claude 3.5 / Claude 3 系列模型，擅长长文本和复杂推理。需要 Anthropic API Key。");
    if (key == "google")    return QStringLiteral("使用 Gemini 1.5 / Gemini 2.0 系列模型，支持多模态输入。需要 Google AI API Key。");
    return QStringLiteral("自定义 API 端点，兼容任何 OpenAI 格式的服务（如 Azure OpenAI、本地 Ollama 等）。");
}

// ============================================================
//  buildUI
// ============================================================

void OnboardingPage::buildUI()
{
    setObjectName("OnboardingRoot");
    setStyleSheet(onboardingQss());

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ---- Top bar: step indicator + skip ----
    auto* topBarLayout = new QHBoxLayout;
    topBarLayout->setContentsMargins(32, 24, 32, 0);
    topBarLayout->setSpacing(16);

    m_stepLabel = new QLabel("步骤 1 / 4");
    m_stepLabel->setObjectName("StepLabel");
    topBarLayout->addWidget(m_stepLabel);

    m_progress = new QProgressBar;
    m_progress->setRange(0, TOTAL_STEPS);
    m_progress->setTextVisible(false);
    m_progress->setFixedHeight(6);
    topBarLayout->addWidget(m_progress, 1);

    auto* skipBtn = new QPushButton("跳过");
    skipBtn->setObjectName("SkipBtn");
    skipBtn->setCursor(Qt::PointingHandCursor);
    connect(skipBtn, &QPushButton::clicked, this, &OnboardingPage::onSkip);
    topBarLayout->addWidget(skipBtn);

    root->addLayout(topBarLayout);

    // ---- Stack ----
    m_stack = new QStackedWidget;
    root->addWidget(m_stack, 1);

    // Step 1: Welcome
    {
        auto* page = new QWidget;
        page->setObjectName("OnboardingRoot");
        auto* layout = new QVBoxLayout(page);
        layout->setAlignment(Qt::AlignCenter);
        layout->setSpacing(16);

        auto* iconLabel = new QLabel("◆");
        iconLabel->setObjectName("SuccessIcon");
        iconLabel->setAlignment(Qt::AlignCenter);
        iconLabel->setStyleSheet(QString("color: %1; font-size: 64px;").arg(Brand::Primary));
        layout->addWidget(iconLabel);

        layout->addSpacing(8);

        auto* titleLabel = new QLabel("PromptGen Tool");
        titleLabel->setObjectName("AppTitle");
        titleLabel->setAlignment(Qt::AlignCenter);
        layout->addWidget(titleLabel);

        auto* descLabel = new QLabel(
            QStringLiteral("专业的提示词生成与管理工具\n\n"
                           "通过模板化、变量注入、安全检查和版本管理，\n"
                           "帮助您高效创建高质量的 AI 提示词。"));
        descLabel->setObjectName("AppDesc");
        descLabel->setAlignment(Qt::AlignCenter);
        layout->addWidget(descLabel);

        layout->addStretch();
        m_stack->addWidget(page);
    }

    // Step 2: Choose Provider
    {
        auto* page = new QWidget;
        page->setObjectName("OnboardingRoot");
        auto* layout = new QVBoxLayout(page);
        layout->setContentsMargins(48, 40, 48, 40);
        layout->setSpacing(20);

        auto* titleLabel = new QLabel("选择 LLM 提供商");
        titleLabel->setObjectName("SectionTitle");
        layout->addWidget(titleLabel);

        auto* descLabel = new QLabel("选择您要使用的 AI 模型提供商。您可以稍后在设置中更改。");
        descLabel->setObjectName("SectionDesc");
        descLabel->setWordWrap(true);
        layout->addWidget(descLabel);

        layout->addSpacing(8);

        auto* fieldLabel = new QLabel("提供商");
        fieldLabel->setObjectName("FieldLabel");
        layout->addWidget(fieldLabel);

        m_providerCombo = new QComboBox;
        const auto keys = ConfigManager::providerKeys();
        for (const auto& key : keys) {
            m_providerCombo->addItem(ConfigManager::providerDisplayName(key), key);
        }
        // Pre-select the currently configured provider if any
        QString currentProvider = ConfigManager::instance().providerConfig().provider;
        if (!currentProvider.isEmpty()) {
            int idx = m_providerCombo->findData(currentProvider);
            if (idx >= 0) m_providerCombo->setCurrentIndex(idx);
        }
        m_providerCombo->setCursor(Qt::PointingHandCursor);
        connect(m_providerCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, &OnboardingPage::onProviderChanged);
        layout->addWidget(m_providerCombo);

        layout->addSpacing(8);

        m_providerDescLabel = new QLabel;
        m_providerDescLabel->setObjectName("SectionDesc");
        m_providerDescLabel->setWordWrap(true);
        m_providerDescLabel->setMinimumHeight(60);
        layout->addWidget(m_providerDescLabel);

        // Trigger initial description
        onProviderChanged(m_providerCombo->currentIndex());

        layout->addStretch();
        m_stack->addWidget(page);
    }

    // Step 3: Enter API Key
    {
        auto* page = new QWidget;
        page->setObjectName("OnboardingRoot");
        auto* layout = new QVBoxLayout(page);
        layout->setContentsMargins(48, 40, 48, 40);
        layout->setSpacing(16);

        auto* titleLabel = new QLabel("配置 API 连接");
        titleLabel->setObjectName("SectionTitle");
        layout->addWidget(titleLabel);

        auto* descLabel = new QLabel("输入您的 API Key 和端点地址。您的密钥将安全地存储在本地。");
        descLabel->setObjectName("SectionDesc");
        descLabel->setWordWrap(true);
        layout->addWidget(descLabel);

        layout->addSpacing(8);

        auto* keyLabel = new QLabel("API Key");
        keyLabel->setObjectName("FieldLabel");
        layout->addWidget(keyLabel);

        m_apiKeyEdit = new QLineEdit;
        m_apiKeyEdit->setEchoMode(QLineEdit::Password);
        m_apiKeyEdit->setPlaceholderText("sk-...");
        // Pre-fill if already configured
        QString existingKey = ConfigManager::instance().providerConfig().apiKey;
        if (!existingKey.isEmpty()) m_apiKeyEdit->setText(existingKey);
        layout->addWidget(m_apiKeyEdit);

        layout->addSpacing(8);

        auto* urlLabel = new QLabel("Base URL");
        urlLabel->setObjectName("FieldLabel");
        layout->addWidget(urlLabel);

        m_baseUrlEdit = new QLineEdit;
        m_baseUrlEdit->setPlaceholderText("https://api.openai.com/v1");
        // Pre-fill with default for current provider
        QString providerKey = m_providerCombo ? m_providerCombo->currentData().toString() : "openai";
        QString existingUrl = ConfigManager::instance().providerConfig().baseUrl;
        if (!existingUrl.isEmpty()) m_baseUrlEdit->setText(existingUrl);
        else m_baseUrlEdit->setText(ConfigManager::defaultBaseUrl(providerKey));
        layout->addWidget(m_baseUrlEdit);

        layout->addSpacing(4);

        auto* testRow = new QHBoxLayout;
        testRow->setSpacing(12);
        m_testBtn = new QPushButton("测试连接");
        m_testBtn->setObjectName("TestBtn");
        m_testBtn->setCursor(Qt::PointingHandCursor);
        connect(m_testBtn, &QPushButton::clicked, this, &OnboardingPage::onTestConnection);
        testRow->addWidget(m_testBtn);

        m_testResultLabel = new QLabel;
        m_testResultLabel->setObjectName("TestResult");
        testRow->addWidget(m_testResultLabel);
        testRow->addStretch();

        layout->addLayout(testRow);

        auto* hintLabel = new QLabel("提示: 您可以跳过此步骤，稍后在设置中配置。");
        hintLabel->setObjectName("HintLabel");
        layout->addWidget(hintLabel);

        layout->addStretch();
        m_stack->addWidget(page);
    }

    // Step 4: Complete
    {
        auto* page = new QWidget;
        page->setObjectName("OnboardingRoot");
        auto* layout = new QVBoxLayout(page);
        layout->setAlignment(Qt::AlignCenter);
        layout->setSpacing(16);

        auto* checkLabel = new QLabel("✓");
        checkLabel->setObjectName("SuccessIcon");
        checkLabel->setAlignment(Qt::AlignCenter);
        checkLabel->setStyleSheet(QString("color: %1; font-size: 72px; font-weight: bold;").arg(Brand::Success.name()));
        layout->addWidget(checkLabel);

        layout->addSpacing(8);

        auto* titleLabel = new QLabel("配置完成!");
        titleLabel->setObjectName("SuccessTitle");
        titleLabel->setAlignment(Qt::AlignCenter);
        layout->addWidget(titleLabel);

        auto* descLabel = new QLabel(
            QStringLiteral("您已成功完成初始配置。\n现在可以开始创建和管理提示词了。"));
        descLabel->setObjectName("SuccessDesc");
        descLabel->setAlignment(Qt::AlignCenter);
        layout->addWidget(descLabel);

        layout->addStretch();
        m_stack->addWidget(page);
    }

    // ---- Bottom bar ----
    auto* bottomBar = new QHBoxLayout;
    bottomBar->setContentsMargins(32, 0, 32, 24);
    bottomBar->setSpacing(12);

    m_prevBtn = new QPushButton("上一步");
    m_prevBtn->setObjectName("SecondaryBtn");
    m_prevBtn->setCursor(Qt::PointingHandCursor);
    m_prevBtn->setVisible(false);
    connect(m_prevBtn, &QPushButton::clicked, this, &OnboardingPage::onPrevious);
    bottomBar->addWidget(m_prevBtn);

    bottomBar->addStretch();

    m_nextBtn = new QPushButton("开始配置");
    m_nextBtn->setObjectName("PrimaryBtn");
    m_nextBtn->setCursor(Qt::PointingHandCursor);
    connect(m_nextBtn, &QPushButton::clicked, this, &OnboardingPage::onNext);
    bottomBar->addWidget(m_nextBtn);

    root->addLayout(bottomBar);

    // Initialize
    setStep(0);
}

// ============================================================
//  Step management
// ============================================================

void OnboardingPage::setStep(int step)
{
    if (step < 0 || step >= TOTAL_STEPS)
        return;

    m_currentStep = step;
    m_stack->setCurrentIndex(step);
    updateStepIndicator();

    // Previous button visibility
    m_prevBtn->setVisible(step > 0);

    // Next button text
    if (step == 0) {
        m_nextBtn->setText("开始配置");
    } else if (step == TOTAL_STEPS - 1) {
        m_nextBtn->setText("进入应用");
    } else {
        m_nextBtn->setText("下一步");
    }
}

void OnboardingPage::updateStepIndicator()
{
    m_stepLabel->setText(QString("步骤 %1 / %2").arg(m_currentStep + 1).arg(TOTAL_STEPS));
    m_progress->setValue(m_currentStep + 1);
}

// ============================================================
//  Navigation slots
// ============================================================

void OnboardingPage::onNext()
{
    if (m_currentStep >= TOTAL_STEPS - 1) {
        onFinish();
        return;
    }
    setStep(m_currentStep + 1);
}

void OnboardingPage::onPrevious()
{
    if (m_currentStep > 0) {
        setStep(m_currentStep - 1);
    }
}

void OnboardingPage::onSkip()
{
    ConfigManager::instance().setFirstRun(false);
    ConfigManager::instance().save();
    NavigationManager::instance().navigateTo("page-dashboard");
    emit skipped();
}

void OnboardingPage::onFinish()
{
    // Gather config from the wizard controls
    LlmProviderConfig cfg;
    if (m_providerCombo) {
        cfg.provider = m_providerCombo->currentData().toString();
    } else {
        cfg.provider = "openai";
    }
    if (m_apiKeyEdit) {
        cfg.apiKey = m_apiKeyEdit->text().trimmed();
    }
    if (m_baseUrlEdit) {
        cfg.baseUrl = m_baseUrlEdit->text().trimmed();
    }
    if (cfg.baseUrl.isEmpty()) {
        cfg.baseUrl = ConfigManager::defaultBaseUrl(cfg.provider);
    }
    cfg.defaultModel = ConfigManager::instance().providerConfig().defaultModel;
    if (cfg.defaultModel.isEmpty()) {
        cfg.defaultModel = "gpt-4o";
    }

    // Persist
    ConfigManager::instance().setProviderConfig(cfg);
    ConfigManager::instance().save();

    // Apply to LLMClient runtime
    LLMClient::instance().setProvider(cfg.provider);
    LLMClient::instance().setApiKey(cfg.apiKey);
    LLMClient::instance().setBaseUrl(cfg.baseUrl);

    // Mark first run as complete
    ConfigManager::instance().setFirstRun(false);
    ConfigManager::instance().save();

    NavigationManager::instance().navigateTo("page-dashboard");
    emit completed();
}

// ============================================================
//  Provider changed
// ============================================================

void OnboardingPage::onProviderChanged(int index)
{
    if (!m_providerCombo || index < 0)
        return;

    QString key = m_providerCombo->itemData(index).toString();

    // Update description
    m_providerDescLabel->setText(providerDescription(key));

    // Auto-update Base URL (only if the user hasn't manually changed it or it's empty)
    if (m_baseUrlEdit) {
        QString currentUrl = m_baseUrlEdit->text().trimmed();
        // If empty or matches a known default, update it
        bool isDefaultUrl = currentUrl.isEmpty();
        const auto keys = ConfigManager::providerKeys();
        for (const auto& k : keys) {
            if (currentUrl == ConfigManager::defaultBaseUrl(k)) {
                isDefaultUrl = true;
                break;
            }
        }
        if (isDefaultUrl) {
            m_baseUrlEdit->setText(ConfigManager::defaultBaseUrl(key));
        }
    }

    // Reset connection test state when provider changes
    m_connectionTested = false;
    if (m_testResultLabel) {
        m_testResultLabel->clear();
    }
}

// ============================================================
//  Test connection
// ============================================================

void OnboardingPage::onTestConnection()
{
    if (!m_apiKeyEdit || !m_baseUrlEdit)
        return;

    QString apiKey = m_apiKeyEdit->text().trimmed();
    QString baseUrl = m_baseUrlEdit->text().trimmed();
    QString provider = m_providerCombo ? m_providerCombo->currentData().toString() : "openai";

    if (apiKey.isEmpty()) {
        m_testResultLabel->setText("⚠ 请先输入 API Key");
        m_testResultLabel->setStyleSheet(QString("color: %1;").arg(Brand::Warning.name()));
        return;
    }
    if (baseUrl.isEmpty()) {
        m_testResultLabel->setText("⚠ 请先输入 Base URL");
        m_testResultLabel->setStyleSheet(QString("color: %1;").arg(Brand::Warning.name()));
        return;
    }

    // Set temporary config on LLMClient
    LLMClient::instance().setProvider(provider);
    LLMClient::instance().setApiKey(apiKey);
    LLMClient::instance().setBaseUrl(baseUrl);

    m_testBtn->setEnabled(false);
    m_testResultLabel->setText("正在测试连接...");
    m_testResultLabel->setStyleSheet(QString("color: %1;").arg(Brand::MutedForeground));

    LLMClient::instance().testConnection([this](bool success, const QString& message) {
        m_testBtn->setEnabled(true);
        if (success) {
            m_connectionTested = true;
            m_testResultLabel->setText("✓ 连接成功");
            m_testResultLabel->setStyleSheet(QString("color: %1;").arg(Brand::Success.name()));
        } else {
            m_connectionTested = false;
            QString displayMsg = message.isEmpty() ? "连接失败" : message;
            m_testResultLabel->setText("✗ " + displayMsg);
            m_testResultLabel->setStyleSheet(QString("color: %1;").arg(Brand::Error.name()));
        }
    });
}
