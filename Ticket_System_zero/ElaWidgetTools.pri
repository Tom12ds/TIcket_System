# ElaWidgetTools库集成文件
# 路径配置
ELAWIDGETTOOLS_PATH = $$PWD/../third_party/ElaWidgetTools

# 检查路径是否存在
exists($$ELAWIDGETTOOLS_PATH) {
    message("ElaWidgetTools library found at: $$ELAWIDGETTOOLS_PATH")
    
    # 添加包含路径
    INCLUDEPATH += $$ELAWIDGETTOOLS_PATH
    INCLUDEPATH += $$ELAWIDGETTOOLS_PATH/private
    INCLUDEPATH += $$ELAWIDGETTOOLS_PATH/DeveloperComponents
    
    # 添加Qt私有头文件路径（ElaWidgetTools需要访问Qt的私有API）
    # Qt的私有头文件在 QtWidgets/private 目录下
    
    # 方法1: 使用qmake的内置变量（推荐）
    QT_INSTALL_HEADERS_VAL = $$[QT_INSTALL_HEADERS]
    QT_PRIVATE_HEADERS = $$QT_INSTALL_HEADERS_VAL/QtWidgets/private
    
    # 方法2: 如果方法1失败，尝试从Qt安装目录推断
    isEmpty(QT_INSTALL_HEADERS_VAL) {
        QT_INSTALL_BINS_VAL = $$[QT_INSTALL_BINS]
        isEmpty(QT_INSTALL_BINS_VAL) {
            # 方法3: 使用常见的Qt安装路径（Windows MinGW 64位）
            QT_PRIVATE_HEADERS = D:/Qt/5.15.2/mingw81_64/include/QtWidgets/private
        } else {
            # 从bin目录推断include目录
            QT_BASE_DIR = $$dirname($$QT_INSTALL_BINS_VAL)
            QT_PRIVATE_HEADERS = $$QT_BASE_DIR/include/QtWidgets/private
        }
    }
    
    # 检查私有头文件是否存在
    exists($$QT_PRIVATE_HEADERS/qtabbar_p.h) {
        INCLUDEPATH += $$QT_PRIVATE_HEADERS
        message("Qt private headers found at: $$QT_PRIVATE_HEADERS")
    } else {
        # 尝试其他可能的路径
        QT_ALT_PATHS = \
            C:/Qt/5.15.2/mingw81_64/include/QtWidgets/private \
            D:/Qt/5.15.2/msvc2019_64/include/QtWidgets/private \
            C:/Qt/5.15.2/msvc2019_64/include/QtWidgets/private
        
        found = false
        for(path, QT_ALT_PATHS) {
            exists($$path/qtabbar_p.h) {
                INCLUDEPATH += $$path
                message("Qt private headers found at (alt): $$path")
                found = true
                break
            }
        }
        
        !found {
            warning("==========================================")
            warning("WARNING: Qt private headers not found!")
            warning("ElaWidgetTools requires Qt private headers.")
            warning("Searched paths:")
            warning("  - $$QT_PRIVATE_HEADERS")
            for(path, QT_ALT_PATHS) {
                warning("  - $$path")
            }
            warning("")
            warning("Please manually add the Qt private headers path to Ticket_System_zero.pro:")
            warning("  INCLUDEPATH += <YourQtPath>/5.15.2/mingw81_64/include/QtWidgets/private")
            warning("==========================================")
        }
    }
    
    # 定义宏
    DEFINES += ELAWIDGETTOOLS_LIBRARY
    
    # Windows平台：定义Windows版本以支持新的API
    win32 {
        # 定义Windows 10 SDK版本，以支持SM_CXPADDEDBORDER等新API
        # 0x0A00 = Windows 10 (1607)
        DEFINES += _WIN32_WINNT=0x0A00
        DEFINES += WINVER=0x0A00
        
        # 如果SM_CXPADDEDBORDER未定义，手动定义它（用于旧版Windows SDK）
        # SM_CXPADDEDBORDER = 92 (Windows 10)
        DEFINES += "SM_CXPADDEDBORDER=92"
    }
    
    # 添加源文件（使用通配符）
    ELW_SOURCES = $$files($$ELAWIDGETTOOLS_PATH/*.cpp)
    ELW_SOURCES += $$files($$ELAWIDGETTOOLS_PATH/private/*.cpp)
    ELW_SOURCES += $$files($$ELAWIDGETTOOLS_PATH/DeveloperComponents/*.cpp)
    
    # 添加头文件（用于MOC）
    ELW_HEADERS = $$files($$ELAWIDGETTOOLS_PATH/*.h)
    ELW_HEADERS += $$files($$ELAWIDGETTOOLS_PATH/private/*.h)
    ELW_HEADERS += $$files($$ELAWIDGETTOOLS_PATH/DeveloperComponents/*.h)
    
    # 添加资源文件
    ELW_RESOURCES = $$ELAWIDGETTOOLS_PATH/ElaWidgetTools.qrc
    
    # 添加到项目
    SOURCES += $$ELW_SOURCES
    HEADERS += $$ELW_HEADERS
    RESOURCES += $$ELW_RESOURCES
    
    # Windows平台需要链接DirectX库
    win32 {
        LIBS += -ld3d11 -ldxgi
    }
    
    message("ElaWidgetTools integrated successfully")
} else {
    warning("ElaWidgetTools library not found at: $$ELAWIDGETTOOLS_PATH")
    warning("Please ensure ElaWidgetTools is located at the expected path")
}

