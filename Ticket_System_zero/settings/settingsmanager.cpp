/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
#include "settingsmanager.h"
#include <QSettings>
#include <QCoreApplication>
#include "logger/logger.h"

SettingsManager::SettingsManager(QObject *parent)
    : QObject(parent)
    , m_currentTheme(LightTheme)
    , m_appTitle("电力操作票管理系统")
{
    LOG("SettingsManager 构造函数");
}

SettingsManager::~SettingsManager()
{
}

SettingsManager::ThemeType SettingsManager::getCurrentTheme() const
{
    return m_currentTheme;
}

void SettingsManager::setTheme(ThemeType theme)
{
    if (m_currentTheme != theme) {
        m_currentTheme = theme;
        emit themeChanged(theme);
        emit settingsChanged();
    }
}

QString SettingsManager::getAppTitle() const
{
    return m_appTitle;
}

void SettingsManager::setAppTitle(const QString &title)
{
    m_appTitle = title;
    emit settingsChanged();
}

QString SettingsManager::getDefaultIssuingUnit() const
{
    return m_defaultIssuingUnit;
}

void SettingsManager::setDefaultIssuingUnit(const QString &unit)
{
    m_defaultIssuingUnit = unit;
    emit settingsChanged();
}

QStringList SettingsManager::getOperationTerms() const
{
    return m_operationTerms;
}

void SettingsManager::setOperationTerms(const QStringList &terms)
{
    m_operationTerms = terms;
    emit settingsChanged();
}

QStringList SettingsManager::getDeviceNames() const
{
    return m_deviceNames;
}

void SettingsManager::setDeviceNames(const QStringList &names)
{
    m_deviceNames = names;
    emit settingsChanged();
}

void SettingsManager::loadSettings()
{
    QSettings settings(QCoreApplication::organizationName(), 
                       QCoreApplication::applicationName());
    
    settings.beginGroup("Appearance");
    m_currentTheme = static_cast<ThemeType>(
        settings.value("theme", LightTheme).toInt());
    m_appTitle = settings.value("title", "电力操作票管理系统").toString();
    settings.endGroup();

    settings.beginGroup("Defaults");
    m_defaultIssuingUnit = settings.value("issuingUnit").toString();
    settings.endGroup();

    emit settingsChanged();
}

void SettingsManager::saveSettings()
{
    QSettings settings(QCoreApplication::organizationName(),
                       QCoreApplication::applicationName());

    settings.beginGroup("Appearance");
    settings.setValue("theme", m_currentTheme);
    settings.setValue("title", m_appTitle);
    settings.endGroup();

    settings.beginGroup("Defaults");
    settings.setValue("issuingUnit", m_defaultIssuingUnit);
    settings.endGroup();
}
