/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
#include "mainwindow.h"
#include "logger/logger.h"

// ElaWidgetTools组件头文件
#include "ElaTheme.h"
#define eTheme ElaTheme::getInstance()
#include "ElaIcon.h"
#define eIcon ElaIcon::getInstance()

// Qt核心组件
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QHeaderView>
#include <QMessageBox>
#include <QScrollArea>
#include <QGroupBox>
#include <QDateTime>
#include <QFrame>
#include <QAbstractItemView>
#include <QFile>
#include <QTextStream>
#include <QFileDialog>
#include <QStandardPaths>
#include <QPushButton>
#include <QAbstractButton>
#include <QApplication>
#include <QDesktopServices>
#include <QDir>
#include <QCoreApplication>
#include <QIcon>
#include <QFileInfo>
#include <QFont>
#include <QBrush>
#include <QColor>
#include <QRegExp>
#include <QTimer>
#include <QDebug>
#include <QMap>
#include <QSet>
#include <QPalette>
#include <QPainter>
#include <QPaintEvent>
#include <QShowEvent>
#include <QResizeEvent>
#include <QKeyEvent>
#include <QEvent>
#include <QDropEvent>
#include <QDragMoveEvent>
#include <QDragEnterEvent>
#include <QMimeData>
#include <QCursor>
#include <QClipboard>
#include <QInputDialog>
#include <QDialog>
#include <QDialogButtonBox>
#include <QTimeEdit>
#include <QTime>
#include <QCheckBox>
#include <QListWidget>
#include <QTextCursor>
#include <QTextBlock>
#include <QStyledItemDelegate>
#include <QPlainTextEdit>
#include <QStandardItemModel>
#include <QStandardItem>
#include <QThread>
#include <QToolButton>
#include <QStringListModel>
#include <QScreen>
#include <QPixmap>
#include <QDataStream>
#include <memory>
#include <algorithm>

// QXlsx库
#ifdef QXLSX_LIBRARY
#include "xlsxdocument.h"
#include "xlsxworksheet.h"
#include "xlsxcellrange.h"
#include "xlsxcell.h"
#include "xlsxformat.h"
#endif

// Windows平台相关
#ifdef Q_OS_WIN
#include <QAxObject>
#include <QUuid>
#include <objbase.h>
#include <QMetaObject>
#include <QProcess>
#include <shellapi.h>
#include <string>
#include <windows.h>
#include <shlwapi.h>
#pragma comment(lib, "shlwapi.lib")
#endif

/**
 * @brief 获取票库路径
 * 票库文件夹位于 Ticket_System_zero 项目目录下
 * 优先查找项目源码目录（Ticket_System_zero）下的票库，而不是 build 目录下的
 */
QString getTicketLibraryPath()
{
    const QString appDir = QApplication::applicationDirPath();
    const QString currentPath = QDir::currentPath();
    LOG(QString("开始查找票库目录，应用目录: %1").arg(appDir));
    LOG(QString("当前工作目录: %1").arg(currentPath));
    
    // 1. 优先：通过当前工作目录查找（通常是项目源码目录）
    QString currentPathTicketLibrary = QDir(currentPath).filePath("票库");
    QDir currentPathDir(currentPathTicketLibrary);
    if (currentPathDir.exists()) {
        QString absPath = QDir(currentPathTicketLibrary).absolutePath();
        LOG(QString("优先找到票库目录（当前工作目录）: %1").arg(absPath));
        return absPath;
    }
    
    // 2. 优先：通过查找 Ticket_System_zero 目录来定位票库
    // 从当前工作目录开始向上查找
    LOG("通过查找Ticket_System_zero目录来定位票库...");
    QDir searchDir(currentPath);
    for (int i = 0; i < 10; ++i) {
        QString currentSearchPath = searchDir.absolutePath();
        QString ticketSysPath = QDir(currentSearchPath).filePath("Ticket_System_zero");
        QDir ticketSysDir(ticketSysPath);
        
        LOGV(QString("检查Ticket_System_zero目录: %1, 存在: %2").arg(ticketSysPath).arg(ticketSysDir.exists() ? "是" : "否"));
        
        if (ticketSysDir.exists()) {
            QString ticketLibraryPath = QDir(ticketSysPath).filePath("票库");
            QDir ticketLibraryDir(ticketLibraryPath);
            LOGV(QString("检查票库目录: %1, 存在: %2").arg(ticketLibraryPath).arg(ticketLibraryDir.exists() ? "是" : "否"));
            if (ticketLibraryDir.exists()) {
                QString absPath = QDir(ticketLibraryPath).absolutePath();
                LOG(QString("通过Ticket_System_zero目录找到票库: %1").arg(absPath));
                return absPath;
            }
        }
        
        // 也检查当前目录本身是否是 Ticket_System_zero
        if (QDir(currentSearchPath).dirName() == "Ticket_System_zero") {
            QString ticketLibraryPath = QDir(currentSearchPath).filePath("票库");
            QDir ticketLibraryDir(ticketLibraryPath);
            if (ticketLibraryDir.exists()) {
                QString absPath = QDir(ticketLibraryPath).absolutePath();
                LOG(QString("当前目录就是Ticket_System_zero，找到票库: %1").arg(absPath));
                return absPath;
            }
        }
        
        if (!searchDir.cdUp() || currentSearchPath == searchDir.rootPath()) {
            break;
        }
    }
    
    // 3. 从应用目录向上查找 Ticket_System_zero 目录（排除 build 目录）
    LOG("从应用目录向上查找Ticket_System_zero目录...");
    QDir appSearchDir(appDir);
    for (int i = 0; i < 10; ++i) {
        QString currentSearchPath = appSearchDir.absolutePath();
        QString ticketSysPath = QDir(currentSearchPath).filePath("Ticket_System_zero");
        QDir ticketSysDir(ticketSysPath);
        
        // 跳过 build 目录及其子目录
        if (currentSearchPath.contains("/build/") || currentSearchPath.contains("\\build\\")) {
            LOGV(QString("跳过build目录: %1").arg(currentSearchPath));
            if (!appSearchDir.cdUp() || currentSearchPath == appSearchDir.rootPath()) {
                break;
            }
            continue;
        }
        
        LOGV(QString("检查Ticket_System_zero目录: %1, 存在: %2").arg(ticketSysPath).arg(ticketSysDir.exists() ? "是" : "否"));
        
        if (ticketSysDir.exists()) {
            QString ticketLibraryPath = QDir(ticketSysPath).filePath("票库");
            QDir ticketLibraryDir(ticketLibraryPath);
            LOGV(QString("检查票库目录: %1, 存在: %2").arg(ticketLibraryPath).arg(ticketLibraryDir.exists() ? "是" : "否"));
            if (ticketLibraryDir.exists()) {
                QString absPath = QDir(ticketLibraryPath).absolutePath();
                LOG(QString("从应用目录向上找到票库: %1").arg(absPath));
                return absPath;
            }
        }
        
        if (!appSearchDir.cdUp() || currentSearchPath == appSearchDir.rootPath()) {
            break;
        }
    }
    
    // 4. 最后回退：使用相对于当前工作目录的路径
    QString fallback = QDir(currentPath).filePath("票库");
    QString absFallback = QDir(fallback).absolutePath();
    LOG(QString("未找到票库目录，使用默认路径: %1").arg(absFallback));
    return absFallback;
}

/**
 * @brief 初始化票库文件夹结构
 * 检查票库文件夹是否存在，如果不存在则提示用户
 */
void MainWindow::initializeTicketLibraryFolders()
{
    QString ticketLibraryPath = getTicketLibraryPath();
    
    // 检查票库主文件夹是否存在
    QDir ticketLibraryDir(ticketLibraryPath);
    if (!ticketLibraryDir.exists()) {
        LOG(QString("警告: 票库文件夹不存在: %1").arg(ticketLibraryPath));
        // 不创建文件夹，只记录日志
        return;
    }
    
    LOG(QString("票库文件夹路径: %1").arg(ticketLibraryPath));
}

/**
 * @brief 保存到票库按钮点击：用户选择历史票或典型票，历史票时再选择哪个值，将当前票保存为 Excel 到对应目录
 */
void MainWindow::onSaveToTicketLibraryClicked()
{
    saveCurrentTicketData();
    QString ticketLibraryPath = getTicketLibraryPath();
    QDir libDir(ticketLibraryPath);
    if (!libDir.exists()) {
        QMessageBox::warning(this, QString::fromUtf8("票库不存在"),
            QString::fromUtf8("票库文件夹不存在：%1\n请先创建票库目录。").arg(ticketLibraryPath));
        return;
    }
    // 选择保存到：历史票 或 典型票
    QMessageBox msgBox(this);
    msgBox.setWindowTitle(QString::fromUtf8("保存到票库"));
    msgBox.setText(QString::fromUtf8("请选择保存到哪个票库："));
    QPushButton *historyBtn = msgBox.addButton(QString::fromUtf8("历史票"), QMessageBox::YesRole);
    QPushButton *standardBtn = msgBox.addButton(QString::fromUtf8("典型票"), QMessageBox::NoRole);
    msgBox.addButton(QString::fromUtf8("取消"), QMessageBox::RejectRole);
    msgBox.exec();
    QAbstractButton *clicked = msgBox.clickedButton();
    if (!clicked || clicked == msgBox.button(QMessageBox::Cancel))
        return;
    QString basePath;
    if (clicked == historyBtn) {
        QStringList valueList = getPersonnelManager()->getIssuingUnits();
        if (valueList.isEmpty()) {
            QMessageBox::warning(this, QString::fromUtf8("无法保存"), QString::fromUtf8("未加载到值列表，请先在设置中配置受令人.txt。"));
            return;
        }
        bool ok;
        QString selectedValue = QInputDialog::getItem(this, QString::fromUtf8("选择值"),
            QString::fromUtf8("请选择保存到历史票的哪个值："), valueList, 0, false, &ok);
        if (!ok || selectedValue.isEmpty()) return;
        QString historyPath = QDir(ticketLibraryPath).absoluteFilePath(QString::fromUtf8("历史票"));
        QString valuePath = QDir(historyPath).absoluteFilePath(selectedValue);
        QDir().mkpath(valuePath);
        basePath = valuePath;
    } else {
        QString standardPath = QDir(ticketLibraryPath).absoluteFilePath(QString::fromUtf8("典型票"));
        QDir().mkpath(standardPath);
        basePath = standardPath;
    }
    QString defaultFileName;
    if (currentTicket->ticketNumber.isEmpty()) {
        defaultFileName = QString("操作票_%1_%2.xlsx")
            .arg(currentTicket->operationTask)
            .arg(QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss"));
    } else {
        defaultFileName = QString("操作票_%1_%2.xlsx")
            .arg(currentTicket->ticketNumber)
            .arg(QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss"));
    }
    QString targetPath = QDir(basePath).absoluteFilePath(defaultFileName);
    if (QFile::exists(targetPath)) {
        int overwrite = QMessageBox::question(this, QString::fromUtf8("文件已存在"),
            QString::fromUtf8("该位置已存在同名文件，是否覆盖？"),
            QMessageBox::Yes | QMessageBox::No);
        if (overwrite != QMessageBox::Yes) return;
    }
    saveToExcel(targetPath, true, "");
}

/**
 * @brief 票库-历史票：打开票库浏览窗口（初始显示历史票）
 */
void MainWindow::onTicketLibraryHistoryClicked()
{
    showTicketLibraryDialog(QString::fromUtf8("历史票"));
}
/**
 * @brief 票库-典型票：打开票库浏览窗口（初始显示典型票）
 */
void MainWindow::onTicketLibraryStandardClicked()
{
    showTicketLibraryDialog(QString::fromUtf8("典型票"));
}
/**
 * @brief 从文件导入票
 * 复用onImportFromExcelClicked的逻辑，但使用指定的文件路径
 * @param filePath Excel文件路径
 * @param preserveTaskName 如果为true，保留当前任务名称，不从Excel文件中读取
 * @param asTemplate 如果为true（从典型票导入），导入后清空编号并套用默认时间
 */
void MainWindow::importTicketFromFile(const QString &filePath, bool preserveTaskName, bool asTemplate)
{
    if (filePath.isEmpty() || !QFile::exists(filePath)) {
        QMessageBox::warning(this, "错误", QString("文件不存在：%1").arg(filePath));
        return;
    }
    
#ifdef QXLSX_LIBRARY
    QString actualFileName = filePath;  // 实际要读取的文件名
    QString tempXlsxFile;  // 临时转换后的.xlsx文件路径
    
    // 检查文件扩展名，如果是.xls，需要转换为.xlsx
    QFileInfo fileInfo(filePath);
    if (fileInfo.suffix().toLower() == "xls") {
        LOG("检测到.xls文件，开始转换为.xlsx格式...");
        
#ifdef Q_OS_WIN
        // 使用COM接口转换.xls为.xlsx
        QAxObject *excel = nullptr;
        QAxObject *workbooks = nullptr;
        QAxObject *workbook = nullptr;
        
        try {
            // 尝试创建Excel应用程序对象
            QStringList excelProgIDs;
            excelProgIDs << "Excel.Application" << "ET.Application" << "Ket.Application";
            
            bool excelCreated = false;
            QString lastError;
            
            for (const QString &progID : excelProgIDs) {
                try {
                    excel = new QAxObject(progID, this);
                    if (excel && !excel->isNull()) {
                        QApplication::processEvents();
                        QThread::msleep(200);
                        
                        QVariant var = excel->property("Name");
                        if (var.isValid() && !var.toString().isEmpty()) {
                            excelCreated = true;
                            break;
                        } else {
                            delete excel;
                            excel = nullptr;
                        }
                    }
                } catch (...) {
                    if (excel) {
                        delete excel;
                        excel = nullptr;
                    }
                }
                QApplication::processEvents();
                QThread::msleep(100);
            }
            
            if (!excelCreated || !excel) {
                QMessageBox::warning(this, "错误", "无法创建Excel应用程序对象。\n\n请确保已安装Microsoft Excel或WPS Office。");
                return;
            }
            
            // 设置Excel属性
            excel->setProperty("Visible", false);
            excel->setProperty("DisplayAlerts", false);
            excel->setProperty("ScreenUpdating", false);
            
            // 获取工作簿集合
            workbooks = excel->querySubObject("Workbooks");
            if (!workbooks) {
                throw QString("无法获取Excel工作簿集合");
            }
            
            // 打开.xls文件
            workbook = workbooks->querySubObject("Open(const QString&)", filePath);
            if (!workbook) {
                throw QString("无法打开.xls文件");
            }
            
            // 生成临时.xlsx文件路径（使用桌面路径，避免中文路径问题）
            QString desktopPath = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
            if (desktopPath.isEmpty()) {
                // 如果无法获取桌面路径，回退到临时目录
                desktopPath = QDir::temp().absolutePath();
            }
            QString baseName = fileInfo.baseName();
            tempXlsxFile = QDir(desktopPath).absoluteFilePath(QString("%1_temp_%2.xlsx")
                .arg(baseName)
                .arg(QDateTime::currentDateTime().toString("yyyyMMddhhmmsszzz")));
            
            // 转换为绝对路径和原生路径分隔符
            QString absolutePath = QFileInfo(tempXlsxFile).absoluteFilePath();
            QString nativePath = QDir::toNativeSeparators(absolutePath);
            LOG(QString("临时文件路径: %1").arg(nativePath));
            
            // 保存为.xlsx格式（xlOpenXMLWorkbook = 51）
            workbook->dynamicCall("SaveAs(const QString&, int)", nativePath, 51);
            
            QApplication::processEvents();
            QThread::msleep(500);  // 等待保存完成
            
            // 关闭工作簿
            workbook->dynamicCall("Close(bool)", false);
            workbook = nullptr;
            
            QApplication::processEvents();
            QThread::msleep(300);
            
            // 退出Excel
            excel->dynamicCall("Quit()");
            excel = nullptr;
            
            QApplication::processEvents();
            QThread::msleep(800);  // 等待Excel完全退出
            
            // 验证转换后的文件是否存在（使用绝对路径）
            if (!QFile::exists(absolutePath)) {
                throw QString("转换后的.xlsx文件不存在\n\n文件路径: %1").arg(absolutePath);
            }
            
            actualFileName = absolutePath;
            LOG(QString("转换成功，临时文件：%1").arg(absolutePath));
            
        } catch (const QString &error) {
            LOG("转换失败: " + error);
            QMessageBox::warning(this, "转换失败", QString("无法将.xls文件转换为.xlsx格式：\n\n%1\n\n请确保已安装Microsoft Excel或WPS Office。").arg(error));
            
            // 清理
            if (workbook) {
                try { workbook->dynamicCall("Close(bool)", false); } catch (...) {}
                delete workbook;
            }
            if (workbooks) {
                delete workbooks;
            }
            if (excel) {
                try { excel->dynamicCall("Quit()"); } catch (...) {}
                delete excel;
            }
            
            return;
        } catch (...) {
            LOG("转换失败: 未知错误");
            QMessageBox::warning(this, "转换失败", "无法将.xls文件转换为.xlsx格式。\n\n请确保已安装Microsoft Excel或WPS Office。");
            
            // 清理
            if (workbook) {
                try { workbook->dynamicCall("Close(bool)", false); } catch (...) {}
                delete workbook;
            }
            if (workbooks) {
                delete workbooks;
            }
            if (excel) {
                try { excel->dynamicCall("Quit()"); } catch (...) {}
                delete excel;
            }
            
            return;
        }
#else
        QMessageBox::warning(this, "不支持", "在非Windows系统上无法自动转换.xls文件。\n\n请手动将.xls文件转换为.xlsx格式后再导入。");
        return;
#endif
    }
    
    try {
        // 打开Excel文件（可能是原始.xlsx或转换后的临时文件）
        QXlsx::Document xlsx(actualFileName);
        if (!xlsx.load()) {
            QMessageBox::warning(this, "错误", QString("无法打开Excel文件：%1\n\n请检查文件格式是否正确。").arg(actualFileName));
            // 如果使用了临时文件，删除它
            if (!tempXlsxFile.isEmpty() && QFile::exists(tempXlsxFile)) {
                QFile::remove(tempXlsxFile);
            }
            return;
        }
        
        // 获取第一个工作表
        QStringList sheetNames = xlsx.sheetNames();
        if (sheetNames.isEmpty()) {
            QMessageBox::warning(this, "错误", "Excel文件中没有工作表。");
            return;
        }
        xlsx.selectSheet(sheetNames.first());
        QXlsx::Worksheet *sheet = xlsx.currentWorksheet();
        if (!sheet) {
            QMessageBox::warning(this, "错误", "无法获取Excel工作表。");
            return;
        }
        
        LOG("========== 开始从票库导入数据 ==========");
        LOG("文件路径: " + filePath);
        
        // 1. 读取基本信息（与onImportFromExcelClicked相同的逻辑）
        LOG("读取基本信息...");
        QString ticketNumber = xlsx.read("G3").toString().trimmed();
        QString issuingUnit = xlsx.read("C5").toString().trimmed();
        QString issuer = xlsx.read("G5").toString().trimmed();
        QString recipient = xlsx.read("C6").toString().trimmed();
        QString orderTimeStr = xlsx.read("G6").toString().trimmed();
        QString startTimeStr = xlsx.read("C7").toString().trimmed();
        QString endTimeStr = xlsx.read("G7").toString().trimmed();
        QString operationTask = xlsx.read("C8").toString().trimmed();
        
        LOGV("编号: " + ticketNumber);
        LOGV("发令单位: " + issuingUnit);
        LOGV("发令人: " + issuer);
        LOGV("受令人: " + recipient);
        LOGV("受令时间: " + orderTimeStr);
        LOGV("操作开始时间: " + startTimeStr);
        LOGV("操作结束时间: " + endTimeStr);
        LOGV("操作任务: " + operationTask);
        
        // 解析日期时间（格式：yyyy年MM月dd日hh时mm分）
        QDate minDate(1900, 1, 1);
        QDateTime orderTime;
        QDateTime startTime;
        QDateTime endTime;
        
        auto parseDateTime = [](const QString &str) -> QDateTime {
            if (str.isEmpty()) {
                return QDateTime();
            }
            // 格式：yyyy年MM月dd日hh时mm分
            QRegExp regex(R"((\d{4})年(\d{1,2})月(\d{1,2})日(\d{1,2})时(\d{1,2})分)");
            if (regex.indexIn(str) >= 0) {
                int year = regex.cap(1).toInt();
                int month = regex.cap(2).toInt();
                int day = regex.cap(3).toInt();
                int hour = regex.cap(4).toInt();
                int minute = regex.cap(5).toInt();
                return QDateTime(QDate(year, month, day), QTime(hour, minute));
            }
            return QDateTime();
        };
        
        orderTime = parseDateTime(orderTimeStr);
        startTime = parseDateTime(startTimeStr);
        endTime = parseDateTime(endTimeStr);
        
        // 2. 读取操作步骤（智能录入：先判B列是否数字，再判描述是否完整；不写死行数，按块边界扩展）
        LOG("读取操作步骤...");
        QList<OperationStep> importedSteps;
        
        // 块边界：每组从 start 到下一组 start-1，多出的空白行也能录进去
        static const int blockStarts[] = {10, 31, 57, 83, 109, 135, 161, 187, 213, 239};
        static const int blockEnds[]   = {30, 56, 82, 108, 134, 160, 186, 212, 238, 264};
        const int numBlocks = 10;
        QList<int> allRows;
        QSet<int> blockFirstRows;
        for (int b = 0; b < numBlocks; b++) {
            for (int r = blockStarts[b]; r <= blockEnds[b]; r++) {
                allRows.append(r);
            }
            blockFirstRows.insert(blockStarts[b]);
        }
        
        auto readB = [&xlsx](int row) -> QVariant { return xlsx.read(row, 2); };
        auto readC = [&xlsx](int row) -> QString {
            QString s = xlsx.read(row, 3).toString().trimmed();
            s.replace(QChar(0xFEFF), ' ');
            s.replace(QChar(0x00A0), ' ');
            s.replace(QChar(0x200B), ' ');
            s.replace(QChar(0x200C), ' ');
            s.replace(QChar(0x200D), ' ');
            s.replace(QChar(0x3000), ' ');
            return s.simplified();
        };
        auto hasSequenceNum = [](const QVariant &v, int *outSeq) -> bool {
            QString s = v.toString().trimmed();
            if (s.isEmpty()) return false;
            bool ok;
            int n = s.toInt(&ok);
            if (!ok || n <= 0) return false;
            if (outSeq) *outSeq = n;
            return true;
        };
        
        for (int i = 0; i < allRows.size(); i++) {
            int row = allRows[i];
            QVariant bVal = readB(row);
            int sequence = 0;
            bool hasSeq = hasSequenceNum(bVal, &sequence);
            QString description = readC(row);
            
            if (hasSeq) {
                if (description.isEmpty())
                    continue;
                // 新步骤：先加入，再判断是否完整（有句号且下一行B有数字）；不完整则读延续行
                LOGV(QString("导入步骤 行%1: 序号=%2 新步骤 [%3]").arg(row).arg(sequence).arg(description.left(30)));
                OperationStep step;
                step.sequence = sequence;
                step.description = description;
                step.rehearsed = false;
                step.completed = false;
                importedSteps.append(step);
                i++;
                // 延续行：仅当本步骤描述尚无句号时，找“无顺序列+有句号”的行才当作延续行；本组首行若有句号也可能是延续行（跨组延续）
                while (i < allRows.size()) {
                    if (importedSteps.last().description.contains(QChar(0x3002)))
                        break;  // 本步骤已有句号，为完整行
                    int nextRow = allRows[i];
                    bool nextIsBlockFirst = blockFirstRows.contains(nextRow);
                    bool nextBEmpty = !hasSequenceNum(readB(nextRow), nullptr);
                    if (nextIsBlockFirst && nextBEmpty) {
                        // 下一行是本组首行且B为空：可能是表头（如“操作项目”）或跨组延续行（有句号）
                        QString nextC = readC(nextRow);
                        if (!nextC.isEmpty() && nextC.contains(QChar(0x3002))) {
                            LOG(QString("导入步骤 行%1: 延续行(跨组首行) 追加到上一步 [%2]").arg(nextRow).arg(nextC.left(30)));
                            importedSteps.last().description += nextC;
                        }
                        i++;
                        break;  // 本组首行只处理一次，之后结束本步骤
                    }
                    if (hasSequenceNum(readB(nextRow), nullptr))
                        break;  // 下一行有序号，不追加
                    QString nextC = readC(nextRow);
                    if (!nextC.isEmpty() && nextC.contains(QChar(0x3002))) {
                        LOG(QString("导入步骤 行%1: 延续行 追加到上一步 [%2]").arg(nextRow).arg(nextC.left(30)));
                        importedSteps.last().description += nextC;
                    }
                    i++;
                }
                i--;  // 外循环末尾会 i++，回退一次
            } else {
                // B为空：表头或延续行
                if (description.isEmpty())
                    continue;
                // 本组首行B为空：可能是表头（如“操作项目”无句号）或跨组延续行（有句号）
                if (blockFirstRows.contains(row)) {
                    if (description.contains(QChar(0x3002)) && !importedSteps.isEmpty() && !importedSteps.last().description.contains(QChar(0x3002))) {
                        LOG(QString("导入步骤 行%1: 延续行(跨组首行) 追加到上一步 [%2]").arg(row).arg(description.left(30)));
                        importedSteps.last().description += description;
                    } else {
                        LOG(QString("导入步骤 行%1: 跳过表头(本组首行) [%2]").arg(row).arg(description));
                    }
                    continue;
                }
                if (importedSteps.isEmpty())
                    continue;
                if (importedSteps.last().description.contains(QChar(0x3002)))
                    continue;
                if (!description.contains(QChar(0x3002)))
                    continue;
                LOG(QString("导入步骤 行%1: 延续行 追加到上一步 [%2]").arg(row).arg(description.left(30)));
                importedSteps.last().description += description;
            }
        }
        
        // 按序号排序（因为多组布局可能导致顺序混乱）
        std::sort(importedSteps.begin(), importedSteps.end(), 
                  [](const OperationStep &a, const OperationStep &b) {
                      return a.sequence < b.sequence;
                  });
        
        // 重新编号，确保序号连续（从1开始）
        for (int i = 0; i < importedSteps.size(); i++) {
            importedSteps[i].sequence = i + 1;
        }
        
        LOG(QString("读取到 %1 个操作步骤").arg(importedSteps.size()));
        
        // 3. 读取备注和签名（需要计算位置）
        LOG("读取备注和签名...");
        QString remarks;
        QString operatorName;
        QString supervisorName;
        QString dutyOfficerName;
        
        // 根据操作步骤数量计算备注和签名的位置（与保存逻辑一致）
        int totalSteps = importedSteps.size();
        int remarkRow = 0;
        int signatureRow = 0;
        
        if (totalSteps <= 14) {
            // 只有第一组，备注固定在25行，签名在26行
            remarkRow = 25;
            signatureRow = 26;
        } else {
            // 有多组，需要计算最后一组的起始行
            static const int groupStartRows[] = {10, 31, 57, 83, 109, 135, 161, 187, 213, 239};
            
            // 计算最后一组索引
            int lastGroupIndex = 0;
            if (totalSteps <= 14) {
                lastGroupIndex = 0;  // 第一组
            } else if (totalSteps <= 33) {
                lastGroupIndex = 1;  // 第二组
            } else {
                // 第三组及以后：第一组14项，第二组19项，第三组及以后每组19项
                int remainingSteps = totalSteps - 14 - 19;  // 第三组及以后的步骤数
                lastGroupIndex = 2 + (remainingSteps / 19);  // 最后一组的索引（0表示第一组，1表示第二组...）
            }
            
            if (lastGroupIndex < 10) {
                int lastGroupStartRow = groupStartRows[lastGroupIndex];
                // 备注行 = 最后一组起始行 + 20
                remarkRow = lastGroupStartRow + 20;
                // 签名行 = 备注行 + 1
                signatureRow = remarkRow + 1;
            } else {
                // 超出10组，使用规律计算
                int lastGroupStartRow = 239 + (lastGroupIndex - 9) * 26;
                remarkRow = lastGroupStartRow + 20;
                signatureRow = remarkRow + 1;
            }
        }
        
        // 读取备注（B列，列索引2，合并单元格B到I列，数据在B列）
        remarks = xlsx.read(remarkRow, 2).toString().trimmed();
        
        // 读取签名（签名行，操作人B到C列，监护人E到F列，值班负责人H到I列）
        operatorName = xlsx.read(signatureRow, 2).toString().trimmed();      // B列
        supervisorName = xlsx.read(signatureRow, 5).toString().trimmed();  // E列
        dutyOfficerName = xlsx.read(signatureRow, 8).toString().trimmed(); // H列
        
        LOGV("备注: " + remarks);
        LOGV("操作人: " + operatorName);
        LOGV("监护人: " + supervisorName);
        LOGV("值班负责人: " + dutyOfficerName);
        
        // 确认导入
        QString confirmMsg = QString("将导入以下数据：\n\n")
            + QString("编号: %1\n").arg(ticketNumber.isEmpty() ? "(空)" : ticketNumber)
            + QString("发令单位: %1\n").arg(issuingUnit.isEmpty() ? "(空)" : issuingUnit)
            + QString("发令人: %1\n").arg(issuer.isEmpty() ? "(空)" : issuer)
            + QString("受令人: %1\n").arg(recipient.isEmpty() ? "(空)" : recipient)
            + QString("操作任务: %1\n").arg(operationTask.isEmpty() ? "(空)" : operationTask)
            + QString("操作步骤: %1 个\n\n").arg(importedSteps.size())
            + "注意：这将替换当前的所有数据。是否继续？";
        
        int ret = QMessageBox::question(this, "确认导入", confirmMsg, QMessageBox::Yes | QMessageBox::No);
        if (ret != QMessageBox::Yes) {
            // 如果使用了临时转换文件，删除它
            if (!tempXlsxFile.isEmpty() && QFile::exists(tempXlsxFile)) {
                QFile::remove(tempXlsxFile);
            }
            return;
        }
        
        // 4. 填充到UI和数据结构（与onImportFromExcelClicked相同的逻辑）
        LOG("填充数据到UI...");
        
        // 基本信息
        ticketNumberEdit->setText(ticketNumber);
        
        // 发令单位（下拉框）
        int unitIndex = issuingUnitEdit->findText(issuingUnit);
        if (unitIndex >= 0) {
            issuingUnitEdit->setCurrentIndex(unitIndex);
        } else {
            issuingUnitEdit->setCurrentIndex(-1);
        }
        
        // 发令人、受令人（需要先更新下拉框列表，然后设置）
        updatePersonnelCombos();
        int issuerIndex = issuerEdit->findText(issuer);
        if (issuerIndex >= 0) {
            issuerEdit->setCurrentIndex(issuerIndex);
        } else {
            issuerEdit->setCurrentIndex(-1);
        }
        int recipientIndex = recipientEdit->findText(recipient);
        if (recipientIndex >= 0) {
            recipientEdit->setCurrentIndex(recipientIndex);
        } else {
            recipientEdit->setCurrentIndex(-1);
        }
        
        // 日期时间：从票库导入的时间视为用户设置的时间
        // 如果时间有效，设置为导入的时间；如果无效，设置为当前时间（默认值）
        QDateTime currentDateTime = QDateTime::currentDateTime();
        if (orderTime.isValid() && orderTime.date() != minDate) {
            // 导入有效时间时，允许信号触发（因为这是用户导入的数据）
            if (orderDatePicker) orderDatePicker->setSelectedDate(orderTime.date());
            if (orderTimePicker) orderTimePicker->setTime(orderTime.time());
            orderTimeModifiedByUser = true;  // 从票库导入的时间视为用户设置
        } else {
            // 无效时间设置为当前时间（默认值），阻止信号触发，标志为 false
            if (orderDatePicker) {
                orderDatePicker->blockSignals(true);
                orderDatePicker->setSelectedDate(currentDateTime.date());
                orderDatePicker->blockSignals(false);
            }
            if (orderTimePicker) {
                orderTimePicker->blockSignals(true);
                orderTimePicker->setTime(currentDateTime.time());
                orderTimePicker->blockSignals(false);
            }
            orderTimeModifiedByUser = false;
        }
        
        if (startTime.isValid() && startTime.date() != minDate) {
            if (operationStartDatePicker) operationStartDatePicker->setSelectedDate(startTime.date());
            if (operationStartTimePicker) operationStartTimePicker->setTime(startTime.time());
            operationStartTimeModifiedByUser = true;  // 从票库导入的时间视为用户设置
        } else {
            if (operationStartDatePicker) {
                operationStartDatePicker->blockSignals(true);
                operationStartDatePicker->setSelectedDate(currentDateTime.date());
                operationStartDatePicker->blockSignals(false);
            }
            if (operationStartTimePicker) {
                operationStartTimePicker->blockSignals(true);
                operationStartTimePicker->setTime(currentDateTime.time());
                operationStartTimePicker->blockSignals(false);
            }
            operationStartTimeModifiedByUser = false;
        }
        
        if (endTime.isValid() && endTime.date() != minDate) {
            if (operationEndDatePicker) operationEndDatePicker->setSelectedDate(endTime.date());
            if (operationEndTimePicker) operationEndTimePicker->setTime(endTime.time());
            operationEndTimeModifiedByUser = true;  // 从票库导入的时间视为用户设置
        } else {
            if (operationEndDatePicker) {
                operationEndDatePicker->blockSignals(true);
                operationEndDatePicker->setSelectedDate(currentDateTime.date());
                operationEndDatePicker->blockSignals(false);
            }
            if (operationEndTimePicker) {
                operationEndTimePicker->blockSignals(true);
                operationEndTimePicker->setTime(currentDateTime.time());
                operationEndTimePicker->blockSignals(false);
            }
            operationEndTimeModifiedByUser = false;
        }
        
        // 操作任务（两级下拉框：分类 + 任务）
        if (!preserveTaskName) {
            if (!operationTask.isEmpty()) {
                // 解析完整任务名 -> 分类 + 任务名
                QPair<QString, QString> parts = OperationTaskConfig::parseFullTaskName(operationTask);
                if (!parts.first.isEmpty() && !parts.second.isEmpty()) {
                    // 设置分类下拉框
                    int catIdx = taskCategoryCombo->findText(parts.first);
                    if (catIdx >= 0) {
                        taskCategoryCombo->setCurrentIndex(catIdx);
                    }
                    // 设置任务下拉框（onTaskCategoryChanged 已填充列表）
                    QLineEdit *taskLineEdit = operationTaskCombo->lineEdit();
                    if (taskLineEdit) {
                        disconnect(taskLineEdit, &QLineEdit::textChanged, this, nullptr);
                        taskLineEdit->setText(parts.second);
                        connect(taskLineEdit, &QLineEdit::textChanged, this, [this](const QString &text) {
                            filterOperationTasksSimple(text, m_allTasks);
                        });
                    }
                    int taskIdx = operationTaskCombo->findText(parts.second);
                    if (taskIdx >= 0) {
                        operationTaskCombo->setCurrentIndex(taskIdx);
                    }
                }
                currentTicket->operationTask = operationTask;
            } else {
                QLineEdit *taskLineEdit = operationTaskCombo->lineEdit();
                if (taskLineEdit) {
                    taskLineEdit->clear();
                }
                operationTaskCombo->setCurrentIndex(-1);
                currentTicket->operationTask = "";
            }
        }
        // 如果 preserveTaskName 为 true，只更新 UI 显示，不覆盖 currentTicket->operationTask
        else {
            if (operationTaskCombo && operationTaskCombo->lineEdit() && !m_currentTaskCategory.isEmpty()) {
                QString currentTaskName = currentTicket->operationTask;
                if (!currentTaskName.isEmpty()) {
                    QPair<QString, QString> parts = OperationTaskConfig::parseFullTaskName(currentTaskName);
                    if (!parts.second.isEmpty()) {
                        QLineEdit *taskLineEdit = operationTaskCombo->lineEdit();
                        if (taskLineEdit) {
                            disconnect(taskLineEdit, &QLineEdit::textChanged, this, nullptr);
                            taskLineEdit->setText(parts.second);
                            connect(taskLineEdit, &QLineEdit::textChanged, this, [this](const QString &text) {
                                filterOperationTasksSimple(text, m_allTasks);
                            });
                        }
                        int index = operationTaskCombo->findText(parts.second);
                        if (index >= 0) {
                            operationTaskCombo->setCurrentIndex(index);
                        }
                    }
                }
            }
        }
        
        // 操作步骤
        currentTicket->steps = importedSteps;
        
        // 备注和签名
        remarksEdit->setPlainText(remarks);
        operatorEdit->setText(operatorName);
        supervisorEdit->setText(supervisorName);
        dutyOfficerEdit->setText(dutyOfficerName);
        
        // 从典型票导入：清空编号、套用默认时间（当作新建一张票）
        if (asTemplate) {
            ticketNumberEdit->clear();
            applyDefaultTimes();
        }

        // 保存到currentTicket对象（更新其他字段）
        saveCurrentTicketData();
        
        // 刷新表格显示
        currentPage = 1;
        updateStepsTable();
        
        LOG("========== 票库导入完成 ==========");
        QMessageBox::information(this, "导入成功", 
            QString("成功从票库导入数据：\n\n")
            + QString("编号: %1\n").arg(ticketNumber.isEmpty() ? "(空)" : ticketNumber)
            + QString("操作任务: %1\n").arg(operationTask.isEmpty() ? "(空)" : operationTask)
            + QString("操作步骤: %1 个").arg(importedSteps.size()));
        
        // 如果使用了临时转换文件，删除它
        if (!tempXlsxFile.isEmpty() && QFile::exists(tempXlsxFile)) {
            if (QFile::remove(tempXlsxFile)) {
                LOG(QString("已删除临时文件：%1").arg(tempXlsxFile));
            } else {
                LOG(QString("警告：无法删除临时文件：%1").arg(tempXlsxFile));
            }
        }
        
    } catch (const QString &error) {
        LOG("票库导入错误: " + error);
        QMessageBox::critical(this, "导入错误", QString("从票库导入Excel文件时发生错误：\n\n%1").arg(error));
        
        // 如果使用了临时转换文件，删除它
        if (!tempXlsxFile.isEmpty() && QFile::exists(tempXlsxFile)) {
            QFile::remove(tempXlsxFile);
        }
    } catch (...) {
        LOG("票库导入错误: 未知异常");
        QMessageBox::critical(this, "导入错误", "从票库导入Excel文件时发生未知错误。");
        
        // 如果使用了临时转换文件，删除它
        if (!tempXlsxFile.isEmpty() && QFile::exists(tempXlsxFile)) {
            QFile::remove(tempXlsxFile);
        }
    }
#else
    QMessageBox::warning(this, "不支持", "当前编译版本不支持Excel文件读取。\n\n请使用支持QXlsx库的版本。");
#endif
}
