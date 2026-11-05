/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
#include "mainwindow.h"
#include "logger/logger.h"

#include <QApplication>
#include <QIcon>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QCoreApplication>
#include <QDebug>
#include <QWidget>
#include <QScreen>

// ElaWidgetTools库
#include "ElaApplication.h"
#include "ElaTheme.h"
#define eApp ElaApplication::getInstance()
#define eTheme ElaTheme::getInstance()

#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
    #if (QT_VERSION >= QT_VERSION_CHECK(5, 14, 0))
        #include <QGuiApplication>
    #endif
#endif

int main(int argc, char *argv[])
{
#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
    QGuiApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#if (QT_VERSION >= QT_VERSION_CHECK(5, 14, 0))
    QGuiApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
#endif
#endif
    
    QApplication a(argc, argv);
    
    // 初始化ElaWidgetTools
    eApp->init();
    
    // 设置 ElaWidgetTools 主题为浅色模式（FluentUI风格）
    // 必须在 eApp->init() 之后设置
    eTheme->setThemeMode(ElaThemeType::Light);
    
    // 自定义主题色为浅粉色（根据图片中的颜色调整）
    // 主窗口背景：浅粉色（#F5F0F5 - 带一点粉色的浅灰）
    QColor lightPinkWindowBase = QColor(0xF5, 0xF0, 0xF5);  // RGB(245, 240, 245)
    eTheme->setThemeColor(ElaThemeType::Light, ElaThemeType::WindowBase, lightPinkWindowBase);
    
    // 组件背景：更浅的粉色，接近白色但带粉色调（#FDFCFD）
    QColor lightPinkBasicBase = QColor(0xFD, 0xFC, 0xFD);  // RGB(253, 252, 253)
    eTheme->setThemeColor(ElaThemeType::Light, ElaThemeType::BasicBase, lightPinkBasicBase);
    
    // 悬停状态背景：稍微深一点的浅粉色（#F0EBF0）
    QColor lightPinkHover = QColor(0xF0, 0xEB, 0xF0);  // RGB(240, 235, 240)
    eTheme->setThemeColor(ElaThemeType::Light, ElaThemeType::BasicHover, lightPinkHover);
    
    // 设置 QApplication 的全局 palette，确保所有组件都能使用主题色
    QColor windowBaseColor = ElaThemeColor(eTheme->getThemeMode(), WindowBase);
    QColor basicBaseColor = ElaThemeColor(eTheme->getThemeMode(), BasicBase);
    QColor basicTextColor = ElaThemeColor(eTheme->getThemeMode(), BasicText);
    QPalette appPalette = a.palette();
    appPalette.setColor(QPalette::Window, windowBaseColor);
    appPalette.setColor(QPalette::Base, basicBaseColor);
    appPalette.setColor(QPalette::Text, basicTextColor);
    appPalette.setColor(QPalette::WindowText, basicTextColor);
    a.setPalette(appPalette);
    qDebug() << "QApplication palette Window:" << a.palette().color(QPalette::Window);
    qDebug() << "QApplication palette Base:" << a.palette().color(QPalette::Base);
    qDebug() << "=================================";
    
    // 初始化日志系统
    QString logPath = Logger::initialize();
    LOG(QString::fromUtf8("========== 程序启动 =========="));
    LOG(QString::fromUtf8("日志文件路径: ") + (logPath.isEmpty() ? QString::fromUtf8("未创建") : logPath));
    
    // 设置应用程序图标
    LOG(QString::fromUtf8("========== 开始设置应用程序图标 =========="));
    // 任务栏/窗口图标：使用 image/icon.png，按相对路径向上查找（打包后 exe 可能在子目录）
    QStringList iconPaths;
    QString appDir = QCoreApplication::applicationDirPath();
    QString currentPath = QDir::currentPath();
    for (int up = 0; up <= 6; up++) {
        QString base = appDir;
        for (int i = 0; i < up; i++) base = QDir(base).filePath("..");
        iconPaths << QDir::cleanPath(QDir(base).filePath("image/icon.png"));
    }
    for (int up = 0; up <= 3; up++) {
        QString base = currentPath;
        for (int i = 0; i < up; i++) base = QDir(base).filePath("..");
        iconPaths << QDir::cleanPath(QDir(base).filePath("image/icon.png"));
    }
    bool iconSet = false;
    for (const QString &path : iconPaths) {
        if (QFile::exists(path)) {
            QIcon icon(path);
            if (!icon.isNull()) {
                QApplication::setWindowIcon(icon);
                iconSet = true;
                break;
            }
        }
    }
    
    MainWindow w;
    
    // 移除WA_DontShowOnScreen属性，允许窗口显示
    w.setAttribute(Qt::WA_DontShowOnScreen, false);
    
    // 在显示之前确保窗口大小正确，避免闪烁
    w.resize(840, 810);

    // 显示前先居中：原来在 showEvent 里 move，窗口会先在默认位置出现一帧再跳过去
    if (QScreen *screen = QApplication::primaryScreen()) {
        const QRect avail = screen->availableGeometry();
        w.move(avail.x() + (avail.width() - w.width()) / 2,
               avail.y() + (avail.height() - w.height()) / 2);
    }

    // 显示窗口
    w.show();
    int result = a.exec();
    
    // 清理日志系统
    Logger::cleanup();
    
    return result;
}
