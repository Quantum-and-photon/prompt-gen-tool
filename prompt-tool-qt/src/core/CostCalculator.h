#pragma once

// ============================================================
//  CostCalculator.h — LLM 调用成本计算引擎
//  单例：模型定价注册 / 单次调用成本 / 区间成本 / 货币格式化
// ============================================================

#include <QObject>
#include <QString>
#include <QHash>
#include <QList>
#include <QDateTime>
#include "DataModels.h"

class CostCalculator : public QObject
{
    Q_OBJECT
public:
    static CostCalculator& instance();

    // Calculate cost for a single generation given model and token counts.
    // Returns 0.0 if the model is not registered.
    double calculate(const QString& modelId, int inputTokens, int outputTokens) const;

    // Calculate cost for a GenerationRecord (uses record.modelId, inputTokens, outputTokens).
    double calculate(const GenerationRecord& record) const;

    // Register a model with pricing information.
    void registerModel(const LlmModel& model);

    // Get model by ID. Returns an empty LlmModel if not found.
    LlmModel getModel(const QString& modelId) const;

    // Get all registered models.
    QList<LlmModel> allModels() const;

    // Format cost as currency string.
    // Small amounts (< $1) show 4 decimal places; larger amounts show 2.
    // Examples: "$0.0023", "$0.0001", "$1.50"
    static QString formatCost(double cost, const QString& currency = "USD");

    // Get total cost across all generation records (queries DatabaseManager).
    double totalCost() const;

    // Get cost for a date range (queries generation_records table directly).
    double costInRange(const QDateTime& from, const QDateTime& to) const;

private:
    CostCalculator();
    CostCalculator(const CostCalculator&) = delete;
    CostCalculator& operator=(const CostCalculator&) = delete;

    void loadDefaultModels();

    QHash<QString, LlmModel> m_models;
};
