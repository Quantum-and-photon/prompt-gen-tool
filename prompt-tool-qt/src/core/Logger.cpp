// ============================================================
//  Logger.cpp — 日志框架实现 (D-01)
//  写入文件 + 控制台，按级别过滤，线程安全，内存缓冲
// ============================================================

#include "Logger.h"

#include <QStandardPaths>
#include <QDir>
#include <QDate>
#include <QMutexLocker>
#include <QDebug>
#include <QTextStream>

// ============================================================
//  单例
// ============================================================

Logger& Logger::instance()
{
    static Logger s;
    return s;
}

Logger::Logger()
    : QObject()
{
    qRegisterMetaType<LogEntry>("Logger::LogEntry");
}

// ============================================================
//  初始化
// ============================================================

void Logger::initialize(const QString& logDir)
{
    QMutexLocker locker(&m_mutex);

    if (logDir.isEmpty()) {
        m_logDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/logs";
    } else {
        m_logDir = logDir;
    }

    QDir().mkpath(m_logDir);

    QDate today = QDate::currentDate();
    m_filePath = m_logDir + "/promptool_" + today.toString("yyyyMMdd") + ".log";

    if (m_file.isOpen())
        m_file.close();
    m_file.setFileName(m_filePath);
    if (!m_file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        qDebug() << "[Logger] Failed to open log file:" << m_filePath << m_file.errorString();
    } else {
        qDebug() << "[Logger] Initialized, log file:" << m_filePath;
    }
}

// ============================================================
//  级别设置
// ============================================================

void Logger::setLevel(Level level)
{
    QMutexLocker locker(&m_mutex);
    m_level = level;
}

void Logger::setLevelFromString(const QString& levelStr)
{
    QString s = levelStr.toUpper().trimmed();
    Level newLevel = INFO;

    if (s == "DEBUG")
        newLevel = DEBUG;
    else if (s == "INFO")
        newLevel = INFO;
    else if (s == "WARNING" || s == "WARN")
        newLevel = WARNING;
    else if (s == "ERROR" || s == "ERR")
        newLevel = ERROR;
    else if (s == "CRITICAL" || s == "FATAL")
        newLevel = CRITICAL;
    else
        newLevel = INFO;

    QMutexLocker locker(&m_mutex);
    m_level = newLevel;
}

QString Logger::levelToString(Level level) const
{
    switch (level) {
    case DEBUG:    return "DEBUG";
    case INFO:     return "INFO";
    case WARNING:  return "WARNING";
    case ERROR:    return "ERROR";
    case CRITICAL: return "CRITICAL";
    }
    return "INFO";
}

// ============================================================
//  日志级别方法
// ============================================================

void Logger::debug(const QString& category, const QString& message)
{
    write(DEBUG, category, message);
}

void Logger::info(const QString& category, const QString& message)
{
    write(INFO, category, message);
}

void Logger::warning(const QString& category, const QString& message)
{
    write(WARNING, category, message);
}

void Logger::error(const QString& category, const QString& message)
{
    write(ERROR, category, message);
}

void Logger::critical(const QString& category, const QString& message)
{
    write(CRITICAL, category, message);
}

// ============================================================
//  核心：写入
// ============================================================

void Logger::rotateIfNeeded()
{
    // 已在 m_mutex 保护下调用
    QDate today = QDate::currentDate();
    QString expectedPath = m_logDir + "/promptool_" + today.toString("yyyyMMdd") + ".log";

    if (expectedPath != m_filePath) {
        // 日期变更 → 日轮转
        if (m_file.isOpen())
            m_file.close();
        m_filePath = expectedPath;
        m_file.setFileName(m_filePath);
        if (!m_file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
            qDebug() << "[Logger] Failed to rotate log file:" << m_filePath;
        }
    }

    // 确保文件已打开
    if (!m_file.isOpen()) {
        m_file.setFileName(m_filePath);
        m_file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);
    }
}

void Logger::write(Level level, const QString& category, const QString& message)
{
    LogEntry entry;
    entry.timestamp = QDateTime::currentDateTime();
    entry.level = level;
    entry.category = category;
    entry.message = message;

    QString formatted;
    bool shouldEmit = false;

    {
        QMutexLocker locker(&m_mutex);

        // 级别过滤
        if (level < m_level)
            return;
        shouldEmit = true;

        formatted = formatMessage(level, category, message);

        // 日轮转检查
        rotateIfNeeded();

        // 写入文件
        if (m_file.isOpen()) {
            QTextStream stream(&m_file);
            stream.setEncoding(QStringConverter::Utf8);
            stream << formatted << "\n";
            stream.flush();
        }

        // 内存缓冲
        m_buffer.append(entry);
        while (m_buffer.size() > MAX_BUFFER)
            m_buffer.removeFirst();
    }

    // 控制台输出（锁外，避免递归）
    qDebug().noquote() << formatted;

    // 发送信号（锁外，避免死锁）
    if (shouldEmit)
        emit logAdded(entry);
}

QString Logger::formatMessage(Level level, const QString& category, const QString& message) const
{
    return QString("[%1] [%2] [%3] %4")
        .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz"))
        .arg(levelToString(level))
        .arg(category)
        .arg(message);
}

// ============================================================
//  查询
// ============================================================

QList<Logger::LogEntry> Logger::recentEntries(int count) const
{
    QMutexLocker locker(&m_mutex);

    QList<LogEntry> result;
    int start = m_buffer.size() - count;
    if (start < 0)
        start = 0;
    for (int i = start; i < m_buffer.size(); ++i)
        result.append(m_buffer[i]);
    return result;
}

QList<Logger::LogEntry> Logger::entriesByLevel(Level minLevel, int count) const
{
    QMutexLocker locker(&m_mutex);

    QList<LogEntry> result;
    // 从最新往回找
    for (int i = m_buffer.size() - 1; i >= 0 && result.size() < count; --i) {
        if (m_buffer[i].level >= minLevel)
            result.prepend(m_buffer[i]);
    }
    return result;
}

// ============================================================
//  清空
// ============================================================

void Logger::clear()
{
    QMutexLocker locker(&m_mutex);

    m_buffer.clear();

    if (m_file.isOpen()) {
        m_file.close();
        m_file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text);
    }

    qDebug() << "[Logger] Log cleared";
}
