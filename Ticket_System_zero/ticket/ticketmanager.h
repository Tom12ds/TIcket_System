/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
/**
 * @file ticketmanager.h
 * @brief 票务管理器 - 封装操作票数据管理
 * 
 * 功能：
 * - 票面基本信息管理（编号、发令单位、发令人、受令人、时间等）
 * - 操作步骤管理（增删改查、分页）
 * - 数据持久化（JSON格式）
 * 
 * 使用方式：
 *   TicketManager* tm = new TicketManager(this);
 *   tm->getTicketNumber();
 *   tm->setOperationTask("任务名称");
 *   connect(tm, &TicketManager::dataChanged, this, &MainWindow::updateUI);
 */

#ifndef TICKETMANAGER_H
#define TICKETMANAGER_H

#include <QObject>
#include <QString>
#include <QDateTime>
#include <QList>
#include <QStringList>
#include "operationticket/operationticket.h"

class TicketManager : public QObject
{
    Q_OBJECT
public:
    explicit TicketManager(QObject *parent = nullptr);
    ~TicketManager();

    QString getTicketNumber() const;
    void setTicketNumber(const QString &number);

    QString getIssuingUnit() const;
    void setIssuingUnit(const QString &unit);

    QString getIssuer() const;
    void setIssuer(const QString &issuer);

    QString getRecipient() const;
    void setRecipient(const QString &recipient);

    QDateTime getOrderTime() const;
    void setOrderTime(const QDateTime &time);

    QDateTime getOperationStartTime() const;
    void setOperationStartTime(const QDateTime &time);

    QDateTime getOperationEndTime() const;
    void setOperationEndTime(const QDateTime &time);

    QString getOperationTask() const;
    void setOperationTask(const QString &task);

    QString getRemarks() const;
    void setRemarks(const QString &remarks);

    QString getOperatorName() const;
    void setOperatorName(const QString &name);

    QString getSupervisorName() const;
    void setSupervisorName(const QString &name);

    QString getDutyOfficerName() const;
    void setDutyOfficerName(const QString &name);

    QList<OperationStep> getSteps() const;
    void setSteps(const QList<OperationStep> &steps);
    void addStep(const OperationStep &step);
    void insertStep(int index, const OperationStep &step);
    void removeStep(int index);
    void updateStep(int index, const OperationStep &step);
    void clearSteps();

    QList<OperationStep> getStepsForPage(int pageNumber) const;
    int getTotalPages() const;
    int getCurrentPage() const;
    void setCurrentPage(int page);

    bool loadFromFile(const QString &filePath);
    bool saveToFile(const QString &filePath) const;

    void clear();
    void initializeNew();

signals:
    void dataChanged();
    void stepsChanged();
    void pageChanged(int currentPage, int totalPages);

private:
    OperationTicket *m_ticket;
    int m_currentPage;
};

#endif // TICKETMANAGER_H
