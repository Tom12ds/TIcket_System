/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
#include "ticketmanager.h"
#include <QFile>
#include <QTextStream>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include "logger/logger.h"

static const int STEPS_PER_PAGE = 14;

TicketManager::TicketManager(QObject *parent)
    : QObject(parent)
    , m_ticket(new OperationTicket)
    , m_currentPage(1)
{
    LOG("TicketManager 构造函数");
}

TicketManager::~TicketManager()
{
    delete m_ticket;
}

QString TicketManager::getTicketNumber() const
{
    return m_ticket->ticketNumber;
}

void TicketManager::setTicketNumber(const QString &number)
{
    m_ticket->ticketNumber = number;
    emit dataChanged();
}

QString TicketManager::getIssuingUnit() const
{
    return m_ticket->issuingUnit;
}

void TicketManager::setIssuingUnit(const QString &unit)
{
    m_ticket->issuingUnit = unit;
    emit dataChanged();
}

QString TicketManager::getIssuer() const
{
    return m_ticket->issuer;
}

void TicketManager::setIssuer(const QString &issuer)
{
    m_ticket->issuer = issuer;
    emit dataChanged();
}

QString TicketManager::getRecipient() const
{
    return m_ticket->recipient;
}

void TicketManager::setRecipient(const QString &recipient)
{
    m_ticket->recipient = recipient;
    emit dataChanged();
}

QDateTime TicketManager::getOrderTime() const
{
    return m_ticket->orderTime;
}

void TicketManager::setOrderTime(const QDateTime &time)
{
    m_ticket->orderTime = time;
    emit dataChanged();
}

QDateTime TicketManager::getOperationStartTime() const
{
    return m_ticket->operationStartTime;
}

void TicketManager::setOperationStartTime(const QDateTime &time)
{
    m_ticket->operationStartTime = time;
    emit dataChanged();
}

QDateTime TicketManager::getOperationEndTime() const
{
    return m_ticket->operationEndTime;
}

void TicketManager::setOperationEndTime(const QDateTime &time)
{
    m_ticket->operationEndTime = time;
    emit dataChanged();
}

QString TicketManager::getOperationTask() const
{
    return m_ticket->operationTask;
}

void TicketManager::setOperationTask(const QString &task)
{
    m_ticket->operationTask = task;
    emit dataChanged();
}

QString TicketManager::getRemarks() const
{
    return m_ticket->remarks;
}

void TicketManager::setRemarks(const QString &remarks)
{
    m_ticket->remarks = remarks;
    emit dataChanged();
}

QString TicketManager::getOperatorName() const
{
    return m_ticket->operatorName;
}

void TicketManager::setOperatorName(const QString &name)
{
    m_ticket->operatorName = name;
    emit dataChanged();
}

QString TicketManager::getSupervisorName() const
{
    return m_ticket->supervisorName;
}

void TicketManager::setSupervisorName(const QString &name)
{
    m_ticket->supervisorName = name;
    emit dataChanged();
}

QString TicketManager::getDutyOfficerName() const
{
    return m_ticket->dutyOfficerName;
}

void TicketManager::setDutyOfficerName(const QString &name)
{
    m_ticket->dutyOfficerName = name;
    emit dataChanged();
}

QList<OperationStep> TicketManager::getSteps() const
{
    return m_ticket->steps;
}

void TicketManager::setSteps(const QList<OperationStep> &steps)
{
    m_ticket->steps = steps;
    emit stepsChanged();
    int totalPages = getTotalPages();
    if (m_currentPage > totalPages && totalPages > 0) {
        m_currentPage = totalPages;
    }
    emit pageChanged(m_currentPage, totalPages);
}

void TicketManager::addStep(const OperationStep &step)
{
    m_ticket->steps.append(step);
    emit stepsChanged();
    emit pageChanged(m_currentPage, getTotalPages());
}

void TicketManager::insertStep(int index, const OperationStep &step)
{
    if (index >= 0 && index <= m_ticket->steps.size()) {
        m_ticket->steps.insert(index, step);
        emit stepsChanged();
        emit pageChanged(m_currentPage, getTotalPages());
    }
}

void TicketManager::removeStep(int index)
{
    if (index >= 0 && index < m_ticket->steps.size()) {
        m_ticket->steps.removeAt(index);
        emit stepsChanged();
        emit pageChanged(m_currentPage, getTotalPages());
    }
}

void TicketManager::updateStep(int index, const OperationStep &step)
{
    if (index >= 0 && index < m_ticket->steps.size()) {
        m_ticket->steps[index] = step;
        emit stepsChanged();
    }
}

void TicketManager::clearSteps()
{
    m_ticket->steps.clear();
    m_currentPage = 1;
    emit stepsChanged();
    emit pageChanged(m_currentPage, getTotalPages());
}

QList<OperationStep> TicketManager::getStepsForPage(int pageNumber) const
{
    return m_ticket->getStepsForPage(pageNumber);
}

int TicketManager::getTotalPages() const
{
    return m_ticket->getTotalPages();
}

int TicketManager::getCurrentPage() const
{
    return m_currentPage;
}

void TicketManager::setCurrentPage(int page)
{
    int totalPages = getTotalPages();
    if (page >= 1 && page <= totalPages) {
        m_currentPage = page;
        emit pageChanged(m_currentPage, totalPages);
    }
}

bool TicketManager::loadFromFile(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }

    QByteArray data = file.readAll();
    file.close();

    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isObject()) {
        return false;
    }

    QJsonObject obj = doc.object();
    m_ticket->ticketNumber = obj.value("ticketNumber").toString();
    m_ticket->issuingUnit = obj.value("issuingUnit").toString();
    m_ticket->issuer = obj.value("issuer").toString();
    m_ticket->recipient = obj.value("recipient").toString();
    m_ticket->orderTime = QDateTime::fromString(obj.value("orderTime").toString(), Qt::ISODate);
    m_ticket->operationStartTime = QDateTime::fromString(obj.value("operationStartTime").toString(), Qt::ISODate);
    m_ticket->operationEndTime = QDateTime::fromString(obj.value("operationEndTime").toString(), Qt::ISODate);
    m_ticket->operationTask = obj.value("operationTask").toString();
    m_ticket->remarks = obj.value("remarks").toString();
    m_ticket->operatorName = obj.value("operatorName").toString();
    m_ticket->supervisorName = obj.value("supervisorName").toString();
    m_ticket->dutyOfficerName = obj.value("dutyOfficerName").toString();

    m_ticket->steps.clear();
    QJsonArray stepsArray = obj.value("steps").toArray();
    for (int i = 0; i < stepsArray.size(); ++i) {
        QJsonObject stepObj = stepsArray.at(i).toObject();
        OperationStep step;
        step.sequence = stepObj.value("sequence").toInt();
        step.description = stepObj.value("description").toString();
        step.rehearsed = stepObj.value("rehearsed").toBool();
        step.completed = stepObj.value("completed").toBool();
        m_ticket->steps.append(step);
    }

    m_currentPage = 1;
    emit dataChanged();
    emit stepsChanged();
    emit pageChanged(m_currentPage, getTotalPages());
    return true;
}

bool TicketManager::saveToFile(const QString &filePath) const
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }

    QJsonObject obj;
    obj.insert("ticketNumber", m_ticket->ticketNumber);
    obj.insert("issuingUnit", m_ticket->issuingUnit);
    obj.insert("issuer", m_ticket->issuer);
    obj.insert("recipient", m_ticket->recipient);
    obj.insert("orderTime", m_ticket->orderTime.toString(Qt::ISODate));
    obj.insert("operationStartTime", m_ticket->operationStartTime.toString(Qt::ISODate));
    obj.insert("operationEndTime", m_ticket->operationEndTime.toString(Qt::ISODate));
    obj.insert("operationTask", m_ticket->operationTask);
    obj.insert("remarks", m_ticket->remarks);
    obj.insert("operatorName", m_ticket->operatorName);
    obj.insert("supervisorName", m_ticket->supervisorName);
    obj.insert("dutyOfficerName", m_ticket->dutyOfficerName);

    QJsonArray stepsArray;
    for (const OperationStep &step : m_ticket->steps) {
        QJsonObject stepObj;
        stepObj.insert("sequence", step.sequence);
        stepObj.insert("description", step.description);
        stepObj.insert("rehearsed", step.rehearsed);
        stepObj.insert("completed", step.completed);
        stepsArray.append(stepObj);
    }
    obj.insert("steps", stepsArray);

    QJsonDocument doc(obj);
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();
    return true;
}

void TicketManager::clear()
{
    delete m_ticket;
    m_ticket = new OperationTicket;
    m_currentPage = 1;
    emit dataChanged();
    emit stepsChanged();
    emit pageChanged(m_currentPage, getTotalPages());
}

void TicketManager::initializeNew()
{
    clear();
    m_ticket->orderTime = QDateTime::currentDateTime();
    m_ticket->operationStartTime = QDateTime::currentDateTime();
    m_ticket->operationEndTime = QDateTime::currentDateTime();
    emit dataChanged();
}
