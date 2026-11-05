/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
/**
 * @file settingsmanager.h
 * @brief 设置管理器 - 封装应用设置和主题管理
 * 
 * 功能：
 * - 主题切换（亮色/暗色）
 * - 应用标题管理
 * - 默认发令单位设置
 * - 操作术语管理
 * - 设备名称管理
 * - 设置持久化（QSettings）
 * 
 * 使用方式：
 *   SettingsManager* sm = new SettingsManager(this);
 *   sm->setTheme(SettingsManager::DarkTheme);
 *   sm->saveSettings();
 */

#ifndef SETTINGSMANAGER_H
#define SETTINGSMANAGER_H

#include <QObject>
#include <QString>
#include <QStringList>

class SettingsManager : public QObject
{
    Q_OBJECT
public:
    explicit SettingsManager(QObject *parent = nullptr);
    ~SettingsManager();

    enum ThemeType {
        LightTheme,
        DarkTheme
    };

    ThemeType getCurrentTheme() const;
    void setTheme(ThemeType theme);

    QString getAppTitle() const;
    void setAppTitle(const QString &title);

    QString getDefaultIssuingUnit() const;
    void setDefaultIssuingUnit(const QString &unit);

    QStringList getOperationTerms() const;
    void setOperationTerms(const QStringList &terms);

    QStringList getDeviceNames() const;
    void setDeviceNames(const QStringList &names);

    void loadSettings();
    void saveSettings();

signals:
    void themeChanged(ThemeType theme);
    void settingsChanged();

private:
    ThemeType m_currentTheme;
    QString m_appTitle;
    QString m_defaultIssuingUnit;
    QStringList m_operationTerms;
    QStringList m_deviceNames;
};

#endif // SETTINGSMANAGER_H
