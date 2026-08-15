#pragma once

// ============================================================
//  LLMClient.h — LLM API 客户端 (线程安全)
//  支持 OpenAI / Anthropic 兼容接口，流式与非流式
//  特性: 重试 / 取消 / 代理 / 超时
// ============================================================

#include <QObject>
#include <QString>
#include <QList>
#include <QNetworkReply>
#include <QJsonArray>
#include <QJsonObject>
#include <QPointer>
#include <functional>

struct ChatMessage
{
    QString role;    // system / user / assistant
    QString content;
};

struct GenerationRequest
{
    QString model;
    QList<ChatMessage> messages;
    double temperature = 0.7;
    int maxTokens = 4096;
    double topP = 0.9;
    bool stream = false;
};

struct GenerationResult
{
    bool success = false;
    QString output;
    QString errorMessage;
    int inputTokens = 0;
    int outputTokens = 0;
    int durationMs = 0;
};

class QNetworkAccessManager;

class LLMClient : public QObject
{
    Q_OBJECT
public:
    static LLMClient& instance();

    void setProvider(const QString& provider) { m_provider = provider; }
    void setApiKey(const QString& key) { m_apiKey = key; }
    void setBaseUrl(const QString& url) { m_baseUrl = url; }
    void setTimeout(int seconds) { m_timeoutSec = seconds; }
    void setRetryCount(int count) { m_retryCount = count; }
    void setProxy(bool enabled, const QString& host = QString(), int port = 0);

    bool isConfigured() const { return !m_apiKey.isEmpty() && !m_baseUrl.isEmpty(); }
    bool isGenerating() const { return !m_currentReply.isNull(); }

    GenerationResult generate(const GenerationRequest& req);
    void generateAsync(const GenerationRequest& req);
    void cancel();
    void testConnection(std::function<void(bool, const QString&)> callback);

    // S-35: 从 API 动态获取可用模型列表 (GET /v1/models)
    void fetchModels(std::function<void(bool success, const QStringList& modelIds, const QString& error)> callback);

signals:
    void generationStarted();
    void chunkReceived(const QString& chunk);
    void generationFinished(const GenerationResult& result);
    void generationFailed(const QString& error);
    void generationCancelled();
    void modelsReceived(const QStringList& modelIds);

private:
    LLMClient();
    LLMClient(const LLMClient&) = delete;
    LLMClient& operator=(const LLMClient&) = delete;

    QNetworkAccessManager* m_nam;
    QPointer<QNetworkReply> m_currentReply;

    QString m_provider;
    QString m_apiKey;
    QString m_baseUrl;
    int m_timeoutSec = 30;
    int m_retryCount = 3;

    bool m_proxyEnabled = false;
    QString m_proxyHost;
    int m_proxyPort = 0;

    QNetworkRequest buildRequest(const QString& endpoint);
    QJsonObject buildRequestBody(const GenerationRequest& req);
    GenerationResult parseResponse(const QByteArray& data);
    QString parseStreamChunk(const QByteArray& data);

    void executeAsync(const GenerationRequest& req, int attempt);
    void applyProxy();
};
