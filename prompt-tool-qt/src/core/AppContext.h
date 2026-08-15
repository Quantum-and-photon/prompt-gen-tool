#pragma once

// ============================================================
//  AppContext.h — 全局应用上下文
//  单例：持有 ConfigManager / DatabaseManager / LLMClient
//  信号中枢：组件间解耦通信
// ============================================================

#include <QObject>
#include <QString>
#include "DataModels.h"
#include "LLMClient.h"

class ConfigManager;
class DatabaseManager;
class LLMClient;
class PromptService;
class SecurityService;
class ExportService;
class SearchService;
class NotificationService;
class BatchProcessor;

class AppContext : public QObject
{
    Q_OBJECT
public:
    static AppContext& instance();

    // 初始化所有子系统
    bool initialize();

    // 子系统访问
    ConfigManager*       config()        { return m_config; }
    DatabaseManager*     database()      { return m_db; }
    LLMClient*           llm()           { return m_llm; }
    PromptService*       promptService() { return m_promptSvc; }
    SecurityService*     securityService(){ return m_securitySvc; }
    ExportService*       exportService() { return m_exportSvc; }
    SearchService*       searchService() { return m_searchSvc; }
    NotificationService* notificationService(){ return m_notifSvc; }
    BatchProcessor*      batchProcessor(){ return m_batchProc; }

    // 当前会话状态
    QString currentPromptId() const { return m_currentPromptId; }
    void setCurrentPromptId(const QString& id) { m_currentPromptId = id; }

    QString currentModelId() const { return m_currentModelId; }
    void setCurrentModelId(const QString& id) { m_currentModelId = id; }

    // 便捷方法
    QList<Role> allRoles();
    QList<Tag> allTags();
    QList<Template> allTemplates();
    QList<Variable> allVariables();

signals:
    // 数据变更信号
    void promptsChanged();
    void rolesChanged();
    void tagsChanged();
    void templatesChanged();
    void variablesChanged();
    void generationHistoryChanged();

    // 配置变更信号
    void configChanged();

    // LLM 状态信号（转发）
    void llmStarted();
    void llmChunkReceived(const QString& chunk);
    void llmFinished(const GenerationResult& result);
    void llmFailed(const QString& error);

private:
    AppContext();
    AppContext(const AppContext&) = delete;
    AppContext& operator=(const AppContext&) = delete;

    ConfigManager*       m_config      = nullptr;
    DatabaseManager*     m_db          = nullptr;
    LLMClient*           m_llm         = nullptr;
    PromptService*       m_promptSvc   = nullptr;
    SecurityService*     m_securitySvc = nullptr;
    ExportService*       m_exportSvc   = nullptr;
    SearchService*       m_searchSvc   = nullptr;
    NotificationService* m_notifSvc    = nullptr;
    BatchProcessor*      m_batchProc   = nullptr;

    QString m_currentPromptId;
    QString m_currentModelId;

    void wireSignals();
};
