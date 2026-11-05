/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
#include "logger.h"
#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

// 静态成员变量定义
QFile *Logger::logFile = nullptr;
QTextStream *Logger::logStream = nullptr;
QMutex *Logger::mutex = nullptr;
QString Logger::logFilePath = QString();
bool Logger::initialized = false;

QString Logger::initialize()
{
    if (initialized) {
        return logFilePath;
    }
    
    // 创建互斥锁
    if (!mutex) {
        mutex = new QMutex();
    }
    
    mutex->lock();
    
    try {
        // 查找日志文件位置
        logFilePath = findLogFileLocation();
        
        // 检查文件是否存在及是否有BOM
        bool isNewFile = !QFile::exists(logFilePath);
        bool hasBOM = false;
        
        if (!isNewFile) {
            // 检查现有文件是否已经有BOM
            QFile checkFile(logFilePath);
            if (checkFile.open(QIODevice::ReadOnly)) {
                QByteArray header = checkFile.read(3);
                checkFile.close();
                if (header.size() >= 3 && 
                    static_cast<unsigned char>(header[0]) == 0xEF &&
                    static_cast<unsigned char>(header[1]) == 0xBB &&
                    static_cast<unsigned char>(header[2]) == 0xBF) {
                    hasBOM = true;
                }
            }
        }
        
        // 创建日志文件对象
        logFile = new QFile(logFilePath);
        
        // 如果文件没有BOM，需要先添加BOM
        // 对于新文件，直接写入BOM；对于旧文件，如果缺少BOM，在文件开头插入BOM
        if (!hasBOM) {
            if (isNewFile) {
                // 新文件：先以写入模式打开，写入BOM，然后关闭
                if (logFile->open(QIODevice::WriteOnly)) {
                    QByteArray bom;
                    bom.append(static_cast<char>(0xEF));
                    bom.append(static_cast<char>(0xBB));
                    bom.append(static_cast<char>(0xBF));
                    logFile->write(bom);
                    logFile->close();
                }
            } else {
                // 旧文件没有BOM：读取内容，重新写入（添加BOM）
                // 注意：这假设旧内容已经是UTF-8编码，只是缺少BOM标记
                QFile oldFile(logFilePath);
                QByteArray oldContent;
                if (oldFile.open(QIODevice::ReadOnly)) {
                    oldContent = oldFile.readAll();
                    oldFile.close();
                }
                
                // 重新创建文件，写入BOM和旧内容
                if (logFile->open(QIODevice::WriteOnly)) {
                    QByteArray bom;
                    bom.append(static_cast<char>(0xEF));
                    bom.append(static_cast<char>(0xBB));
                    bom.append(static_cast<char>(0xBF));
                    logFile->write(bom);
                    // 直接写入旧内容（假设已经是UTF-8）
                    if (!oldContent.isEmpty()) {
                        logFile->write(oldContent);
                    }
                    logFile->close();
                }
            }
        }
        
        // 以追加模式打开（文本模式）
        if (logFile->open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
            logStream = new QTextStream(logFile);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
            logStream->setCodec("UTF-8");
#else
            logStream->setEncoding(QStringConverter::Encoding::Utf8);
#endif
            
            // 写入日志开始标记（使用UTF-8编码的中文字符）
            *logStream << "\n";
            *logStream << "========================================\n";
            *logStream << QString::fromUtf8("程序启动: ") << QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss") << "\n";
            *logStream << "========================================\n";
            logStream->flush();
            
            initialized = true;
            
            mutex->unlock();
            return logFilePath;
        } else {
            // 如果打开失败，清理
            delete logFile;
            logFile = nullptr;
            mutex->unlock();
            return QString();
        }
    } catch (...) {
        mutex->unlock();
        return QString();
    }
}

QString Logger::findLogFileLocation()
{
    const QString logFileName = "ticket_system_log.txt";

    // 确保目录存在
    auto ensureDir = [](const QString &dirPath) -> bool {
        QDir dir(dirPath);
        return dir.exists() || dir.mkpath(dirPath);
    };
    // 实际写一个临时文件来判断目录是否可写（Program Files 下往往只读）
    auto isWritable = [](const QString &dirPath) -> bool {
        QFile probe(QDir(dirPath).filePath(".write_test"));
        if (!probe.open(QIODevice::WriteOnly)) {
            return false;
        }
        probe.write("x");
        probe.close();
        probe.remove();
        return true;
    };

    // 1) 首选：程序目录下的 logs/（便携版，用户能直接找到日志）
    const QString appDir = QCoreApplication::applicationDirPath();
    const QString portableDir = QDir(appDir).filePath("logs");
    if (ensureDir(portableDir) && isWritable(portableDir)) {
        return QDir(portableDir).filePath(logFileName);
    }

    // 2) 程序目录不可写（例如装在 Program Files）时，放到用户数据目录
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (!dataDir.isEmpty()) {
        const QString appDataLogDir = QDir(dataDir).filePath("logs");
        if (ensureDir(appDataLogDir) && isWritable(appDataLogDir)) {
            return QDir(appDataLogDir).filePath(logFileName);
        }
    }

    // 3) 兜底：系统临时目录
    const QString tempDir = QDir(QDir::tempPath()).filePath("Ticket_System_zero_logs");
    ensureDir(tempDir);
    return QDir(tempDir).filePath(logFileName);
}

void Logger::log(const QString &message)
{
    // 如果没有初始化，先初始化
    if (!initialized) {
        initialize();
    }
    
    // 如果初始化失败，使用qDebug作为后备
    if (!initialized || !logFile || !logStream) {
        qDebug() << message;
        return;
    }
    
    if (!mutex) {
        qDebug() << message;
        return;
    }
    
    mutex->lock();
    
    try {
        // 确保消息使用UTF-8编码
        QString utf8Message = message;
        
        // 写入时间戳和消息（确保UTF-8编码）
        QString timestamp = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz");
        *logStream << "[" << timestamp << "] " << utf8Message << "\n";
        logStream->flush();
    } catch (...) {
        // 如果写入失败，使用qDebug
        qDebug() << message;
    }
    
    mutex->unlock();
}

QString Logger::getLogFilePath()
{
    if (!initialized) {
        initialize();
    }
    return logFilePath;
}

void Logger::cleanup()
{
    if (!initialized) {
        return;
    }
    
    if (mutex) {
        mutex->lock();
    }
    
    try {
        if (logStream) {
            *logStream << "========================================\n";
            *logStream << QString::fromUtf8("程序退出: ") << QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss") << "\n";
            *logStream << "========================================\n\n";
            logStream->flush();
            
            delete logStream;
            logStream = nullptr;
        }
        
        if (logFile) {
            logFile->close();
            delete logFile;
            logFile = nullptr;
        }
        
        initialized = false;
    } catch (...) {
        // 忽略清理错误
    }
    
    if (mutex) {
        mutex->unlock();
        delete mutex;
        mutex = nullptr;
    }
}

