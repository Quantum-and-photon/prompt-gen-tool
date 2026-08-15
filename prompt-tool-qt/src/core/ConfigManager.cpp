// ============================================================
//  ConfigManager.cpp — 应用配置持久化实现
// ============================================================

#include "ConfigManager.h"
#include "SecureStorage.h"

#include <QSettings>
#include <QStandardPaths>
#include <QDir>
#include <QByteArray>
#include <QVariant>
#include <QCryptographicHash>


// ============================================================
//  单例
// ============================================================
ConfigManager& ConfigManager::instance()
{
    static ConfigManager s;
    return s;
}

ConfigManager::ConfigManager()
{
    load();
}

// ============================================================
//  API Key 加密/解密 — 委托给 SecureStorage (F-04)
//  使用操作系统级密钥保护替代 XOR 混淆
// ============================================================
QString ConfigManager::encryptApiKey(const QString& plain)
{
    return SecureStorage::instance().encrypt(plain);
}

QString ConfigManager::decryptApiKey(const QString& cipher)
{
    return SecureStorage::instance().decrypt(cipher);
}

// ============================================================
//  提供商元数据
// ============================================================
QStringList ConfigManager::providerKeys()
{
    return {"openai", "anthropic", "google", "custom"};
}

QString ConfigManager::providerDisplayName(const QString& key)
{
    if (key == "openai")   return "OpenAI";
    if (key == "anthropic") return "Anthropic";
    if (key == "google")   return "Google";
    if (key == "custom")   return "自定义";
    return key;
}

QString ConfigManager::defaultBaseUrl(const QString& providerKey)
{
    if (providerKey == "openai")    return "https://api.openai.com/v1";
    if (providerKey == "anthropic") return "https://api.anthropic.com/v1";
    if (providerKey == "google")    return "https://generativelanguage.googleapis.com/v1";
    return "https://api.example.com/v1";
}

// ============================================================
//  加载 / 保存
// ============================================================
void ConfigManager::load()
{
    QSettings s(QSettings::IniFormat, QSettings::UserScope, "PromptGen", "PromptGenTool");

    // ---- LLM 提供商 ----
    m_provider.provider     = s.value("llm/provider", "openai").toString();
    QString encKey          = s.value("llm/apiKeyEnc").toString();
    m_provider.apiKey       = decryptApiKey(encKey);
    m_provider.baseUrl      = s.value("llm/baseUrl", defaultBaseUrl(m_provider.provider)).toString();
    m_provider.defaultModel = s.value("llm/defaultModel", "gpt-4o").toString();

    // ---- 模型参数 ----
    m_modelParams.temperature = s.value("model/temperature", 0.7).toDouble();
    m_modelParams.maxTokens   = s.value("model/maxTokens", 4096).toInt();
    m_modelParams.topP        = s.value("model/topP", 0.9).toDouble();
    m_modelParams.timeoutSec  = s.value("model/timeoutSec", 30).toInt();

    // ---- 高级设置 ----
    m_advanced.retryCount = s.value("advanced/retryCount", 3).toInt();
    m_advanced.streaming  = s.value("advanced/streaming", true).toBool();
    m_advanced.useProxy   = s.value("advanced/useProxy", false).toBool();
    m_advanced.proxyHost  = s.value("advanced/proxyHost").toString();
    m_advanced.proxyPort  = s.value("advanced/proxyPort", 0).toInt();
    m_advanced.logLevel   = s.value("advanced/logLevel", "INFO").toString();

    // ---- UI 偏好 ----
    m_lastPageId      = s.value("ui/lastPageId", "page-dashboard").toString();
    m_windowGeometry  = s.value("ui/windowGeometry").toByteArray();
    m_firstRun        = s.value("ui/firstRun", true).toBool();

    // ---- 自动更新 ----
    m_autoUpdateCheck   = s.value("update/autoCheck", true).toBool();
    m_lastUpdateCheckMs = s.value("update/lastCheckMs", 0).toLongLong();
}

void ConfigManager::save()
{
    QSettings s(QSettings::IniFormat, QSettings::UserScope, "PromptGen", "PromptGenTool");

    // ---- LLM 提供商 ----
    s.setValue("llm/provider",     m_provider.provider);
    s.setValue("llm/apiKeyEnc",    encryptApiKey(m_provider.apiKey));
    s.setValue("llm/baseUrl",      m_provider.baseUrl);
    s.setValue("llm/defaultModel", m_provider.defaultModel);

    // ---- 模型参数 ----
    s.setValue("model/temperature", m_modelParams.temperature);
    s.setValue("model/maxTokens",   m_modelParams.maxTokens);
    s.setValue("model/topP",        m_modelParams.topP);
    s.setValue("model/timeoutSec",  m_modelParams.timeoutSec);

    // ---- 高级设置 ----
    s.setValue("advanced/retryCount", m_advanced.retryCount);
    s.setValue("advanced/streaming",  m_advanced.streaming);
    s.setValue("advanced/useProxy",   m_advanced.useProxy);
    s.setValue("advanced/proxyHost",  m_advanced.proxyHost);
    s.setValue("advanced/proxyPort",  m_advanced.proxyPort);
    s.setValue("advanced/logLevel",   m_advanced.logLevel);

    // ---- UI 偏好 ----
    s.setValue("ui/lastPageId",      m_lastPageId);
    s.setValue("ui/windowGeometry",  m_windowGeometry);
    s.setValue("ui/firstRun",        m_firstRun);

    // ---- 自动更新 ----
    s.setValue("update/autoCheck",   m_autoUpdateCheck);
    s.setValue("update/lastCheckMs", m_lastUpdateCheckMs);

    s.sync();
    emit configSaved();
}

void ConfigManager::restoreDefaults()
{
    m_provider = LlmProviderConfig{};
    m_provider.provider     = "openai";
    m_provider.baseUrl      = defaultBaseUrl("openai");
    m_provider.defaultModel = "gpt-4o";

    m_modelParams = ModelParams{};
    m_advanced    = AdvancedSettings{};
    m_lastPageId  = "page-dashboard";
    m_windowGeometry.clear();
    m_firstRun    = false;

    m_autoUpdateCheck   = true;
    m_lastUpdateCheckMs = 0;

    emit configReset();
}
