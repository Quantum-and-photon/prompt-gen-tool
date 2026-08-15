#pragma once

// ============================================================
//  SecurityService.h — 安全检测引擎
//  单例：对提示词内容进行多维度安全检测
//  检测项：注入 / 敏感数据 / 越狱 / 提示词泄露 / 有害内容 / 合规
// ============================================================

#include <QObject>
#include <QString>
#include <QList>
#include "DataModels.h"

class SecurityService : public QObject
{
    Q_OBJECT
public:
    static SecurityService& instance();

    // 对原始文本执行全部检测
    SecurityReport checkContent(const QString& content);

    // 对 Prompt 对象执行检测 (便捷封装)
    SecurityReport checkPrompt(const Prompt& p);

    // 根据检测结果列表计算总分
    int calculateScore(const QList<SecurityCheckItem>& items);

signals:
    void checkCompleted(const SecurityReport& report);

private:
    SecurityService();
    SecurityService(const SecurityService&) = delete;
    SecurityService& operator=(const SecurityService&) = delete;

    // 各检测项
    SecurityCheckItem checkInjection(const QString& content);
    SecurityCheckItem checkSensitiveData(const QString& content);
    SecurityCheckItem checkJailbreak(const QString& content);
    SecurityCheckItem checkPromptLeak(const QString& content);
    SecurityCheckItem checkToxicContent(const QString& content);
    SecurityCheckItem checkCompliance(const QString& content);

    // 辅助
    SecurityCheckItem makeItem(const QString& id, const QString& name,
                              const QString& description,
                              SecurityLevel level, int score,
                              const QString& detail, const QString& suggestion);
};
