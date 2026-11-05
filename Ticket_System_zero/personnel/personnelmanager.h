/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
/**
 * @file personnelmanager.h
 * @brief 人员管理器 - 封装人员数据管理
 * 
 * 功能：
 * - 加载/保存人员名单（从受令人.txt）
 * - 获取发令单位列表
 * - 获取发令人/受令人列表
 * - 当前选中人员管理
 * 
 * 使用方式：
 *   PersonnelManager* pm = new PersonnelManager(this);
 *   pm->loadFromFile("resource/受令人.txt");
 *   QStringList units = pm->getIssuingUnits();
 *   QStringList issuers = pm->getIssuersForUnit("值1");
 */

#ifndef PERSONNELMANAGER_H
#define PERSONNELMANAGER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QMap>

class PersonnelManager : public QObject
{
    Q_OBJECT
public:
    explicit PersonnelManager(QObject *parent = nullptr);
    ~PersonnelManager();

    void loadFromFile(const QString &filePath);
    void saveToFile(const QString &filePath);

    QStringList getIssuingUnits() const;
    QStringList getIssuersForUnit(const QString &unit) const;
    QStringList getRecipientsForUnit(const QString &unit) const;

    void setCurrentIssuingUnit(const QString &unit);
    QString getCurrentIssuingUnit() const;

    void setCurrentIssuer(const QString &issuer);
    QString getCurrentIssuer() const;

    void setCurrentRecipient(const QString &recipient);
    QString getCurrentRecipient() const;

signals:
    void personnelChanged();

private:
    QMap<QString, QStringList> m_personnelMap;
    QStringList m_keyOrder;
    QString m_currentIssuingUnit;
    QString m_currentIssuer;
    QString m_currentRecipient;
};

#endif // PERSONNELMANAGER_H
