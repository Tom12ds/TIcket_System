/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
#ifndef OPERATIONTICKET_H
#define OPERATIONTICKET_H

#include <QString>
#include <QDateTime>
#include <QList>
#include <QStringList>
#include <QDir>
#include <QFileInfo>
#include <QPair>

/**
 * @brief 操作步骤结构
 * 
 * 表示一个操作步骤，包含序号、描述和状态信息。
 */
struct OperationStep {
    int sequence;           // 序号（从1开始）
    QString description;    // 操作项目描述（支持多行文本）
    bool rehearsed;         // 是否预演（当前未使用）
    bool completed;         // 是否完成操作（当前未使用）
};

/**
 * @brief 操作票类
 * 
 * 存储操作票的所有信息，包括基本信息、操作步骤、备注和签名。
 * 支持分页显示，每页显示14个操作步骤。
 */
class OperationTicket {
public:
    OperationTicket();
    
    // 基本信息
    QString ticketNumber;           // 编号
    QString issuingUnit;            // 发令单位
    QString issuer;                 // 发令人
    QString recipient;              // 受令人
    QDateTime orderTime;            // 受令时间
    QDateTime operationStartTime;   // 操作开始时间
    QDateTime operationEndTime;     // 操作结束时间
    QString operationTask;          // 操作任务
    QString ticketTitle;            // 操作票标题（从设置中读取）
    
    // 操作步骤列表
    QList<OperationStep> steps;
    
    // 备注
    QString remarks;
    
    // 签名
    QString operatorName;           // 操作人
    QString supervisorName;         // 监护人
    QString dutyOfficerName;        // 值班负责人
    
    /**
     * @brief 获取指定页的步骤列表
     * @param pageNumber 页码（从1开始）
     * @return 该页的操作步骤列表（最多14个）
     */
    QList<OperationStep> getStepsForPage(int pageNumber) const;
    
    /**
     * @brief 获取总页数
     * @return 总页数（每页14个步骤）
     */
    int getTotalPages() const;
};

/**
 * @brief 操作任务配置类
 * 
 * 提供静态方法用于读取操作任务配置。
 * 操作任务配置存储在tasks目录下的文本文件中。
 */
class OperationTaskConfig {
public:
    static QString getTasksDirectory();
    static QStringList getTaskCategories();
    static QStringList getAvailableTasks();
    static QStringList getTasksForCategory(const QString& category);
    static QList<OperationStep> getStepsForTask(const QString& category, const QString& taskName);
    static QPair<QString, QString> parseFullTaskName(const QString& fullName);
};

#endif // OPERATIONTICKET_H

