#pragma once

// ============================================================
//  ErrorHandler.h — 统一错误处理中心 (L-16 修复)
//  单例：集中收集应用内的信息/警告/错误/致命错误，
//  按严重级别写入日志，并触发对应的 UI 反馈
//  （右下角 Toast 通知 / QMessageBox / NotificationService）
// ============================================================

#include <QObject>
#include <QString>
#include <QWidget>
#include <QPointer>

class ErrorHandler : public QObject
{
    Q_OBJECT
public:
    // 错误严重级别
    enum ErrorSeverity { Info = 0, Warning = 1, Error = 2, Critical = 3 };

    static ErrorHandler& instance();

    // 统一错误报告入口
    void report(const QString& message,
                ErrorSeverity severity = Error,
                const QString& context = QString());

    // 快捷方法
    void reportInfo(const QString& msg);
    void reportWarning(const QString& msg);
    void reportError(const QString& msg);
    void reportCritical(const QString& msg);

    // 设置 Toast 通知的父窗口（用于定位右下角 Toast）
    void setToastParent(QWidget* parent);

signals:
    // 错误已上报：消息内容 + 严重级别(int)
    void errorReported(const QString& message, int severity);
    // 通知已展示：标题 + 消息
    void notificationShown(const QString& title, const QString& message);

private:
    ErrorHandler();
    ErrorHandler(const ErrorHandler&) = delete;
    ErrorHandler& operator=(const ErrorHandler&) = delete;

    // 在父窗口右下角显示非阻塞 Toast 通知
    void showToast(const QString& message, ErrorSeverity severity);
    // 严重级别对应的标题文字
    QString titleFor(ErrorSeverity severity) const;

    QPointer<QWidget> m_toastParent;
};
