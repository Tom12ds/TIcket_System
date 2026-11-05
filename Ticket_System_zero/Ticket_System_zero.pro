QT       += core gui printsupport

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

# Windows平台支持Excel COM操作（仅用于PDF导出）
win32: QT += axcontainer

# Windows平台：定义Windows版本以支持新的API（ElaWidgetTools需要）
win32 {
    # 定义Windows 10 SDK版本，以支持SM_CXPADDEDBORDER等新API
    # 0x0A00 = Windows 10 (1607)
    DEFINES += _WIN32_WINNT=0x0A00
    DEFINES += WINVER=0x0A00
}

# Qt 安装目录：默认 D:/qt/5.15.2/mingw81_64，可用环境变量 QTDIR 覆盖
QT_DIR = $$(QTDIR)
isEmpty(QT_DIR) {
    QT_DIR = D:/qt/5.15.2/mingw81_64
}

# Qt私有头文件路径（ElaWidgetTools需要访问Qt的私有API）
# Qt 5.15.2的私有头文件在版本化的子目录中，需要添加多个路径以支持不同的包含格式
# 1. 直接访问private目录中的文件（用于 "private/xxx.h" 格式）
INCLUDEPATH += $$QT_DIR/include/QtWidgets/5.15.2/QtWidgets/private
# 2. 支持 <QtWidgets/private/...> 格式的包含
INCLUDEPATH += $$QT_DIR/include/QtWidgets/5.15.2
# 3. 支持相对路径 "private/xxx.h"（相对于QtWidgets目录）
INCLUDEPATH += $$QT_DIR/include/QtWidgets/5.15.2/QtWidgets
# 4. logger模块路径
INCLUDEPATH += $$PWD/logger
# 5. operationticket模块路径
INCLUDEPATH += $$PWD/operationticket

# 6. ticket模块路径
INCLUDEPATH += $$PWD/ticket
# 7. personnel模块路径
INCLUDEPATH += $$PWD/personnel
# 8. settings模块路径
INCLUDEPATH += $$PWD/settings
# 9. 项目根目录（供子目录模块互相引用，如 "stats/placardstatistics.h"）
INCLUDEPATH += $$PWD

# ElaWidgetTools库支持
include($$PWD/ElaWidgetTools.pri)

# QXlsx库支持（用于Excel文件读写，不依赖COM）
QXLSX_PATH = $$PWD/../third_party/QXlsx
exists($$QXLSX_PATH/QXlsx.pri) {
    include($$QXLSX_PATH/QXlsx.pri)
    INCLUDEPATH += $$QXLSX_PATH
    INCLUDEPATH += $$QXLSX_PATH/header
    DEFINES += QXLSX_LIBRARY
    message("QXlsx library found and included from: $$QXLSX_PATH")
} else {
    warning("QXlsx library not found. Expected: $$QXLSX_PATH")
}

CONFIG += c++17

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

SOURCES += \
        main.cpp \
        mainwindow.cpp \
        mainwindow_ticketlibrary.cpp \
        mainwindow_ticketlibrarydialog.cpp \
        mainwindow_excel.cpp \
        mainwindow_steps.cpp \
        mainwindow_ui.cpp \
        mainwindow_equipmentroom.cpp \
        operationticket/operationticket.cpp \
        logger/logger.cpp \
        equi/equipmentroom.cpp \
        equi/ui_equiequipmentroom.cpp \
        equi/equipmentinfodialog.cpp \
        ticket/ticketmanager.cpp \
        personnel/personnelmanager.cpp \
        settings/settingsmanager.cpp \
        stats/placardstatistics.cpp \
        excel/ticketlayout.cpp

HEADERS += \
        mainwindow.h \
        operationticket/operationticket.h \
        logger/logger.h \
        equi/equipmentroom.h \
        equi/equipmentinfodialog.h \
        equi/undocommand.h \
        ticket/ticketmanager.h \
        personnel/personnelmanager.h \
        settings/settingsmanager.h \
        stats/placardstatistics.h \
        excel/ticketlayout.h

DISTFILES += \
    icon.jpg \
    image/icon.png \
    resource/空白操作票.xlsx \
    resource/受令人.txt \
    resource/两票操作术语.txt \
    resource/设备双重名称.txt \
    resource/operation_terms.txt

# 应用程序图标与版本信息（.exe 图标、版本号、版权信息）
win32: RC_FILE = $$PWD/Ticket_System_zero_resource.rc
