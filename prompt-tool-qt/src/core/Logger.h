#pragma once

// ============================================================
//  Logger.h — 日志框架 (D-01)
//  单例：按级别过滤，写入文件 + 控制台，内存缓冲供 API 日志页
// ============================================================

#include <QObject>
#include <QString>
#include <QFile>
#include <QTextStream>
#include <QDateTime>
#include <QMutex>
#include <QList>

class Logger : public QObject
{
    Q_OBJECT
public:
    enum Level { DEBUG = 0, INFO = 1, WARNING = 2, ERROR = 3, CRITICAL = 4 };

    static Logger& instance();

    void initialize(const QString& logDir = QString());
    void setLevel(Level level);
    Level level() const { return m_level; }
    void setLevelFromString(const QString& levelStr);
    QString levelToString(Level level) const;

    void debug(const QString& category, const QString& message);
    void info(const QString& category, const QString& message);
    void warning(const QString& category, const QString& message);
    void error(const QString& category, const QString& message);
    void critical(const QString& category, const QString& message);

    // Convenience methods (category = "General")
    void debug(const QString& message) { debug("General", message); }
    void info(const QString& message) { info("General", message); }
    void warning(const QString& message) { warning("General", message); }
    void error(const QString& message) { error("General", message); }
    void critical(const QString& message) { critical("General", message); }

    // Get recent log entries (for API Logs page)
    struct LogEntry {
        QDateTime timestamp;
        Level level;
        QString category;
        QString message;
    };

    QList<LogEntry> recentEntries(int count = 100) const;
    QList<LogEntry> entriesByLevel(Level minLevel, int count = 100) const;

    // Clear log file
    void clear();

    // Get log file path
    QString logFilePath() const { return m_filePath; }

signals:
    void logAdded(const LogEntry& entry);

private:
    Logger();
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    void write(Level level, const QString& category, const QString& message);
    QString formatMessage(Level level, const QString& category, const QString& message) const;
    void rotateIfNeeded();

    Level m_level = INFO;
    QString m_logDir;
    QString m_filePath;
    QFile m_file;
    mutable QMutex m_mutex;
    QList<LogEntry> m_buffer; // In-memory buffer for recent entries
    static const int MAX_BUFFER = 1000;
};

Q_DECLARE_METATYPE(Logger::LogEntry)
