// ============================================================
//  AppContext.cpp — 全局应用上下文实现
// ============================================================

#include "AppContext.h"
#include "ConfigManager.h"
#include "DatabaseManager.h"
#include "PromptService.h"
#include "SecurityService.h"
#include "ExportService.h"
#include "SearchService.h"
#include "NotificationService.h"
#include "BatchProcessor.h"
#include "Logger.h"
#include "ErrorHandler.h"
#include "DataCache.h"
#include "SecurityRuleManager.h"
#include "RecommendationEngine.h"
#include "ScheduledTaskService.h"
#include "ABTestService.h"
#include "UpdateService.h"

#include <QDebug>

AppContext& AppContext::instance()
{
    static AppContext s;
    return s;
}

AppContext::AppContext()
{
}

bool AppContext::initialize()
{
    // 1. 配置管理器
    m_config = &ConfigManager::instance();

    // F-07: 初始化 Logger
    auto& logger = Logger::instance();
    logger.initialize();
    logger.setLevelFromString(m_config->advanced().logLevel);
    logger.info("AppContext", QStringLiteral("应用启动"));

    // 更新服务：清理上次更新遗留的 .old 备份 + 半成品 .part 文件
    logger.info("AppContext", QStringLiteral("[DIAG] 更新服务初始化前"));
    auto* updater = UpdateService::instance();
    // GitHub Releases 发布源（全量文件 + 原地替换更新）
    updater->setReleaseFeed(QStringLiteral("Quantum-and-photon/prompt-gen-tool"));
    updater->setAssetName(QStringLiteral("PromptGenTool.exe"));
    updater->initialize();
    logger.info("AppContext", QStringLiteral("[DIAG] 更新服务初始化后"));

    // L-16: 错误处理中心
    // ErrorHandler 不需要初始化，单例直接使用

    // 2. 数据库
    logger.info("AppContext", QStringLiteral("[DIAG] 数据库初始化前"));
    m_db = &DatabaseManager::instance();
    if (!m_db->initialize()) {
        qWarning() << "[AppContext] 数据库初始化失败";
        return false;
    }
    logger.info("AppContext", QStringLiteral("[DIAG] 数据库初始化后"));

    // 首次启动写入种子数据（角色/标签/分类/模板/变量）
    m_db->seedIfEmpty();
    logger.info("AppContext", QStringLiteral("[DIAG] 种子数据后"));

    // 3. LLM 客户端
    m_llm = &LLMClient::instance();
    auto pc = m_config->providerConfig();
    m_llm->setProvider(pc.provider);
    m_llm->setApiKey(pc.apiKey);
    m_llm->setBaseUrl(pc.baseUrl);
    m_llm->setTimeout(m_config->modelParams().timeoutSec);
    auto adv = m_config->advanced();
    m_llm->setRetryCount(adv.retryCount);
    m_llm->setProxy(adv.useProxy, adv.proxyHost, adv.proxyPort);
    logger.info("AppContext", QStringLiteral("[DIAG] LLM客户端后"));

    // 4. 业务服务层
    m_promptSvc   = &PromptService::instance();
    m_securitySvc = &SecurityService::instance();
    m_exportSvc   = &ExportService::instance();
    m_searchSvc   = &SearchService::instance();
    m_notifSvc    = &NotificationService::instance();
    m_batchProc   = &BatchProcessor::instance();
    logger.info("AppContext", QStringLiteral("[DIAG] 业务服务层后"));

    // 5. 初始化扩展服务（单例构造时自动加载持久化数据）
    logger.info("AppContext", QStringLiteral("[DIAG] 扩展服务前"));
    // S-15: 安全规则管理器（构造时加载规则 + 写入默认规则）
    SecurityRuleManager::instance();
    logger.info("AppContext", QStringLiteral("[DIAG] SecurityRuleManager后"));
    // C-10: 智能推荐引擎（按需查询数据库，无需预加载）
    RecommendationEngine::instance();
    logger.info("AppContext", QStringLiteral("[DIAG] RecommendationEngine后"));
    // C-11: 定时任务服务（构造时加载任务 + 启动每分钟检查定时器）
    ScheduledTaskService::instance();
    logger.info("AppContext", QStringLiteral("[DIAG] ScheduledTaskService后"));
    // C-08: A/B 测试服务（构造时加载已保存的测试）
    ABTestService::instance();
    logger.info("AppContext", QStringLiteral("[DIAG] ABTestService后"));

    wireSignals();
    logger.info("AppContext", QStringLiteral("[DIAG] wireSignals后"));
    qDebug() << "[AppContext] 所有子系统初始化完成";
    return true;
}

void AppContext::wireSignals()
{
    // 数据库变更 → 转发细分信号
    connect(m_db, &DatabaseManager::dataChanged, this, [this]() {
        emit promptsChanged();
        emit rolesChanged();
        emit tagsChanged();
        emit templatesChanged();
        emit variablesChanged();
        emit generationHistoryChanged();
    });

    // D-05: 数据变更时清除缓存
    connect(m_db, &DatabaseManager::dataChanged, this, [this]() {
        // DataCache 自动通过 dataChanged 信号失效，无需额外代码
    });

    // 配置变更 → 同步 LLM 客户端
    connect(m_config, &ConfigManager::configSaved, this, [this]() {
        auto pc = m_config->providerConfig();
        m_llm->setProvider(pc.provider);
        m_llm->setApiKey(pc.apiKey);
        m_llm->setBaseUrl(pc.baseUrl);
        m_llm->setTimeout(m_config->modelParams().timeoutSec);
        auto adv = m_config->advanced();
        m_llm->setRetryCount(adv.retryCount);
        m_llm->setProxy(adv.useProxy, adv.proxyHost, adv.proxyPort);
        emit configChanged();
    });

    // LLM 信号转发
    connect(m_llm, &LLMClient::generationStarted,  this, &AppContext::llmStarted);
    connect(m_llm, &LLMClient::chunkReceived,      this, &AppContext::llmChunkReceived);
    connect(m_llm, &LLMClient::generationFinished, this, &AppContext::llmFinished);
    connect(m_llm, &LLMClient::generationFailed,   this, &AppContext::llmFailed);
}

// ---- 便捷方法 ----
QList<Role> AppContext::allRoles()      { return m_db ? m_db->allRoles() : QList<Role>{}; }
QList<Tag> AppContext::allTags()        { return m_db ? m_db->allTags() : QList<Tag>{}; }
QList<Template> AppContext::allTemplates() { return m_db ? m_db->allTemplates() : QList<Template>{}; }
QList<Variable> AppContext::allVariables() { return m_db ? m_db->allVariables() : QList<Variable>{}; }
