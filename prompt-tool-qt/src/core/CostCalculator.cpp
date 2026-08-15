// ============================================================
//  CostCalculator.cpp — LLM 调用成本计算引擎实现
//  模型定价注册 / 单次调用成本 / 区间成本 / 货币格式化
// ============================================================

#include "CostCalculator.h"
#include "DatabaseManager.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>

// ============================================================
//  单例
// ============================================================

CostCalculator& CostCalculator::instance()
{
    static CostCalculator s_instance;
    return s_instance;
}

CostCalculator::CostCalculator()
    : QObject()
{
    loadDefaultModels();
    qDebug() << "[CostCalculator] Initialized with" << m_models.size() << "default models";
}

// ============================================================
//  默认模型定价加载
// ============================================================

void CostCalculator::loadDefaultModels()
{
    struct ModelDef {
        QString id;
        QString name;
        QString provider;
        int contextLength;
        double inputPrice;
        double outputPrice;
        QStringList capabilities;
        QString description;
    };

    QList<ModelDef> defs = {
        // OpenAI
        {"gpt-4", "GPT-4", "openai", 128000,
         30.0, 60.0,
         {"text", "vision", "code", "function-calling"},
         "OpenAI GPT-4 — high-capability flagship model"},
        {"gpt-4o", "GPT-4o", "openai", 128000,
         5.0, 15.0,
         {"text", "vision", "code", "function-calling"},
         "OpenAI GPT-4o — multimodal, fast and affordable"},
        {"gpt-4o-mini", "GPT-4o mini", "openai", 128000,
         0.15, 0.60,
         {"text", "vision", "code", "function-calling"},
         "OpenAI GPT-4o mini — small, fast, low-cost"},
        {"gpt-3.5-turbo", "GPT-3.5 Turbo", "openai", 16000,
         0.5, 1.5,
         {"text", "code", "function-calling"},
         "OpenAI GPT-3.5 Turbo — legacy affordable model"},

        // Anthropic
        {"claude-3-5-sonnet", "Claude 3.5 Sonnet", "anthropic", 200000,
         3.0, 15.0,
         {"text", "vision", "code", "function-calling"},
         "Anthropic Claude 3.5 Sonnet — balanced quality and speed"},
        {"claude-3-opus", "Claude 3 Opus", "anthropic", 200000,
         15.0, 75.0,
         {"text", "vision", "code", "function-calling"},
         "Anthropic Claude 3 Opus — highest capability"},
        {"claude-3-haiku", "Claude 3 Haiku", "anthropic", 200000,
         0.25, 1.25,
         {"text", "vision", "code"},
         "Anthropic Claude 3 Haiku — fast and economical"},

        // Google
        {"gemini-1.5-pro", "Gemini 1.5 Pro", "google", 1000000,
         1.25, 5.0,
         {"text", "vision", "code", "function-calling"},
         "Google Gemini 1.5 Pro — ultra-long context"},
        {"gemini-1.5-flash", "Gemini 1.5 Flash", "google", 1000000,
         0.075, 0.3,
         {"text", "vision", "code", "function-calling"},
         "Google Gemini 1.5 Flash — fast, low-cost, long context"},

        // Zhipu / Alibaba (approximate USD pricing)
        {"glm-4", "GLM-4", "custom", 128000,
         0.5, 1.5,
         {"text", "code", "function-calling"},
         "Zhipu GLM-4 — Chinese LLM (approximate USD pricing)"},
        {"qwen-max", "Qwen Max", "custom", 32000,
         0.4, 1.2,
         {"text", "code", "function-calling"},
         "Alibaba Qwen Max — Chinese LLM (approximate USD pricing)"},
    };

    for (const auto& d : defs) {
        LlmModel m;
        m.id = d.id;
        m.name = d.name;
        m.provider = d.provider;
        m.contextLength = d.contextLength;
        m.inputPricePer1M = d.inputPrice;
        m.outputPricePer1M = d.outputPrice;
        m.capabilities = d.capabilities;
        m.description = d.description;
        m.isAvailable = true;
        m_models.insert(m.id, m);
    }
}

// ============================================================
//  成本计算
// ============================================================

double CostCalculator::calculate(const QString& modelId, int inputTokens, int outputTokens) const
{
    auto it = m_models.constFind(modelId);
    if (it == m_models.constEnd()) {
        qDebug() << "[CostCalculator] Model not registered, cost=0:" << modelId;
        return 0.0;
    }

    const LlmModel& model = it.value();
    double cost = (inputTokens / 1000000.0 * model.inputPricePer1M)
                + (outputTokens / 1000000.0 * model.outputPricePer1M);

    return cost;
}

double CostCalculator::calculate(const GenerationRecord& record) const
{
    return calculate(record.modelId, record.inputTokens, record.outputTokens);
}

// ============================================================
//  模型注册与查询
// ============================================================

void CostCalculator::registerModel(const LlmModel& model)
{
    m_models.insert(model.id, model);
    qDebug() << "[CostCalculator] Registered model:" << model.id
             << "input $" << model.inputPricePer1M << "/1M"
             << "output $" << model.outputPricePer1M << "/1M";
}

LlmModel CostCalculator::getModel(const QString& modelId) const
{
    auto it = m_models.constFind(modelId);
    if (it != m_models.constEnd())
        return it.value();
    return LlmModel{};
}

QList<LlmModel> CostCalculator::allModels() const
{
    return m_models.values();
}

// ============================================================
//  货币格式化
// ============================================================

QString CostCalculator::formatCost(double cost, const QString& currency)
{
    QString symbol;
    if (currency == "USD")
        symbol = "$";
    else if (currency == "CNY")
        symbol = "\u00A5";  // ¥
    else
        symbol = currency + " ";

    if (cost < 1.0) {
        // Small amounts: show 4 decimal places
        return QString("%1%2").arg(symbol).arg(cost, 0, 'f', 4);
    } else {
        // Larger amounts: show 2 decimal places
        return QString("%1%2").arg(symbol).arg(cost, 0, 'f', 2);
    }
}

// ============================================================
//  汇总成本查询
// ============================================================

double CostCalculator::totalCost() const
{
    return DatabaseManager::instance().totalCost();
}

double CostCalculator::costInRange(const QDateTime& from, const QDateTime& to) const
{
    // Use the named connection established by DatabaseManager
    QSqlDatabase db = QSqlDatabase::database("promptool");
    if (!db.isOpen()) {
        qWarning() << "[CostCalculator] Database connection not open, cannot query cost range";
        return 0.0;
    }

    QSqlQuery q(db);
    q.prepare("SELECT COALESCE(SUM(cost), 0.0) FROM generation_records "
              "WHERE created_at >= ? AND created_at <= ?");
    q.addBindValue(from.toString(Qt::ISODate));
    q.addBindValue(to.toString(Qt::ISODate));

    if (!q.exec()) {
        qWarning() << "[CostCalculator] costInRange query failed:" << q.lastError().text();
        return 0.0;
    }

    if (q.next()) {
        return q.value(0).toDouble();
    }
    return 0.0;
}
