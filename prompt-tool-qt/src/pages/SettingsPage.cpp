// SettingsPage.cpp - 设置页面实现
// 左侧分类导航 + 右侧 QStackedWidget 分类面板切换
// 接入 ConfigManager 实现配置持久化 + API Key 加密存储

#include "SettingsPage.h"
#include "core/AppContext.h"
#include "core/ConfigManager.h"
#include "core/LLMClient.h"
#include "core/AutoSaveManager.h"
#include "core/Logger.h"
#include "widgets/UpdateDialog.h"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QFrame>
#include <QFont>
#include <QHeaderView>
#include <QTableWidgetItem>
#include <QMessageBox>
#include <QScrollArea>
#include <QApplication>
#include <QFileInfo>
#include <QStandardPaths>

SettingsPage::SettingsPage(QWidget* parent)
    : BasePage("设置", parent)
{
    buildUI();
    loadConfig();
}

void SettingsPage::buildUI()
{
    auto* mainLayout = new QHBoxLayout;
    mainLayout->setSpacing(16);
    contentLayout()->addLayout(mainLayout);

    // ---- 左侧设置导航 ----
    auto* navFrame = new QFrame;
    navFrame->setObjectName("Card");
    navFrame->setFixedWidth(200);
    auto* navLayout = new QVBoxLayout(navFrame);
    navLayout->setContentsMargins(12, 16, 12, 16);
    navLayout->setSpacing(8);

    auto* navTitle = new QLabel("设置导航");
    navTitle->setObjectName("SectionHeader");
    navLayout->addWidget(navTitle);

    m_navList = new QListWidget;
    m_navList->setObjectName("SettingsNav");
    QStringList categories = {"通用设置", "LLM 配置", "安全设置", "界面设置", "快捷键", "关于"};
    for (const auto& cat : categories) {
        m_navList->addItem(cat);
    }
    navLayout->addWidget(m_navList, 1);

    mainLayout->addWidget(navFrame);

    // ---- 右侧内容堆栈（分类面板切换） ----
    m_contentStack = new QStackedWidget;
    mainLayout->addWidget(m_contentStack, 1);

    // 面板 0：通用设置
    {
        auto* panel = new QWidget;
        auto* layout = new QVBoxLayout(panel);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(16);
        layout->addLayout(createHeaderRow("应用启动、更新与数据保存的通用选项"));
        buildGeneralPanel(layout);
        layout->addStretch();
        m_contentStack->addWidget(wrapInScroll(panel));
    }

    // 面板 1：LLM 配置（默认）
    {
        auto* panel = new QWidget;
        auto* layout = new QVBoxLayout(panel);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(16);
        layout->addLayout(createHeaderRow("管理应用配置、LLM 接入参数与高级选项"));
        buildLlmPanel(layout);
        layout->addStretch();
        buildActionBar(layout);
        m_contentStack->addWidget(wrapInScroll(panel));
    }

    // 面板 2：安全设置
    {
        auto* panel = new QWidget;
        auto* layout = new QVBoxLayout(panel);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(16);
        layout->addLayout(createHeaderRow("API Key 加密存储与访问安全选项"));
        buildSecurityPanel(layout);
        layout->addStretch();
        m_contentStack->addWidget(wrapInScroll(panel));
    }

    // 面板 3：界面设置
    {
        auto* panel = new QWidget;
        auto* layout = new QVBoxLayout(panel);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(16);
        layout->addLayout(createHeaderRow("主题、字体与界面显示选项"));
        buildInterfacePanel(layout);
        layout->addStretch();
        m_contentStack->addWidget(wrapInScroll(panel));
    }

    // 面板 4：快捷键
    {
        auto* panel = new QWidget;
        auto* layout = new QVBoxLayout(panel);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(16);
        layout->addLayout(createHeaderRow("查看与管理全局快捷键"));
        buildShortcutsPanel(layout);
        layout->addStretch();
        m_contentStack->addWidget(wrapInScroll(panel));
    }

    // 面板 5：关于
    {
        auto* panel = new QWidget;
        auto* layout = new QVBoxLayout(panel);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(16);
        layout->addLayout(createHeaderRow("应用版本与相关信息"));
        buildAboutPanel(layout);
        layout->addStretch();
        m_contentStack->addWidget(wrapInScroll(panel));
    }

    // 导航切换 -> 面板切换
    m_navList->setCurrentRow(1);
    m_contentStack->setCurrentIndex(1);
    connect(m_navList, &QListWidget::currentRowChanged, this, &SettingsPage::onCategoryChanged);
}

void SettingsPage::onCategoryChanged(int index)
{
    if (index >= 0 && index < m_contentStack->count()) {
        m_contentStack->setCurrentIndex(index);
        Logger::instance().info("Settings",
            QStringLiteral("切换到分类面板: %1 (index=%2)").arg(m_navList->item(index)->text()).arg(index));
    }
}

QWidget* SettingsPage::wrapInScroll(QWidget* panel)
{
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidget(panel);
    return scroll;
}

// ============================================================
//  面板 0：通用设置
// ============================================================
void SettingsPage::buildGeneralPanel(QVBoxLayout* parent)
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    parent->addWidget(card);

    auto* title = new QLabel("启动与更新");
    title->setObjectName("SectionHeader");
    cardLayout->addWidget(title);

    auto* desc = new QLabel("控制应用启动行为与自动更新检查");
    desc->setObjectName("MutedLabel");
    cardLayout->addWidget(desc);

    m_autoUpdateCheck = new QCheckBox("启动时自动检查更新（24 小时内仅一次）");
    m_autoUpdateCheck->setChecked(true);
    cardLayout->addWidget(m_autoUpdateCheck);

    m_restoreLastPageCheck = new QCheckBox("启动时恢复上次访问的页面");
    m_restoreLastPageCheck->setChecked(true);
    cardLayout->addWidget(m_restoreLastPageCheck);

    // ---- 数据保存卡片 ----
    QVBoxLayout* dataLayout;
    auto* dataCard = createCard(dataLayout);
    parent->addWidget(dataCard);

    auto* dataTitle = new QLabel("数据保存");
    dataTitle->setObjectName("SectionHeader");
    dataLayout->addWidget(dataTitle);

    auto* dataDesc = new QLabel("自动保存草稿内容，防止意外丢失");
    dataDesc->setObjectName("MutedLabel");
    dataLayout->addWidget(dataDesc);

    m_autosaveCheck = new QCheckBox("启用自动保存（每 30 秒）");
    m_autosaveCheck->setChecked(true);
    dataLayout->addWidget(m_autosaveCheck);

    connect(m_autosaveCheck, &QCheckBox::toggled, this, [](bool on) {
        if (on) {
            AutoSaveManager::instance().start(30);
        } else {
            AutoSaveManager::instance().stop();
        }
    });

    // ---- 语言卡片 ----
    QVBoxLayout* langLayout;
    auto* langCard = createCard(langLayout);
    parent->addWidget(langCard);

    auto* langTitle = new QLabel("语言");
    langTitle->setObjectName("SectionHeader");
    langLayout->addWidget(langTitle);

    auto* langRow = new QHBoxLayout;
    langRow->setSpacing(12);
    auto* langLbl = new QLabel("界面语言");
    langLbl->setMinimumWidth(120);
    langLbl->setObjectName("MutedLabel");
    m_languageCombo = new QComboBox;
    m_languageCombo->addItems({"简体中文", "English"});
    langRow->addWidget(langLbl);
    langRow->addWidget(m_languageCombo, 1);
    langRow->addStretch();
    langLayout->addLayout(langRow);

    auto* langHint = new QLabel("注：界面语言当前版本仅支持简体中文");
    langHint->setObjectName("MutedLabel");
    langLayout->addWidget(langHint);
}

// ============================================================
//  面板 1：LLM 配置（原卡片迁移至此）
// ============================================================
void SettingsPage::buildLlmPanel(QVBoxLayout* parent)
{
    buildApiCard(parent);
    buildModelParamsCard(parent);
    buildAdvancedCard(parent);
    buildConnectedModels(parent);
}

void SettingsPage::buildApiCard(QVBoxLayout* parent)
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    parent->addWidget(card);

    auto* title = new QLabel("API 配置");
    title->setObjectName("SectionHeader");
    cardLayout->addWidget(title);

    auto* desc = new QLabel("配置 LLM 服务提供商的接入凭证与端点");
    desc->setObjectName("MutedLabel");
    cardLayout->addWidget(desc);

    // 提供商选择
    auto* providerRow = new QHBoxLayout;
    providerRow->setSpacing(12);
    auto* providerLbl = new QLabel("提供商");
    providerLbl->setMinimumWidth(100);
    providerLbl->setObjectName("MutedLabel");
    m_providerCombo = new QComboBox;
    auto providerKeys = ConfigManager::providerKeys();
    for (const auto& key : providerKeys) {
        m_providerCombo->addItem(ConfigManager::providerDisplayName(key), key);
    }
    providerRow->addWidget(providerLbl);
    providerRow->addWidget(m_providerCombo, 1);
    cardLayout->addLayout(providerRow);

    // 提供商切换 -> 自动更新 Base URL
    connect(m_providerCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        QString key = m_providerCombo->itemData(idx).toString();
        if (m_baseUrlEdit && m_baseUrlEdit->text().isEmpty()) {
            m_baseUrlEdit->setText(ConfigManager::defaultBaseUrl(key));
        }
    });

    // API Key
    auto* keyRow = new QHBoxLayout;
    keyRow->setSpacing(12);
    auto* keyLbl = new QLabel("API Key");
    keyLbl->setMinimumWidth(100);
    keyLbl->setObjectName("MutedLabel");
    m_apiKeyEdit = new QLineEdit;
    m_apiKeyEdit->setEchoMode(QLineEdit::Password);
    m_apiKeyEdit->setPlaceholderText("sk-xxxxxxxxxxxxxxxx");
    keyRow->addWidget(keyLbl);
    keyRow->addWidget(m_apiKeyEdit, 1);
    cardLayout->addLayout(keyRow);

    // Base URL
    auto* urlRow = new QHBoxLayout;
    urlRow->setSpacing(12);
    auto* urlLbl = new QLabel("Base URL");
    urlLbl->setMinimumWidth(100);
    urlLbl->setObjectName("MutedLabel");
    m_baseUrlEdit = new QLineEdit;
    m_baseUrlEdit->setPlaceholderText("https://api.openai.com/v1");
    urlRow->addWidget(urlLbl);
    urlRow->addWidget(m_baseUrlEdit, 1);
    cardLayout->addLayout(urlRow);

    // 连接测试按钮
    auto* testRow = new QHBoxLayout;
    testRow->setSpacing(8);
    m_testBtn = createSecondaryButton("测试连接", "link");
    auto* testHint = new QLabel("点击验证当前配置是否可用");
    testHint->setObjectName("MutedLabel");
    testRow->addWidget(m_testBtn);
    testRow->addWidget(testHint);
    testRow->addStretch();
    cardLayout->addLayout(testRow);

    connect(m_testBtn, &QPushButton::clicked, this, &SettingsPage::onTestConnection);
}

void SettingsPage::buildModelParamsCard(QVBoxLayout* parent)
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    parent->addWidget(card);

    auto* title = new QLabel("模型参数");
    title->setObjectName("SectionHeader");
    cardLayout->addWidget(title);

    auto* desc = new QLabel("调整默认模型的生成参数");
    desc->setObjectName("MutedLabel");
    cardLayout->addWidget(desc);

    // 默认模型
    auto* modelRow = new QHBoxLayout;
    modelRow->setSpacing(12);
    auto* modelLbl = new QLabel("默认模型");
    modelLbl->setMinimumWidth(100);
    modelLbl->setObjectName("MutedLabel");
    m_modelCombo = new QComboBox;
    m_modelCombo->addItems({"gpt-4o", "gpt-4o-mini", "gpt-4-turbo", "claude-3.5-sonnet", "gemini-1.5-pro"});
    m_modelCombo->setEditable(true);
    modelRow->addWidget(modelLbl);
    modelRow->addWidget(m_modelCombo, 1);
    cardLayout->addLayout(modelRow);

    // 温度滑块
    auto* tempRow = new QHBoxLayout;
    tempRow->setSpacing(12);
    auto* tempLbl = new QLabel("温度");
    tempLbl->setMinimumWidth(100);
    tempLbl->setObjectName("MutedLabel");
    m_tempSlider = new QSlider(Qt::Horizontal);
    m_tempSlider->setRange(0, 200);
    m_tempSlider->setValue(70);
    m_tempValue = new QLabel("0.70");
    m_tempValue->setObjectName("MonoLabel");
    m_tempValue->setMinimumWidth(44);
    m_tempValue->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    tempRow->addWidget(tempLbl);
    tempRow->addWidget(m_tempSlider, 1);
    tempRow->addWidget(m_tempValue);
    cardLayout->addLayout(tempRow);
    connect(m_tempSlider, &QSlider::valueChanged, this, [this](int v) {
        m_tempValue->setText(QString::number(v / 100.0, 'f', 2));
    });

    // 最大 Token
    auto* maxRow = new QHBoxLayout;
    maxRow->setSpacing(12);
    auto* maxLbl = new QLabel("最大 Token");
    maxLbl->setMinimumWidth(100);
    maxLbl->setObjectName("MutedLabel");
    m_maxTokenSpin = new QSpinBox;
    m_maxTokenSpin->setRange(256, 128000);
    m_maxTokenSpin->setSingleStep(256);
    m_maxTokenSpin->setValue(4096);
    maxRow->addWidget(maxLbl);
    maxRow->addWidget(m_maxTokenSpin);
    maxRow->addStretch();
    cardLayout->addLayout(maxRow);

    // Top P
    auto* topPRow = new QHBoxLayout;
    topPRow->setSpacing(12);
    auto* topPLbl = new QLabel("Top P");
    topPLbl->setMinimumWidth(100);
    topPLbl->setObjectName("MutedLabel");
    m_topPSlider = new QSlider(Qt::Horizontal);
    m_topPSlider->setRange(0, 100);
    m_topPSlider->setValue(90);
    m_topPValue = new QLabel("0.90");
    m_topPValue->setObjectName("MonoLabel");
    m_topPValue->setMinimumWidth(44);
    m_topPValue->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    topPRow->addWidget(topPLbl);
    topPRow->addWidget(m_topPSlider, 1);
    topPRow->addWidget(m_topPValue);
    cardLayout->addLayout(topPRow);
    connect(m_topPSlider, &QSlider::valueChanged, this, [this](int v) {
        m_topPValue->setText(QString::number(v / 100.0, 'f', 2));
    });

    // 请求超时
    auto* timeoutRow = new QHBoxLayout;
    timeoutRow->setSpacing(12);
    auto* timeoutLbl = new QLabel("请求超时");
    timeoutLbl->setMinimumWidth(100);
    timeoutLbl->setObjectName("MutedLabel");
    m_timeoutSpin = new QSpinBox;
    m_timeoutSpin->setRange(5, 300);
    m_timeoutSpin->setSuffix(" 秒");
    m_timeoutSpin->setValue(30);
    timeoutRow->addWidget(timeoutLbl);
    timeoutRow->addWidget(m_timeoutSpin);
    timeoutRow->addStretch();
    cardLayout->addLayout(timeoutRow);
}

void SettingsPage::buildAdvancedCard(QVBoxLayout* parent)
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    parent->addWidget(card);

    auto* title = new QLabel("高级设置");
    title->setObjectName("SectionHeader");
    cardLayout->addWidget(title);

    auto* desc = new QLabel("请求重试、流式输出与代理等高级选项");
    desc->setObjectName("MutedLabel");
    cardLayout->addWidget(desc);

    auto* retryRow = new QHBoxLayout;
    retryRow->setSpacing(12);
    auto* retryLbl = new QLabel("自动重试次数");
    retryLbl->setMinimumWidth(120);
    retryLbl->setObjectName("MutedLabel");
    m_retrySpin = new QSpinBox;
    m_retrySpin->setRange(0, 10);
    m_retrySpin->setValue(3);
    retryRow->addWidget(retryLbl);
    retryRow->addWidget(m_retrySpin);
    retryRow->addStretch();
    cardLayout->addLayout(retryRow);

    m_streamCheck = new QCheckBox("启用流式输出（Streaming）");
    m_streamCheck->setChecked(true);
    cardLayout->addWidget(m_streamCheck);

    m_proxyCheck = new QCheckBox("使用 HTTP 代理");
    m_proxyCheck->setChecked(false);
    cardLayout->addWidget(m_proxyCheck);

    // 代理地址
    auto* proxyHostRow = new QHBoxLayout;
    proxyHostRow->setSpacing(12);
    auto* proxyHostLbl = new QLabel("代理地址");
    proxyHostLbl->setMinimumWidth(120);
    proxyHostLbl->setObjectName("MutedLabel");
    m_proxyHostEdit = new QLineEdit;
    m_proxyHostEdit->setPlaceholderText("127.0.0.1");
    proxyHostRow->addWidget(proxyHostLbl);
    proxyHostRow->addWidget(m_proxyHostEdit, 1);
    cardLayout->addLayout(proxyHostRow);

    // 代理端口
    auto* proxyPortRow = new QHBoxLayout;
    proxyPortRow->setSpacing(12);
    auto* proxyPortLbl = new QLabel("代理端口");
    proxyPortLbl->setMinimumWidth(120);
    proxyPortLbl->setObjectName("MutedLabel");
    m_proxyPortSpin = new QSpinBox;
    m_proxyPortSpin->setRange(1, 65535);
    m_proxyPortSpin->setValue(7890);
    proxyPortRow->addWidget(proxyPortLbl);
    proxyPortRow->addWidget(m_proxyPortSpin);
    proxyPortRow->addStretch();
    cardLayout->addLayout(proxyPortRow);

    auto* logRow = new QHBoxLayout;
    logRow->setSpacing(12);
    auto* logLbl = new QLabel("日志级别");
    logLbl->setMinimumWidth(120);
    logLbl->setObjectName("MutedLabel");
    m_logLevelCombo = new QComboBox;
    m_logLevelCombo->addItems({"DEBUG", "INFO", "WARNING", "ERROR", "CRITICAL"});
    m_logLevelCombo->setCurrentText("INFO");
    logRow->addWidget(logLbl);
    logRow->addWidget(m_logLevelCombo);
    logRow->addStretch();
    cardLayout->addLayout(logRow);
}

void SettingsPage::buildConnectedModels(QVBoxLayout* parent)
{
    QVBoxLayout* cardLayout;
    auto* card = createCard(cardLayout);
    parent->addWidget(card);

    auto* title = new QLabel("已连接模型列表");
    title->setObjectName("SectionHeader");
    cardLayout->addWidget(title);

    auto* desc = new QLabel("当前账号下已接入的模型及其连接状态");
    desc->setObjectName("MutedLabel");
    cardLayout->addWidget(desc);

    m_modelsTable = new QTableWidget(3, 5);
    m_modelsTable->setObjectName("ConnectedModels");
    m_modelsTable->setHorizontalHeaderLabels({"模型名", "提供商", "状态", "延迟", "操作"});
    m_modelsTable->verticalHeader()->setVisible(false);
    m_modelsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_modelsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_modelsTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_modelsTable->horizontalHeader()->setStretchLastSection(true);
    m_modelsTable->setColumnWidth(0, 180);
    m_modelsTable->setColumnWidth(1, 110);
    m_modelsTable->setColumnWidth(2, 90);
    m_modelsTable->setColumnWidth(3, 90);

    struct RowData { QString name; QString provider; QString status; QString latency; QString statusType; };
    const QList<RowData> rows = {
        {"gpt-4o",            "OpenAI",    "在线", "320 ms", "success"},
        {"claude-3.5-sonnet", "Anthropic", "在线", "410 ms", "success"},
        {"gemini-1.5-pro",    "Google",    "离线", "-",      "error"},
    };

    for (int i = 0; i < rows.size(); ++i) {
        const auto& r = rows.at(i);
        auto* nameItem = new QTableWidgetItem(r.name);
        QFont monoFont(Brand::FontMono);
        monoFont.setPointSize(11);
        nameItem->setFont(monoFont);
        m_modelsTable->setItem(i, 0, nameItem);
        m_modelsTable->setItem(i, 1, new QTableWidgetItem(r.provider));
        m_modelsTable->setCellWidget(i, 2, createTag(r.status, r.statusType));
        auto* latencyItem = new QTableWidgetItem(r.latency);
        latencyItem->setTextAlignment(Qt::AlignCenter);
        m_modelsTable->setItem(i, 3, latencyItem);
        auto* testBtn = new QPushButton("测试");
        testBtn->setObjectName("SecondaryButton");
        testBtn->setCursor(Qt::PointingHandCursor);
        testBtn->setFixedWidth(72);
        m_modelsTable->setCellWidget(i, 4, testBtn);
    }

    m_modelsTable->setMinimumHeight(190);
    cardLayout->addWidget(m_modelsTable);
}

// ============================================================
//  面板 2：安全设置
// ============================================================
void SettingsPage::buildSecurityPanel(QVBoxLayout* parent)
{
    // ---- 凭证安全卡片 ----
    QVBoxLayout* credLayout;
    auto* credCard = createCard(credLayout);
    parent->addWidget(credCard);

    auto* credTitle = new QLabel("凭证安全");
    credTitle->setObjectName("SectionHeader");
    credLayout->addWidget(credTitle);

    auto* credDesc = new QLabel("API Key 采用 AES 加密存储于本地配置文件");
    credDesc->setObjectName("MutedLabel");
    credLayout->addWidget(credDesc);

    auto* row1 = new QHBoxLayout;
    row1->setSpacing(8);
    auto* encryptTag = createTag("已启用加密", "success");
    auto* encryptHint = new QLabel("使用机器绑定密钥加密，更换设备需重新输入 API Key");
    encryptHint->setObjectName("MutedLabel");
    row1->addWidget(encryptTag);
    row1->addWidget(encryptHint);
    row1->addStretch();
    credLayout->addLayout(row1);

    // ---- 访问安全卡片 ----
    QVBoxLayout* accessLayout;
    auto* accessCard = createCard(accessLayout);
    parent->addWidget(accessCard);

    auto* accessTitle = new QLabel("访问安全");
    accessTitle->setObjectName("SectionHeader");
    accessLayout->addWidget(accessTitle);

    auto* accessDesc = new QLabel("敏感操作的确认与审计选项");
    accessDesc->setObjectName("MutedLabel");
    accessLayout->addWidget(accessDesc);

    auto* confirmCheck = new QCheckBox("导出提示词前显示确认对话框");
    confirmCheck->setChecked(true);
    accessLayout->addWidget(confirmCheck);

    auto* auditCheck = new QCheckBox("记录 API 调用审计日志");
    auditCheck->setChecked(true);
    accessLayout->addWidget(auditCheck);

    // ---- 安全规则入口卡片 ----
    QVBoxLayout* rulesLayout;
    auto* rulesCard = createCard(rulesLayout);
    parent->addWidget(rulesCard);

    auto* rulesTitle = new QLabel("安全规则");
    rulesTitle->setObjectName("SectionHeader");
    rulesLayout->addWidget(rulesTitle);

    auto* rulesDesc = new QLabel("配置内容安全检查规则与拦截策略");
    rulesDesc->setObjectName("MutedLabel");
    rulesLayout->addWidget(rulesDesc);

    auto* rulesRow = new QHBoxLayout;
    rulesRow->setSpacing(8);
    auto* openRulesBtn = createSecondaryButton("打开安全规则管理", "shield");
    rulesRow->addWidget(openRulesBtn);
    rulesRow->addStretch();
    rulesLayout->addLayout(rulesRow);

    connect(openRulesBtn, &QPushButton::clicked, this, [this]() {
        BasePage::navigateTo("page-security-rules");
    });
}

// ============================================================
//  面板 3：界面设置
// ============================================================
void SettingsPage::buildInterfacePanel(QVBoxLayout* parent)
{
    // ---- 主题卡片 ----
    QVBoxLayout* themeLayout;
    auto* themeCard = createCard(themeLayout);
    parent->addWidget(themeCard);

    auto* themeTitle = new QLabel("主题");
    themeTitle->setObjectName("SectionHeader");
    themeLayout->addWidget(themeTitle);

    auto* themeDesc = new QLabel("当前版本提供深色主题");
    themeDesc->setObjectName("MutedLabel");
    themeLayout->addWidget(themeDesc);

    auto* themeRow = new QHBoxLayout;
    themeRow->setSpacing(8);
    auto* darkTag = createTag("深色主题（当前）", "info");
    themeRow->addWidget(darkTag);
    themeRow->addStretch();
    themeLayout->addLayout(themeRow);

    // ---- 字体卡片 ----
    QVBoxLayout* fontLayout;
    auto* fontCard = createCard(fontLayout);
    parent->addWidget(fontCard);

    auto* fontTitle = new QLabel("字体与缩放");
    fontTitle->setObjectName("SectionHeader");
    fontLayout->addWidget(fontTitle);

    auto* fontDesc = new QLabel("界面字体与显示缩放信息");
    fontDesc->setObjectName("MutedLabel");
    fontLayout->addWidget(fontDesc);

    auto* fontRow1 = new QHBoxLayout;
    fontRow1->setSpacing(12);
    auto* uiFontLbl = new QLabel("界面字体");
    uiFontLbl->setMinimumWidth(120);
    uiFontLbl->setObjectName("MutedLabel");
    auto* uiFontValue = new QLabel(QString("%1 %2pt")
        .arg(QApplication::font().family())
        .arg(QApplication::font().pointSize()));
    uiFontValue->setObjectName("MonoLabel");
    fontRow1->addWidget(uiFontLbl);
    fontRow1->addWidget(uiFontValue);
    fontRow1->addStretch();
    fontLayout->addLayout(fontRow1);

    auto* fontRow2 = new QHBoxLayout;
    fontRow2->setSpacing(12);
    auto* monoFontLbl = new QLabel("等宽字体");
    monoFontLbl->setMinimumWidth(120);
    monoFontLbl->setObjectName("MutedLabel");
    auto* monoFontValue = new QLabel(Brand::FontMono);
    monoFontValue->setObjectName("MonoLabel");
    fontRow2->addWidget(monoFontLbl);
    fontRow2->addWidget(monoFontValue);
    fontRow2->addStretch();
    fontLayout->addLayout(fontRow2);

    // ---- 行为卡片 ----
    QVBoxLayout* behLayout;
    auto* behCard = createCard(behLayout);
    parent->addWidget(behCard);

    auto* behTitle = new QLabel("界面行为");
    behTitle->setObjectName("SectionHeader");
    behLayout->addWidget(behTitle);

    auto* trayCheck = new QCheckBox("关闭主窗口时最小化到系统托盘");
    trayCheck->setChecked(true);
    behLayout->addWidget(trayCheck);

    auto* animCheck = new QCheckBox("启用界面动画效果");
    animCheck->setChecked(true);
    behLayout->addWidget(animCheck);
}

// ============================================================
//  面板 4：快捷键
// ============================================================
void SettingsPage::buildShortcutsPanel(QVBoxLayout* parent)
{
    // ---- 常用快捷键卡片 ----
    QVBoxLayout* listLayout;
    auto* listCard = createCard(listLayout);
    parent->addWidget(listCard);

    auto* listTitle = new QLabel("常用快捷键");
    listTitle->setObjectName("SectionHeader");
    listLayout->addWidget(listTitle);

    auto* listDesc = new QLabel("全局快捷键在任意窗口聚焦时均可触发");
    listDesc->setObjectName("MutedLabel");
    listLayout->addWidget(listDesc);

    struct ShortcutItem { QString action; QString key; QString desc; };
    const QList<ShortcutItem> shortcuts = {
        {"新建提示词",   "Ctrl+N",     "打开主工作台新建提示词"},
        {"保存",         "Ctrl+S",     "保存当前提示词"},
        {"搜索",         "Ctrl+K",     "聚焦全局搜索"},
        {"生成",         "Ctrl+Enter", "触发生成"},
        {"取消",         "Esc",        "取消进行中的 LLM 请求"},
        {"仪表盘",       "Ctrl+1",     "切换到仪表盘页面"},
        {"主工作台",     "Ctrl+2",     "切换到主工作台页面"},
        {"提示词管理",   "Ctrl+3",     "切换到提示词管理页面"},
        {"安全检查",     "Ctrl+4",     "切换到安全检查页面"},
        {"设置",         "Ctrl+5",     "切换到设置页面"},
    };

    auto* table = new QTableWidget(shortcuts.size(), 3);
    table->setObjectName("ConnectedModels");
    table->setHorizontalHeaderLabels({"功能", "快捷键", "说明"});
    table->verticalHeader()->setVisible(false);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->horizontalHeader()->setStretchLastSection(true);
    table->setColumnWidth(0, 140);
    table->setColumnWidth(1, 110);

    for (int i = 0; i < shortcuts.size(); ++i) {
        const auto& s = shortcuts.at(i);
        table->setItem(i, 0, new QTableWidgetItem(s.action));
        auto* keyItem = new QTableWidgetItem(s.key);
        QFont monoFont(Brand::FontMono);
        monoFont.setPointSize(11);
        keyItem->setFont(monoFont);
        table->setItem(i, 1, keyItem);
        auto* descItem = new QTableWidgetItem(s.desc);
        descItem->setForeground(QColor("#a1a1aa"));
        table->setItem(i, 2, descItem);
    }

    table->setMinimumHeight(340);
    listLayout->addWidget(table);

    // ---- 自定义入口卡片 ----
    QVBoxLayout* customLayout;
    auto* customCard = createCard(customLayout);
    parent->addWidget(customCard);

    auto* customTitle = new QLabel("自定义快捷键");
    customTitle->setObjectName("SectionHeader");
    customLayout->addWidget(customTitle);

    auto* customDesc = new QLabel("修改快捷键绑定或恢复默认配置");
    customDesc->setObjectName("MutedLabel");
    customLayout->addWidget(customDesc);

    auto* customRow = new QHBoxLayout;
    customRow->setSpacing(8);
    auto* openBtn = createSecondaryButton("打开快捷键设置", "command");
    customRow->addWidget(openBtn);
    customRow->addStretch();
    customLayout->addLayout(customRow);

    connect(openBtn, &QPushButton::clicked, this, [this]() {
        BasePage::navigateTo("page-shortcut-settings");
    });
}

// ============================================================
//  面板 5：关于
// ============================================================
void SettingsPage::buildAboutPanel(QVBoxLayout* parent)
{
    // ---- 软件更新卡片 ----
    QVBoxLayout* updLayout;
    auto* updCard = createCard(updLayout);
    parent->addWidget(updCard);

    auto* updTitle = new QLabel("软件更新");
    updTitle->setObjectName("SectionHeader");
    updLayout->addWidget(updTitle);

    auto* updDesc = new QLabel("通过 GitHub Releases 检查并下载新版本（全量文件 + 原地替换）");
    updDesc->setObjectName("MutedLabel");
    updLayout->addWidget(updDesc);

    auto* updRow = new QHBoxLayout;
    updRow->setSpacing(12);
    auto* curVerLbl = new QLabel("当前版本");
    curVerLbl->setMinimumWidth(100);
    curVerLbl->setObjectName("MutedLabel");
    auto* curVerValue = new QLabel(QString("v%1").arg(
        QApplication::applicationVersion().isEmpty() ? "1.0.0" : QApplication::applicationVersion()));
    curVerValue->setObjectName("MonoLabel");
    updRow->addWidget(curVerLbl);
    updRow->addWidget(curVerValue);
    updRow->addStretch();

    m_checkUpdateBtn = createPrimaryButton("检查更新", "refresh");
    m_checkUpdateBtn->setFixedWidth(110);
    updRow->addWidget(m_checkUpdateBtn);
    updLayout->addLayout(updRow);

    m_updateStatusLbl = new QLabel("上次检查时间超过 24 小时后可再次自动检查");
    m_updateStatusLbl->setObjectName("MutedLabel");
    m_updateStatusLbl->setWordWrap(true);
    updLayout->addWidget(m_updateStatusLbl);

    connect(m_checkUpdateBtn, &QPushButton::clicked, this, &SettingsPage::onCheckUpdate);

    // 更新服务信号联动（构造一次，连接一次）
    auto* svc = UpdateService::instance();
    connect(svc, &UpdateService::updateAvailable, this, &SettingsPage::onUpdateAvailable);
    connect(svc, &UpdateService::checkFinished, this, &SettingsPage::onUpdateCheckFinished);

    // ---- 版本信息卡片 ----
    QVBoxLayout* verLayout;
    auto* verCard = createCard(verLayout);
    parent->addWidget(verCard);

    auto* verTitle = new QLabel("版本信息");
    verTitle->setObjectName("SectionHeader");
    verLayout->addWidget(verTitle);

    struct InfoRow { QString key; QString value; };
    const QString logDir = QFileInfo(Logger::instance().logFilePath()).absolutePath();
    const QList<InfoRow> infos = {
        {"应用名称", "PromptGen Tool - 提示词生成工具"},
        {"当前版本", QString("v%1").arg(
            QApplication::applicationVersion().isEmpty() ? "1.0.0" : QApplication::applicationVersion())},
        {"构建框架", QString("Qt %1 (MSVC x64)").arg(QT_VERSION_STR)},
        {"数据目录", QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)},
        {"日志目录", logDir},
        {"更新源", "Quantum-and-photon/prompt-gen-tool (GitHub Releases)"},
    };

    for (const auto& info : infos) {
        auto* row = new QHBoxLayout;
        row->setSpacing(12);
        auto* keyLbl = new QLabel(info.key);
        keyLbl->setMinimumWidth(100);
        keyLbl->setObjectName("MutedLabel");
        auto* valLbl = new QLabel(info.value);
        valLbl->setObjectName("MonoLabel");
        valLbl->setWordWrap(true);
        row->addWidget(keyLbl);
        row->addWidget(valLbl, 1);
        verLayout->addLayout(row);
    }

    // ---- 开源致谢卡片 ----
    QVBoxLayout* ossLayout;
    auto* ossCard = createCard(ossLayout);
    parent->addWidget(ossCard);

    auto* ossTitle = new QLabel("技术栈");
    ossTitle->setObjectName("SectionHeader");
    ossLayout->addWidget(ossTitle);

    auto* ossDesc = new QLabel("基于以下技术构建");
    ossDesc->setObjectName("MutedLabel");
    ossLayout->addWidget(ossDesc);

    auto* tagsRow = new QHBoxLayout;
    tagsRow->setSpacing(8);
    tagsRow->addWidget(createTag("Qt 6", "info"));
    tagsRow->addWidget(createTag("C++17", "info"));
    tagsRow->addWidget(createTag("SQLite", "info"));
    tagsRow->addWidget(createTag("OpenSSL AES", "info"));
    tagsRow->addStretch();
    ossLayout->addLayout(tagsRow);
}

void SettingsPage::buildActionBar(QVBoxLayout* parent)
{
    auto* bar = new QFrame;
    auto* barLayout = new QHBoxLayout(bar);
    barLayout->setContentsMargins(0, 8, 0, 0);
    barLayout->setSpacing(8);
    barLayout->addStretch();

    auto* restoreBtn = createSecondaryButton("恢复默认", "history");
    auto* resetBtn = createSecondaryButton("重置", "refresh");
    auto* saveBtn = createPrimaryButton("保存设置", "save");

    barLayout->addWidget(restoreBtn);
    barLayout->addWidget(resetBtn);
    barLayout->addWidget(saveBtn);

    parent->addWidget(bar);

    connect(saveBtn, &QPushButton::clicked, this, &SettingsPage::onSave);
    connect(resetBtn, &QPushButton::clicked, this, &SettingsPage::onReset);
    connect(restoreBtn, &QPushButton::clicked, this, &SettingsPage::onRestoreDefaults);
}

// ============================================================
//  配置加载/保存
// ============================================================

void SettingsPage::loadConfig()
{
    auto* cfg = AppContext::instance().config();
    auto pc = cfg->providerConfig();
    auto mp = cfg->modelParams();
    auto adv = cfg->advanced();

    // 通用设置
    m_autoUpdateCheck->setChecked(cfg->autoUpdateCheckEnabled());

    // API 配置
    int idx = m_providerCombo->findData(pc.provider);
    if (idx >= 0) m_providerCombo->setCurrentIndex(idx);
    m_apiKeyEdit->setText(pc.apiKey);
    m_baseUrlEdit->setText(pc.baseUrl);

    // 模型参数
    int modelIdx = m_modelCombo->findText(pc.defaultModel);
    if (modelIdx >= 0) m_modelCombo->setCurrentIndex(modelIdx);
    else m_modelCombo->setEditText(pc.defaultModel);

    m_tempSlider->setValue(static_cast<int>(mp.temperature * 100));
    m_maxTokenSpin->setValue(mp.maxTokens);
    m_topPSlider->setValue(static_cast<int>(mp.topP * 100));
    m_timeoutSpin->setValue(mp.timeoutSec);

    // 高级设置
    m_retrySpin->setValue(adv.retryCount);
    m_streamCheck->setChecked(adv.streaming);
    m_proxyCheck->setChecked(adv.useProxy);
    m_proxyHostEdit->setText(adv.proxyHost);
    m_proxyPortSpin->setValue(adv.proxyPort);
    m_logLevelCombo->setCurrentText(adv.logLevel);
}

void SettingsPage::onTestConnection()
{
    // 临时应用当前配置到 LLM 客户端
    auto* llm = AppContext::instance().llm();
    QString providerKey = m_providerCombo->currentData().toString();
    llm->setProvider(providerKey);
    llm->setApiKey(m_apiKeyEdit->text());
    llm->setBaseUrl(m_baseUrlEdit->text());
    llm->setTimeout(m_timeoutSpin->value());

    m_testBtn->setEnabled(false);
    m_testBtn->setText("测试中...");

    llm->testConnection([this](bool ok, const QString& msg) {
        m_testBtn->setEnabled(true);
        m_testBtn->setText("测试连接");
        QMessageBox::information(this, "连接测试", msg);
    });
}

void SettingsPage::onSave()
{
    auto* cfg = AppContext::instance().config();

    // 通用设置
    cfg->setAutoUpdateCheckEnabled(m_autoUpdateCheck->isChecked());

    // 收集 UI 值
    LlmProviderConfig pc;
    pc.provider = m_providerCombo->currentData().toString();
    pc.apiKey = m_apiKeyEdit->text();
    pc.baseUrl = m_baseUrlEdit->text();
    pc.defaultModel = m_modelCombo->currentText();
    cfg->setProviderConfig(pc);

    ModelParams mp;
    mp.temperature = m_tempSlider->value() / 100.0;
    mp.maxTokens = m_maxTokenSpin->value();
    mp.topP = m_topPSlider->value() / 100.0;
    mp.timeoutSec = m_timeoutSpin->value();
    cfg->setModelParams(mp);

    AdvancedSettings adv;
    adv.retryCount = m_retrySpin->value();
    adv.streaming = m_streamCheck->isChecked();
    adv.useProxy = m_proxyCheck->isChecked();
    adv.proxyHost = m_proxyHostEdit->text().trimmed();
    adv.proxyPort = m_proxyPortSpin->value();
    adv.logLevel = m_logLevelCombo->currentText();
    cfg->setAdvanced(adv);

    cfg->save();
    QMessageBox::information(this, "保存成功", "配置已保存并持久化。");
}

void SettingsPage::onReset()
{
    loadConfig();
}

void SettingsPage::onRestoreDefaults()
{
    AppContext::instance().config()->restoreDefaults();
    loadConfig();
}

// ============================================================
//  软件更新（关于面板）
// ============================================================

void SettingsPage::onCheckUpdate()
{
    if (!m_checkUpdateBtn || !m_updateStatusLbl)
        return;

    m_updateFromSettings = true;
    m_checkUpdateBtn->setEnabled(false);
    m_checkUpdateBtn->setText("检查中...");
    m_updateStatusLbl->setText("正在连接 GitHub Releases 检查新版本...");

    // manual=true 强制检查，不受 24 小时节流限制
    UpdateService::instance()->checkForUpdates(true);
}

void SettingsPage::onUpdateAvailable(const ReleaseInfo& info)
{
    // 恢复按钮状态
    if (m_checkUpdateBtn) {
        m_checkUpdateBtn->setEnabled(true);
        m_checkUpdateBtn->setText("检查更新");
    }

    m_pendingRelease = info;

    // 仅当由设置页发起的检查时弹出对话框（托盘触发/自动检查由 MainWindow 处理）
    if (m_updateFromSettings) {
        m_updateFromSettings = false;
        m_updateStatusLbl->setText(QString("发现新版本 v%1 -> %2").arg(
            QApplication::applicationVersion().isEmpty() ? "1.0.0" : QApplication::applicationVersion(),
            info.tag));

        auto* dlg = new UpdateDialog(info, this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();
    } else if (m_updateStatusLbl) {
        m_updateStatusLbl->setText(QString("发现新版本 %1（详见托盘通知）").arg(info.tag));
    }
}

void SettingsPage::onUpdateCheckFinished(bool hasUpdate, const QString& message)
{
    if (hasUpdate)
        return;   // 有更新时由 onUpdateAvailable 处理

    if (m_checkUpdateBtn) {
        m_checkUpdateBtn->setEnabled(true);
        m_checkUpdateBtn->setText("检查更新");
    }

    // 仅当由设置页发起时更新状态文案，避免覆盖自动检查期间的提示
    if (m_updateFromSettings) {
        m_updateFromSettings = false;
        m_updateStatusLbl->setText(message);
    }
}
