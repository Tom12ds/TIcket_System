/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
#include "operationticket.h"
#include <QFile>
#include <QTextStream>
#include <QApplication>
#include <QDebug>
#include <QStandardPaths>
#include <QDir>
#include <QFileInfo>
// #include <QRegularExpression>  // 已移除，改用手动字符过滤
#include "logger/logger.h"

OperationTicket::OperationTicket() {
    ticketNumber = "";
    issuingUnit = "";
    issuer = "";
    recipient = "";
    operationTask = "";
    remarks = "";
    operatorName = "";
    supervisorName = "";
    dutyOfficerName = "";
}

/**
 * @brief 获取指定页的操作步骤
 * @param pageNumber 页码（从1开始）
 * @return 该页的操作步骤列表
 * 
 * 每页固定显示14个步骤，不足14个的用空步骤填充。
 */
QList<OperationStep> OperationTicket::getStepsForPage(int pageNumber) const {
    QList<OperationStep> pageSteps;
    int startIndex = (pageNumber - 1) * 14;
    int endIndex = qMin(startIndex + 14, steps.size());
    
    for (int i = startIndex; i < endIndex; i++) {
        pageSteps.append(steps[i]);
    }
    
    return pageSteps;
}

/**
 * @brief 获取总页数
 * @return 总页数
 * 
 * 根据操作步骤总数计算总页数，每页14个步骤。
 * 如果没有步骤，返回1页。
 */
int OperationTicket::getTotalPages() const {
    if (steps.isEmpty()) return 1;
    return (steps.size() + 13) / 14; // 向上取整（每页14行）
}

QString OperationTaskConfig::getTasksDirectory() {
    const QString appDir = QApplication::applicationDirPath();
    QStringList candidates;
    candidates << QDir(appDir).filePath("tasks");
    candidates << QDir(appDir).filePath("../tasks");
    candidates << QDir(appDir).filePath("../../tasks");
    candidates << QDir(appDir).filePath("Ticket_System_zero/tasks");
    candidates << QDir(appDir).filePath("../Ticket_System_zero/tasks");
    candidates << QDir(QDir::currentPath()).filePath("tasks");
    candidates << QDir(QDir::currentPath()).filePath("Ticket_System_zero/tasks");

    QDir dir(appDir);
    for (int i = 0; i < 5; ++i) {
        QString base = dir.absolutePath();
        candidates << QDir(base).filePath("tasks");
        candidates << QDir(base).filePath("Ticket_System_zero/tasks");
        if (!dir.cdUp()) break;
    }

    for (const QString &path : candidates) {
        QDir tasksDir(path);
        if (tasksDir.exists()) {
            QFileInfoList entries = tasksDir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
            if (!entries.isEmpty()) {
                LOGV(QString("找到任务目录: %1").arg(tasksDir.absolutePath()));
                return tasksDir.absolutePath();
            }
        }
    }

    QString fallback = QDir(appDir).filePath("tasks");
    LOGV(QString("未找到任务目录，使用默认路径: %1").arg(fallback));
    return fallback;
}

QStringList OperationTaskConfig::getTaskCategories() {
    QStringList categories;
    QString tasksDir = getTasksDirectory();
    QDir dir(tasksDir);
    
    if (!dir.exists()) {
        LOGV(QString("任务目录不存在: %1").arg(tasksDir));
        return categories;
    }
    
    QFileInfoList entries = dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QFileInfo &entry : entries) {
        categories.append(entry.fileName());
    }
    
    LOGV(QString("找到 %1 个任务分类").arg(categories.size()));
    return categories;
}

QStringList OperationTaskConfig::getTasksForCategory(const QString& category) {
    QStringList tasks;
    QString tasksDir = getTasksDirectory();
    QDir dir(tasksDir + "/" + category);
    
    if (!dir.exists()) {
        LOGV(QString("任务分类目录不存在: %1").arg(dir.absolutePath()));
        return tasks;
    }
    
    QFileInfoList entries = dir.entryInfoList(QStringList() << "*.txt", QDir::Files, QDir::Name);
    for (const QFileInfo &entry : entries) {
        QString taskName = entry.completeBaseName();
        if (!taskName.isEmpty()) {
            tasks.append(taskName);
        }
    }
    
    LOGV(QString("分类 %1 中找到 %2 个任务").arg(category).arg(tasks.size()));
    return tasks;
}

QStringList OperationTaskConfig::getAvailableTasks() {
    QStringList allTasks;
    QStringList categories = getTaskCategories();
    
    for (const QString &category : categories) {
        QStringList tasks = getTasksForCategory(category);
        for (const QString &task : tasks) {
            allTasks.append(category + task);
        }
    }
    
    return allTasks;
}

QPair<QString, QString> OperationTaskConfig::parseFullTaskName(const QString& fullName) {
    QStringList categories = getTaskCategories();
    
    QPair<QString, QString> bestMatch("", "");
    int bestMatchLen = 0;
    
    for (const QString &category : categories) {
        if (fullName.startsWith(category) && category.length() > bestMatchLen) {
            QString taskName = fullName.mid(category.length());
            QStringList tasks = getTasksForCategory(category);
            if (tasks.contains(taskName)) {
                bestMatch.first = category;
                bestMatch.second = taskName;
                bestMatchLen = category.length();
            }
        }
    }
    
    return bestMatch;
}

QList<OperationStep> OperationTaskConfig::getStepsForTask(const QString& category, const QString& taskName) {
    QList<OperationStep> steps;
    QString tasksDir = getTasksDirectory();
    QString stepFile = tasksDir + "/" + category + "/" + taskName + ".txt";
    
    LOGV(QString("加载任务步骤: %1 路径: %2").arg(taskName).arg(stepFile));
    
    QFile file(stepFile);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        LOG(QString("无法打开步骤文件: %1").arg(stepFile));
        // 如果找不到文件，直接返回空列表（不在表格中显示错误信息）
        // 错误信息只在用户点击搜索按钮且确实没找到时才显示
        return steps;
    }
    
    QTextStream in(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    in.setCodec("UTF-8");
#endif
    // Qt 6 默认使用 UTF-8，不需要设置编码
    
    int sequence = 1;
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty()) {
            continue;
        }
        
        // 解析格式: "序号:操作项目描述"
        int colonIndex = line.indexOf(':');
        QString description;
        int stepSequence = sequence; // 默认使用自动递增的序号
        
        if (colonIndex > 0) {
            // 尝试从行首提取序号
            QString seqStr = line.left(colonIndex).trimmed();
            bool ok;
            int seq = seqStr.toInt(&ok);
            if (ok && seq > 0) {
                // 使用文件中的序号
                stepSequence = seq;
            }
            // 提取操作项目描述（冒号后的内容）
            description = line.mid(colonIndex + 1).trimmed();
        } else {
            // 如果没有冒号，整行作为描述
            description = line;
        }
        
        // 清理可能的隐藏空白/不可见字符
        description.replace(QChar(0xFEFF), ' ');   // BOM / Zero width no-break space
        description.replace(QChar(0x00A0), ' ');   // 不换行空格
        description.replace(QChar(0x200B), ' ');   // Zero width space
        description.replace(QChar(0x200C), ' ');
        description.replace(QChar(0x200D), ' ');
        // 手动移除控制字符和方向字符，避免使用QRegularExpression
        QString cleaned;
        cleaned.reserve(description.length());
        for (int i = 0; i < description.length(); i++) {
            ushort code = description[i].unicode();
            // 保留可打印字符（0x20-0x7E）和常见的中文字符范围
            // 移除控制字符（0x00-0x1F, 0x7F）和方向字符（0x202A-0x202E）
            if ((code >= 0x20 && code <= 0x7E) || 
                (code >= 0x4E00 && code <= 0x9FFF) ||  // 中文字符
                (code >= 0x3000 && code <= 0x303F) ||  // CJK符号和标点
                (code >= 0xFF00 && code <= 0xFFEF)) {  // 全角字符
                cleaned.append(description[i]);
            } else if (code == 0x3000) {
                cleaned.append(' ');  // 全角空格转为半角空格
            }
        }
        description = cleaned;

        // 如果描述为空，或描述仅为数字（可能是无效行），则跳过
        bool descIsNumber = false;
        description.replace(QChar(0x3000), ' ');
        QString simplifiedDesc = description.simplified();
        if (!simplifiedDesc.isEmpty()) {
            bool okNum = false;
            simplifiedDesc.toInt(&okNum);
            descIsNumber = okNum;
        }
        
        if (!simplifiedDesc.isEmpty() && !descIsNumber) {
            description = simplifiedDesc;
            steps.append(OperationStep{stepSequence, description, false, false});
            // 如果使用了文件中的序号，sequence 更新为该序号+1；否则自动递增
            sequence = qMax(sequence, stepSequence) + 1;
        }
    }
    
    file.close();
    
    LOGV(QString("成功加载步骤数: %1").arg(steps.size()));
    
    return steps;
}

