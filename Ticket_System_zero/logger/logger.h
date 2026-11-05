/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
#ifndef LOGGER_H
#define LOGGER_H

#include <QString>
#include <QFile>
#include <QTextStream>
#include <QDateTime>
#include <QMutex>
#include <QDebug>
#include <QStringList>

// 日志工具类
class Logger
{
public:
    // 初始化日志系统，返回日志文件路径
    static QString initialize();
    
    // 写入日志消息
    static void log(const QString &message);
    
    // 获取日志文件路径
    static QString getLogFilePath();
    
    // 清理日志系统
    static void cleanup();

private:
    static QFile *logFile;
    static QTextStream *logStream;
    static QMutex *mutex;
    static QString logFilePath;
    static bool initialized;
    
    // 获取日志文件路径
    static QString findLogFileLocation();
};

// 辅助类用于流式日志输出（类似qDebug()）
class LogStream {
public:
    LogStream() {}
    ~LogStream() {
        Logger::log(buffer);
    }
    
    template<typename T>
    LogStream &operator<<(const T &value) {
        if (!buffer.isEmpty()) buffer += " ";
        buffer += QString::fromStdString(std::to_string(value));
        return *this;
    }
    
    LogStream &operator<<(const QString &str) {
        if (!buffer.isEmpty()) buffer += " ";
        buffer += str;
        return *this;
    }
    
    LogStream &operator<<(const char *str) {
        if (!buffer.isEmpty()) buffer += " ";
        // 优先尝试UTF-8编码，如果失败则使用本地编码
        buffer += QString::fromUtf8(str);
        return *this;
    }
    
    LogStream &operator<<(int value) {
        if (!buffer.isEmpty()) buffer += " ";
        buffer += QString::number(value);
        return *this;
    }
    
    LogStream &operator<<(qint64 value) {
        if (!buffer.isEmpty()) buffer += " ";
        buffer += QString::number(value);
        return *this;
    }
    
    LogStream &operator<<(double value) {
        if (!buffer.isEmpty()) buffer += " ";
        buffer += QString::number(value);
        return *this;
    }

private:
    QString buffer;
};

// 宏定义：支持流式输出，类似qDebug()
// 使用方式：LOG("消息" << 变量 << 另一个变量);
#define LOG(x) do { \
    LogStream ls; \
    ls << x; \
} while(0)

// 详细调试日志（可选）：在编译时定义 ENABLE_VERBOSE_LOG 以启用
#ifdef ENABLE_VERBOSE_LOG
#define LOGV(x) do { \
    LogStream ls; \
    ls << x; \
} while(0)
#else
#define LOGV(x) do {} while(0)
#endif

#endif // LOGGER_H
