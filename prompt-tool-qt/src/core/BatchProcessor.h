#pragma once

// ============================================================
//  BatchProcessor.h — 批量处理引擎
//  单例：批量调用 LLM 生成，支持顺序/并行模式
//
//  F-02 修复：
//    使用异步 LLMClient::generateAsync() 替代同步调用，
//    避免阻塞 UI 事件循环。
//    - 顺序模式 (parallel=false)：项间添加可配置延迟，防止 API 速率限制
//    - 并行模式 (parallel=true)：项间无延迟快速连续处理
//    由于 LLMClient 单例仅支持单个并发请求，两种模式均为逐项异步处理；
//    并行模式通过消除项间延迟实现更快的批处理吞吐。
// ============================================================

#include <QObject>
#include <QString>
#include <QList>
#include <QMap>
#include <QSet>
#include "DataModels.h"
#include "LLMClient.h"

struct BatchItem
{
    QString id;
    QString promptId;
    QString userInput;
    QMap<QString, QString> variables;
    GenerationStatus status = GenerationStatus::Pending;
    QString output;
    QString error;
};

struct BatchResult
{
    int total = 0;
    int success = 0;
    int failed = 0;
    int cancelled = 0;
    QList<BatchItem> items;
};

class BatchProcessor : public QObject
{
    Q_OBJECT
public:
    static BatchProcessor& instance();

    // 启动批量处理 (parallel=false 顺序执行带延迟, true 快速连续执行)
    void startBatch(const QList<BatchItem>& items, bool parallel = false);

    // 取消当前批次
    void cancelBatch();

    // 状态查询
    bool isRunning() const;
    int progress() const;  // 0-100

    // ---- 并发控制 ----
    // 因 LLMClient 单例仅支持单个并发请求，实际并发始终为 1。
    // 此接口为未来 LLMClient 支持多并发请求时预留。
    void setMaxConcurrent(int max);
    int maxConcurrent() const;

    // ---- 速率限制 ----
    // 设置顺序模式下项间的延迟（毫秒），用于避免 API 速率限制。
    // 默认 100ms。并行模式下此项被忽略（使用 0 延迟）。
    void setRequestDelay(int ms);
    int requestDelay() const;

signals:
    void batchStarted(int total);
    void itemCompleted(const BatchItem& item);
    void batchCompleted(const BatchResult& result);
    void progressChanged(int percent);

private:
    BatchProcessor();
    BatchProcessor(const BatchProcessor&) = delete;
    BatchProcessor& operator=(const BatchProcessor&) = delete;

    // ---- 批次状态 ----
    QList<BatchItem> m_items;
    QMap<QString, Prompt> m_promptCache;  // 预加载的提示词缓存
    int m_currentIndex = 0;
    bool m_running = false;
    bool m_cancelled = false;
    bool m_parallel = false;
    bool m_requestInFlight = false;  // 当前是否有异步请求在途
    int m_maxConcurrent = 3;
    int m_requestDelay = 100;  // ms
    BatchResult m_result;

    // ---- 当前项的请求上下文（用于结果记录）----
    Prompt m_currentPrompt;
    QString m_currentModelId;
    QString m_currentSystemPrompt;
    QString m_currentRenderedContent;

    // ---- 异步处理流程 ----
    void startNextItem();
    void scheduleNext();
    void finishBatch();
    void cancelRemainingItems();

    // ---- 请求构建（复用 PromptService 的逻辑）----
    GenerationRequest buildRequest(const Prompt& p, const BatchItem& item);
    QString resolveModelId(const Prompt& p);
    QString resolveSystemPrompt(const Prompt& p);
    void recordGeneration(const BatchItem& item, const GenerationResult& result);

private slots:
    void onGenerationFinished(const GenerationResult& result);
};
