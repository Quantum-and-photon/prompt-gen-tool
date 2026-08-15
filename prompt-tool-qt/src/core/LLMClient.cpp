// ============================================================
//  LLMClient.cpp — LLM API 客户端实现
//  特性: 流式/非流式 / 重试 / 取消 / 代理 / 超时
//
//  生命周期修复:
//    原实现中 accumulated(QString) 与 timer(QElapsedTimer) 作为局部
//    变量被 lambda 捕获, readyRead 以引用捕获导致悬垂引用, finished
//    以值捕获但在捕获时为空。现改用 QSharedPointer<QString> /
//    QSharedPointer<QElapsedTimer> / QSharedPointer<QByteArray> /
//    QSharedPointer<bool>, 两个 lambda 均按值捕获共享指针, 共享同一
//    底层数据, 生命周期安全延伸至最后一个 lambda 释出。
// ============================================================

#include "LLMClient.h"

#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QNetworkProxy>
#include <QUrl>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QEventLoop>
#include <QTimer>
#include <QElapsedTimer>
#include <QDebug>
#include <QSharedPointer>
#include <QThread>

LLMClient& LLMClient::instance()
{
    static LLMClient s;
    return s;
}

LLMClient::LLMClient()
    : m_nam(new QNetworkAccessManager(this))
{
}

// ============================================================
//  代理
// ============================================================
void LLMClient::setProxy(bool enabled, const QString& host, int port)
{
    m_proxyEnabled = enabled;
    m_proxyHost = host;
    m_proxyPort = port;
    applyProxy();
}

void LLMClient::applyProxy()
{
    if (m_proxyEnabled && !m_proxyHost.isEmpty() && m_proxyPort > 0) {
        QNetworkProxy proxy(QNetworkProxy::HttpProxy, m_proxyHost, m_proxyPort);
        m_nam->setProxy(proxy);
    } else {
        // 未显式启用代理时回退到系统默认代理设置
        m_nam->setProxy(QNetworkProxy::DefaultProxy);
    }
}

// ============================================================
//  取消
// ============================================================
void LLMClient::cancel()
{
    if (!m_currentReply.isNull()) {
        // 不清除 m_currentReply, 让 finished 处理器识别为用户取消
        // (与超时通过 timedOut 标志区分)
        m_currentReply->abort();
    }
}

// ============================================================
//  请求构建
// ============================================================
QNetworkRequest LLMClient::buildRequest(const QString& endpoint)
{
    QNetworkRequest req;
    QUrl url(m_baseUrl);
    QString path = url.path();
    if (!path.endsWith('/')) path += '/';
    path += endpoint;
    url.setPath(path);
    req.setUrl(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setRawHeader("Accept", "application/json");

    // 认证头
    if (m_provider == "anthropic") {
        req.setRawHeader("x-api-key", m_apiKey.toUtf8());
        req.setRawHeader("anthropic-version", "2023-06-01");
    } else {
        // OpenAI / Google / custom 使用 Bearer
        QString auth = "Bearer " + m_apiKey;
        req.setRawHeader("Authorization", auth.toUtf8());
    }
    req.setTransferTimeout(m_timeoutSec * 1000);
    return req;
}

QJsonObject LLMClient::buildRequestBody(const GenerationRequest& req)
{
    QJsonObject body;

    if (m_provider == "anthropic") {
        // Anthropic Messages API
        body["model"] = req.model;
        body["max_tokens"] = req.maxTokens;
        body["temperature"] = req.temperature;
        if (req.topP > 0 && req.topP < 1)
            body["top_p"] = req.topP;

        // 分离 system 与对话消息
        QJsonArray msgArr;
        QString systemContent;
        for (const auto& m : req.messages) {
            if (m.role == "system") {
                systemContent += m.content + "\n";
            } else {
                QJsonObject msg;
                msg["role"] = m.role;
                msg["content"] = m.content;
                msgArr.append(msg);
            }
        }
        if (!systemContent.isEmpty())
            body["system"] = systemContent.trimmed();
        body["messages"] = msgArr;
        if (req.stream) body["stream"] = true;
    } else {
        // OpenAI Chat Completions API
        body["model"] = req.model;
        body["temperature"] = req.temperature;
        body["max_tokens"] = req.maxTokens;
        if (req.topP > 0 && req.topP < 1)
            body["top_p"] = req.topP;

        QJsonArray msgArr;
        for (const auto& m : req.messages) {
            QJsonObject msg;
            msg["role"] = m.role;
            msg["content"] = m.content;
            msgArr.append(msg);
        }
        body["messages"] = msgArr;
        if (req.stream) body["stream"] = true;
    }
    return body;
}

// ============================================================
//  响应解析
// ============================================================
GenerationResult LLMClient::parseResponse(const QByteArray& data)
{
    GenerationResult result;
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (err.error != QJsonParseError::NoError) {
        result.errorMessage = "JSON 解析失败: " + err.errorString();
        return result;
    }
    QJsonObject obj = doc.object();

    // 检查错误
    if (obj.contains("error")) {
        QJsonObject errObj = obj["error"].toObject();
        result.errorMessage = errObj["message"].toString();
        if (result.errorMessage.isEmpty())
            result.errorMessage = errObj["type"].toString();
        return result;
    }

    // OpenAI 格式
    if (obj.contains("choices")) {
        QJsonArray choices = obj["choices"].toArray();
        if (!choices.isEmpty()) {
            QJsonObject choice = choices[0].toObject();
            QJsonObject message = choice["message"].toObject();
            result.output = message["content"].toString();
            result.success = true;
        }
        if (obj.contains("usage")) {
            QJsonObject usage = obj["usage"].toObject();
            result.inputTokens = usage["prompt_tokens"].toInt();
            result.outputTokens = usage["completion_tokens"].toInt();
        }
        return result;
    }

    // Anthropic 格式
    if (obj.contains("content")) {
        QJsonArray content = obj["content"].toArray();
        QString text;
        for (const auto& c : content) {
            QJsonObject block = c.toObject();
            if (block["type"].toString() == "text")
                text += block["text"].toString();
        }
        result.output = text;
        result.success = true;
        if (obj.contains("usage")) {
            QJsonObject usage = obj["usage"].toObject();
            result.inputTokens = usage["input_tokens"].toInt();
            result.outputTokens = usage["output_tokens"].toInt();
        }
        return result;
    }

    result.errorMessage = "未知响应格式";
    return result;
}

QString LLMClient::parseStreamChunk(const QByteArray& data)
{
    QString text;
    QString raw = QString::fromUtf8(data);
    QStringList lines = raw.split('\n', Qt::SkipEmptyParts);
    for (const QString& line : lines) {
        QString trimmed = line.trimmed();
        if (!trimmed.startsWith("data:")) continue;
        QString jsonStr = trimmed.mid(5).trimmed();
        if (jsonStr == "[DONE]") continue;

        QJsonParseError err;
        QJsonDocument doc = QJsonDocument::fromJson(jsonStr.toUtf8(), &err);
        if (err.error != QJsonParseError::NoError) continue;
        QJsonObject obj = doc.object();

        // OpenAI 流式
        if (obj.contains("choices")) {
            QJsonArray choices = obj["choices"].toArray();
            if (!choices.isEmpty()) {
                QJsonObject delta = choices[0].toObject()["delta"].toObject();
                if (delta.contains("content"))
                    text += delta["content"].toString();
            }
        }
        // Anthropic 流式
        else if (obj["type"].toString() == "content_block_delta") {
            QJsonObject delta = obj["delta"].toObject();
            if (delta["type"].toString() == "text_delta")
                text += delta["text"].toString();
        }
    }
    return text;
}

// ============================================================
//  同步生成 (仅用于工作线程)
// ============================================================
GenerationResult LLMClient::generate(const GenerationRequest& req)
{
    GenerationResult result;
    if (!isConfigured()) {
        result.errorMessage = "LLM 未配置：请先在设置页面填写 API Key 和 Base URL";
        return result;
    }

    applyProxy();

    QString endpoint = (m_provider == "anthropic") ? "messages" : "chat/completions";
    QNetworkRequest request = buildRequest(endpoint);
    QJsonObject body = buildRequestBody(req);

    for (int attempt = 0; attempt <= m_retryCount; ++attempt) {
        QElapsedTimer timer;
        timer.start();

        QNetworkReply* reply = m_nam->post(request,
            QJsonDocument(body).toJson(QJsonDocument::Compact));

        QEventLoop loop;
        QTimer timeoutTimer;
        timeoutTimer.setSingleShot(true);
        connect(&timeoutTimer, &QTimer::timeout, &loop, [&]() {
            reply->abort();
            loop.quit();
        });
        connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        timeoutTimer.start(m_timeoutSec * 1000);
        loop.exec();

        result.durationMs = timer.elapsed();

        if (reply->error() == QNetworkReply::NoError) {
            QByteArray data = reply->readAll();
            reply->deleteLater();
            result = parseResponse(data);
            result.durationMs = timer.elapsed();
            return result;
        }

        int httpCode = reply->attribute(
            QNetworkRequest::HttpStatusCodeAttribute).toInt();
        bool shouldRetry = (attempt < m_retryCount) &&
            (reply->error() == QNetworkReply::UnknownNetworkError ||
             reply->error() == QNetworkReply::TemporaryNetworkFailureError ||
             reply->error() == QNetworkReply::RemoteHostClosedError ||
             reply->error() == QNetworkReply::OperationCanceledError ||
             (httpCode >= 500 && httpCode < 600));

        if (shouldRetry) {
            qWarning() << "同步请求失败 (attempt" << attempt << "), HTTP"
                       << httpCode << ":" << reply->errorString() << "— 将重试";
            reply->deleteLater();
            // 指数退避: 500ms * (attempt+1)
            QThread::msleep(static_cast<unsigned long>(500 * (attempt + 1)));
            continue;
        }

        result.errorMessage = "网络错误: " + reply->errorString();
        reply->deleteLater();
        return result;
    }

    return result;
}

// ============================================================
//  异步生成
// ============================================================
void LLMClient::generateAsync(const GenerationRequest& req)
{
    // 先取消进行中的请求
    if (!m_currentReply.isNull()) {
        QNetworkReply* old = m_currentReply;
        // 清空 m_currentReply, 让旧 reply 的 finished 处理器检测到
        // replyPtr != m_currentReply 从而静默清理 (不发出取消信号)
        m_currentReply = nullptr;
        old->abort();
    }

    if (!isConfigured()) {
        GenerationResult r;
        r.errorMessage = "LLM 未配置：请先在设置页面填写 API Key 和 Base URL";
        emit generationFailed(r.errorMessage);
        emit generationFinished(r);
        return;
    }

    applyProxy();

    emit generationStarted();

    executeAsync(req, 0);
}

void LLMClient::executeAsync(const GenerationRequest& req, int attempt)
{
    QString endpoint = (m_provider == "anthropic") ? "messages" : "chat/completions";
    QNetworkRequest request = buildRequest(endpoint);
    QJsonObject body = buildRequestBody(req);

    QNetworkReply* reply = m_nam->post(request,
        QJsonDocument(body).toJson(QJsonDocument::Compact));
    m_currentReply = reply;

    // ---- 共享状态: 跨越 readyRead 与 finished 的生命周期 ----
    // accumulated: 已解析的流式文本
    auto accumulated = QSharedPointer<QString>::create();
    // rawData: 原始累积字节 (非流式响应在 readyRead 中被消费后仍可解析)
    auto rawData = QSharedPointer<QByteArray>::create();
    // timer: 计时器
    auto timer = QSharedPointer<QElapsedTimer>::create();
    timer->start();
    // timedOut: 区分超时 abort 与用户主动 cancel
    auto timedOut = QSharedPointer<bool>::create(false);

    QPointer<QNetworkReply> replyPtr = reply;

    // ---- 超时定时器 ----
    QTimer* timeoutTimer = new QTimer(this);
    timeoutTimer->setSingleShot(true);
    connect(timeoutTimer, &QTimer::timeout, this, [replyPtr, timedOut]() {
        *timedOut = true;
        if (!replyPtr.isNull())
            replyPtr->abort();
    });
    timeoutTimer->start(m_timeoutSec * 1000);

    // ---- 流式数据到达 ----
    connect(reply, &QNetworkReply::readyRead, this,
            [this, replyPtr, accumulated, rawData]() {
        if (replyPtr.isNull()) return;
        QByteArray chunk = replyPtr->readAll();
        if (chunk.isEmpty()) return;
        *rawData += chunk;
        QString text = parseStreamChunk(chunk);
        if (!text.isEmpty()) {
            *accumulated += text;
            emit chunkReceived(text);
        }
    });

    // ---- 请求完成 ----
    connect(reply, &QNetworkReply::finished, this,
            [this, replyPtr, req, attempt, accumulated, rawData, timer,
             timedOut, timeoutTimer]() {
        // 停止并删除超时定时器
        if (timeoutTimer) {
            timeoutTimer->stop();
            timeoutTimer->deleteLater();
        }

        // 若此 reply 已被新请求取代, 静默清理不发信号
        if (replyPtr != m_currentReply) {
            if (!replyPtr.isNull())
                replyPtr->deleteLater();
            return;
        }

        GenerationResult result;
        result.durationMs = timer->elapsed();

        if (replyPtr.isNull()) {
            result.errorMessage = "请求被意外中断";
            m_currentReply = nullptr;
            emit generationFailed(result.errorMessage);
            emit generationFinished(result);
            return;
        }

        QNetworkReply* r = replyPtr.data();

        // ---- 取消 / 超时 ----
        if (r->error() == QNetworkReply::OperationCanceledError) {
            if (*timedOut) {
                // 超时
                result.errorMessage = QString("请求超时 (%1 秒)").arg(m_timeoutSec);
                r->deleteLater();
                m_currentReply = nullptr;
                emit generationFailed(result.errorMessage);
                emit generationFinished(result);
                return;
            }
            // 用户主动取消
            if (!accumulated->isEmpty()) {
                // 已有部分文本, 作为成功结果输出
                result.output = *accumulated;
                result.success = true;
                r->deleteLater();
                m_currentReply = nullptr;
                emit generationFinished(result);
                return;
            }
            // 无文本, 发出取消信号
            result.errorMessage = "请求已取消";
            r->deleteLater();
            m_currentReply = nullptr;
            emit generationCancelled();
            emit generationFinished(result);
            return;
        }

        // ---- 错误处理: 5xx 或网络错误时重试 ----
        if (r->error() != QNetworkReply::NoError) {
            int httpCode = r->attribute(
                QNetworkRequest::HttpStatusCodeAttribute).toInt();
            bool shouldRetry = (attempt < m_retryCount) &&
                (r->error() == QNetworkReply::UnknownNetworkError ||
                 r->error() == QNetworkReply::TemporaryNetworkFailureError ||
                 r->error() == QNetworkReply::RemoteHostClosedError ||
                 (httpCode >= 500 && httpCode < 600));

            if (shouldRetry) {
                qWarning() << "异步请求失败 (attempt" << attempt << "), HTTP"
                           << httpCode << ":" << r->errorString() << "— 将重试";
                r->deleteLater();
                m_currentReply = nullptr;

                // 指数退避: 500ms * (attempt+1)
                QTimer::singleShot(500 * (attempt + 1), this,
                    [this, req, attempt]() {
                        executeAsync(req, attempt + 1);
                    });
                return;
            }

            result.errorMessage = "网络错误: " + r->errorString();
            r->deleteLater();
            m_currentReply = nullptr;
            emit generationFailed(result.errorMessage);
            emit generationFinished(result);
            return;
        }

        // ---- 成功 ----
        QByteArray data = r->readAll();
        if (!accumulated->isEmpty()) {
            // 流式响应: 使用已累积的文本
            result.output = *accumulated;
            result.success = true;
        } else {
            // 非流式响应: 从原始数据解析
            // rawData 在 readyRead 中累积; 若未触发 readyRead 则用 readAll
            QByteArray fullData = rawData->isEmpty() ? data : *rawData;
            result = parseResponse(fullData);
            result.durationMs = timer->elapsed();
        }

        r->deleteLater();
        m_currentReply = nullptr;

        if (result.success) {
            emit generationFinished(result);
        } else {
            emit generationFailed(result.errorMessage);
            emit generationFinished(result);
        }
    });
}

// ============================================================
//  测试连接
// ============================================================
void LLMClient::testConnection(std::function<void(bool, const QString&)> callback)
{
    if (!isConfigured()) {
        callback(false, "未配置 API Key 或 Base URL");
        return;
    }

    applyProxy();

    GenerationRequest req;
    req.model = "gpt-4o-mini";
    req.maxTokens = 10;
    req.temperature = 0.0;
    req.stream = false;
    req.messages.append(ChatMessage{"user", "Hi"});

    // 使用最简请求测试
    QString endpoint = (m_provider == "anthropic") ? "messages" : "chat/completions";
    QNetworkRequest request = buildRequest(endpoint);
    QJsonObject body = buildRequestBody(req);

    QNetworkReply* reply = m_nam->post(request,
        QJsonDocument(body).toJson(QJsonDocument::Compact));

    connect(reply, &QNetworkReply::finished, this, [reply, callback]() {
        if (reply->error() == QNetworkReply::NoError) {
            QByteArray data = reply->readAll();
            QJsonDocument doc = QJsonDocument::fromJson(data);
            QJsonObject obj = doc.object();
            if (obj.contains("error")) {
                QJsonObject errObj = obj["error"].toObject();
                callback(false, "认证成功但返回错误: " + errObj["message"].toString());
            } else {
                callback(true, "连接成功");
            }
        } else {
            int code = reply->attribute(
                QNetworkRequest::HttpStatusCodeAttribute).toInt();
            QString msg = reply->errorString();
            if (code == 401) msg = "API Key 无效或已过期";
            else if (code == 404) msg = "端点不存在，请检查 Base URL";
            else if (code == 429) msg = "请求频率超限";
            callback(false, QString("HTTP %1: %2").arg(code).arg(msg));
        }
        reply->deleteLater();
    });
}

// ============================================================
//  S-35: 动态获取可用模型列表
// ============================================================
void LLMClient::fetchModels(std::function<void(bool, const QStringList&, const QString&)> callback)
{
    if (!isConfigured()) {
        callback(false, {}, QStringLiteral("未配置 API Key 或 Base URL"));
        return;
    }

    QNetworkRequest req = buildRequest("models");

    QNetworkReply* reply = m_nam->get(req);

    QObject::connect(reply, &QNetworkReply::finished, [reply, callback, this]() {
        if (reply->error() == QNetworkReply::NoError) {
            QByteArray data = reply->readAll();
            QJsonParseError parseError;
            QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);

            if (parseError.error != QJsonParseError::NoError) {
                callback(false, {}, QStringLiteral("JSON 解析失败: ") + parseError.errorString());
                reply->deleteLater();
                return;
            }

            QStringList modelIds;

            // OpenAI 格式: { "data": [ { "id": "gpt-4", ... }, ... ] }
            QJsonObject root = doc.object();
            if (root.contains("data") && root["data"].isArray()) {
                QJsonArray arr = root["data"].toArray();
                for (const auto& val : arr) {
                    QJsonObject obj = val.toObject();
                    if (obj.contains("id")) {
                        modelIds.append(obj["id"].toString());
                    }
                }
            }
            // Anthropic 格式: { "data": [ { "id": "claude-3-opus", ... } ] }
            // 同上处理

            if (modelIds.isEmpty() && root.contains("models") && root["models"].isArray()) {
                QJsonArray arr2 = root["models"].toArray();
                for (const auto& val : arr2) {
                    if (val.isString()) {
                        modelIds.append(val.toString());
                    } else if (val.isObject()) {
                        QJsonObject obj = val.toObject();
                        if (obj.contains("id")) modelIds.append(obj["id"].toString());
                        else if (obj.contains("name")) modelIds.append(obj["name"].toString());
                    }
                }
            }

            emit modelsReceived(modelIds);
            callback(true, modelIds, QString());
        } else {
            int code = reply->attribute(
                QNetworkRequest::HttpStatusCodeAttribute).toInt();
            QString msg = reply->errorString();
            if (code == 401) msg = QStringLiteral("API Key 无效");
            else if (code == 404) msg = QStringLiteral("端点不支持模型列表查询");
            callback(false, {}, QStringLiteral("HTTP %1: %2").arg(code).arg(msg));
        }
        reply->deleteLater();
    });
}
