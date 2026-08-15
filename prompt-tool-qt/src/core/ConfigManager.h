#pragma once

// ============================================================
//  ConfigManager.h — 应用配置持久化 + API Key 加密存储
//  基于 QSettings (INI 格式)，API Key 使用 XOR + Base64 混淆
// ============================================================

#include <QObject>
#include <QString>
#include <QStringList>

struct LlmProviderConfig
{
    QString provider;       // openai / anthropic / google / custom
    QString apiKey;         // 明文（内存中）
    QString baseUrl;        // API 端点
    QString defaultModel;   // 默认模型 ID
    bool    isValid() const { return !apiKey.isEmpty() && !baseUrl.isEmpty(); }
};

struct ModelParams
{
    double  temperature = 0.7;
    int     maxTokens   = 4096;
    double  topP        = 0.9;
    int     timeoutSec  = 30;
};

struct AdvancedSettings
{
    int     retryCount   = 3;
    bool    streaming    = true;
    bool    useProxy     = false;
    QString proxyHost;
    int     proxyPort    = 0;
    QString logLevel     = "INFO";  // DEBUG/INFO/WARNING/ERROR/CRITICAL
};

class ConfigManager : public QObject
{
    Q_OBJECT
public:
    static ConfigManager& instance();

    // 加载/保存
    void load();
    void save();
    void restoreDefaults();

    // LLM 提供商
    LlmProviderConfig providerConfig() const { return m_provider; }
    void setProviderConfig(const LlmProviderConfig& cfg) { m_provider = cfg; }

    // 模型参数
    ModelParams modelParams() const { return m_modelParams; }
    void setModelParams(const ModelParams& p) { m_modelParams = p; }

    // 高级设置
    AdvancedSettings advanced() const { return m_advanced; }
    void setAdvanced(const AdvancedSettings& a) { m_advanced = a; }

    // UI 偏好
    QString lastPageId() const { return m_lastPageId; }
    void setLastPageId(const QString& id) { m_lastPageId = id; }

    QByteArray windowGeometry() const { return m_windowGeometry; }
    void setWindowGeometry(const QByteArray& g) { m_windowGeometry = g; }

    // 首次启动标志（用于触发引导页面）
    bool firstRun() const { return m_firstRun; }
    void setFirstRun(bool v) { m_firstRun = v; }

    // ---- 自动更新配置 ----
    bool    autoUpdateCheckEnabled() const { return m_autoUpdateCheck; }
    void    setAutoUpdateCheckEnabled(bool v) { m_autoUpdateCheck = v; }

    qint64  lastUpdateCheckMs() const { return m_lastUpdateCheckMs; }
    void    setLastUpdateCheckMs(qint64 ms) { m_lastUpdateCheckMs = ms; }

    // API Key 加密/解密 (XOR + Base64)
    static QString encryptApiKey(const QString& plain);
    static QString decryptApiKey(const QString& cipher);

    // 提供商友好名称
    static QString providerDisplayName(const QString& key);
    static QStringList providerKeys();
    static QString defaultBaseUrl(const QString& providerKey);

signals:
    void configSaved();
    void configReset();

private:
    ConfigManager();
    ConfigManager(const ConfigManager&) = delete;
    ConfigManager& operator=(const ConfigManager&) = delete;

    LlmProviderConfig m_provider;
    ModelParams       m_modelParams;
    AdvancedSettings  m_advanced;
    QString           m_lastPageId;
    QByteArray        m_windowGeometry;
    bool              m_firstRun = true;

    // 自动更新
    bool              m_autoUpdateCheck = true;
    qint64            m_lastUpdateCheckMs = 0;
};
