/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
#include "personnelmanager.h"
#include <QFile>
#include <QTextStream>
#include <QDebug>
#include "logger/logger.h"

PersonnelManager::PersonnelManager(QObject *parent)
    : QObject(parent)
{
    LOG("PersonnelManager 构造函数");
}

PersonnelManager::~PersonnelManager()
{
}

void PersonnelManager::loadFromFile(const QString &filePath)
{
    m_personnelMap.clear();
    m_keyOrder.clear();

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return;
    }

    QTextStream in(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    in.setCodec("UTF-8");
#endif

    // 把一行里可能出现的人员分隔符（全角逗号、顿号、全角分号、空格、制表符）统一成半角逗号
    auto splitNames = [](const QString &text) -> QStringList {
        QString s = text;
        s.replace(QChar(0xFF0C), ',');   // 全角逗号 ，
        s.replace(QChar(0x3001), ',');   // 顿号 、
        s.replace(QChar(0xFF1B), ',');   // 全角分号 ；
        s.replace('\t', ',');
        s.replace(' ', ',');
        QStringList list = s.split(',', Qt::SkipEmptyParts);
        for (QString &n : list) n = n.trimmed();
        list.removeAll(QString());
        return list;
    };

    // 追加到指定“值”，重复人员自动去重，保持文件中出现的顺序
    auto appendPersonnel = [this](const QString &key, const QStringList &names) {
        const QString k = key.trimmed();
        if (k.isEmpty()) return;
        if (!m_personnelMap.contains(k)) {
            m_keyOrder.append(k);
        }
        QStringList &list = m_personnelMap[k];
        for (const QString &raw : names) {
            const QString n = raw.trimmed();
            if (!n.isEmpty() && !list.contains(n)) {
                list.append(n);
            }
        }
    };

    const QString unitPrefix = QString::fromUtf8("发令单位");
    QString currentKey;   // 支持“值”写在上一行、人员写在后续行（旧版 saveToFile 的格式）

    while (!in.atEnd()) {
        QString line = in.readLine();
        line.remove(QChar(0xFEFF));                      // 去掉 UTF-8 BOM
        line.replace(QChar(0xFF1A), QLatin1Char(':'));   // 全角冒号 ：
        line.replace(QChar(0xFF1D), QLatin1Char('='));   // 全角等号 ＝
        line.replace(QChar(0x3000), QLatin1Char(' '));   // 全角空格
        line = line.trimmed();
        if (line.isEmpty()) continue;

        QString work = line;
        // 支持“发令单位:一值:张三,李四”与“发令单位:一值”两种前缀写法
        if (work.startsWith(unitPrefix + QLatin1Char(':'))) {
            work = work.mid(unitPrefix.length() + 1).trimmed();
        }
        if (work.isEmpty()) continue;

        // 键值分隔：冒号优先（含已归一的全角冒号），其次等号
        int sep = work.indexOf(QLatin1Char(':'));
        if (sep < 0) sep = work.indexOf(QLatin1Char('='));

        if (sep > 0) {
            currentKey = work.left(sep).trimmed();
            const QString namesStr = work.mid(sep + 1).trimmed();
            appendPersonnel(currentKey, splitNames(namesStr));
        } else if (sep < 0 && !currentKey.isEmpty()) {
            // 续行：人员单独写在后续行
            appendPersonnel(currentKey, splitNames(work));
        }
    }

    file.close();
    LOG(QString("人员名单加载完成：%1 个值，%2 名人员")
        .arg(m_keyOrder.size())
        .arg([this]() {
            int total = 0;
            for (const QString &unit : m_keyOrder) total += m_personnelMap.value(unit).size();
            return total;
        }()));
    emit personnelChanged();
}

void PersonnelManager::saveToFile(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return;
    }

    QTextStream out(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    out.setCodec("UTF-8");
#endif
    // 统一写成一行的“值:人员1,人员2”格式，保证保存后能被 loadFromFile 正确读回
    for (const QString &unit : m_keyOrder) {
        const QStringList personnel = m_personnelMap.value(unit);
        out << unit << ":" << personnel.join(",") << "\n";
    }

    file.close();
}

QStringList PersonnelManager::getIssuingUnits() const
{
    return m_keyOrder;
}

QStringList PersonnelManager::getIssuersForUnit(const QString &unit) const
{
    QStringList personnel = m_personnelMap.value(unit);
    QStringList issuers;
    for (const QString &p : personnel) {
        if (!issuers.contains(p)) {
            issuers.append(p);
        }
    }
    return issuers;
}

QStringList PersonnelManager::getRecipientsForUnit(const QString &unit) const
{
    return getIssuersForUnit(unit);
}

void PersonnelManager::setCurrentIssuingUnit(const QString &unit)
{
    m_currentIssuingUnit = unit;
}

QString PersonnelManager::getCurrentIssuingUnit() const
{
    return m_currentIssuingUnit;
}

void PersonnelManager::setCurrentIssuer(const QString &issuer)
{
    m_currentIssuer = issuer;
}

QString PersonnelManager::getCurrentIssuer() const
{
    return m_currentIssuer;
}

void PersonnelManager::setCurrentRecipient(const QString &recipient)
{
    m_currentRecipient = recipient;
}

QString PersonnelManager::getCurrentRecipient() const
{
    return m_currentRecipient;
}
