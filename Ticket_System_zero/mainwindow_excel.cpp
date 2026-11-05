/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
#include "mainwindow.h"
#include "logger/logger.h"
#include "excel/ticketlayout.h"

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
#include "xlsxzipreader_p.h"
#include "xlsxzipwriter_p.h"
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

#ifdef QXLSX_LIBRARY
/**
 * @brief 把模板里的 drawing1.xml 写回生成的文件（恢复"盖章处"文本框）
 *
 * 模板右上角的"盖章处"是一个文本框（DrawingML），QXlsx 保存时会保留 drawing 部件的外壳，
 * 但会把文本框的文字、颜色、边框全部丢掉，导致生成/打印的票面没有盖章处。
 * 这里在 QXlsx 保存完成后，用模板中的 drawing1.xml 原样覆盖生成文件里的同名部件。
 *
 * @return 替换成功返回 true
 */
static bool restoreTemplateDrawing(const QString &savedPath, const QString &templatePath)
{
    const QString drawingPart = QStringLiteral("xl/drawings/drawing1.xml");

    // 先把两个包的内容读进内存，并及时销毁 ZipReader：
    // ZipReader 会一直占用文件句柄，不先释放会导致后面的删除/重命名失败。
    QByteArray templateDrawing;
    QList<QPair<QString, QByteArray>> savedParts;
    {
        QXlsx::ZipReader templateZip(templatePath);
        QXlsx::ZipReader savedZip(savedPath);
        if (!templateZip.exists() || !savedZip.exists()) {
            return false;
        }
        if (!templateZip.filePaths().contains(drawingPart) ||
            !savedZip.filePaths().contains(drawingPart)) {
            return false;
        }

        templateDrawing = templateZip.fileData(drawingPart);
        if (templateDrawing.isEmpty()) {
            return false;
        }

        const QStringList parts = savedZip.filePaths();
        for (const QString &part : parts) {
            savedParts.append(qMakePair(part, savedZip.fileData(part)));
        }
    }

    const QString tempPath = savedPath + QStringLiteral(".restore");
    QFile::remove(tempPath);
    {
        QXlsx::ZipWriter writer(tempPath);
        for (const auto &part : savedParts) {
            writer.addFile(part.first, part.first == drawingPart ? templateDrawing : part.second);
        }
        writer.close();
        if (writer.error()) {
            QFile::remove(tempPath);
            return false;
        }
    }

    if (!QFile::remove(savedPath)) {
        QFile::remove(tempPath);
        return false;
    }
    return QFile::rename(tempPath, savedPath);
}
#endif // QXLSX_LIBRARY

//=============================================================================
// mainwindow_excel.cpp — 操作票与 Excel 的交互（导入 / 导出 / 打印）
//=============================================================================
// 【本文件包含的功能】
//   printWithExcel()            打印 / 打印预览：先按模板生成临时 .xlsx，再通过 WPS/Excel 的 COM 打印
//   findExcelTemplatePath()     在程序目录、当前目录及其上级目录查找"空白操作票"模板
//   logTemplateLayout()         探测模板版式并写入日志（只读，不参与实际写入）
//   saveToExcel()               保存入口：编译了 QXlsx 时走 QXlsx，否则退回 COM
//   saveToExcelWithQXlsx()      QXlsx 写入实现（当前实际使用的保存方式）
//   saveToExcelWithCOM()        COM 写入实现（仅在没有 QXlsx 时兜底）
//   onImportFromExcelClicked()  从 Excel 导入票面与步骤（.xls 先经 COM 转成 .xlsx）
//   onImportFromTextClicked()   从"序号:描述"格式的文本文件导入步骤
//
// 【关于模板版式】
//   每页的布局（页首行、可用步骤行数、"转下页"行、备注行、签名行）目前仍以
//   常量硬编码在 saveToExcelWithQXlsx() 中，模板一改动（加行、改行高、换表头）
//   就会出现步骤错位、漏项。
//   excel/ticketlayout.* 已经可以从模板中的"顺序""备注"等标签自动探测这些位置，
//   现阶段只把探测结果写进日志、用于和硬编码比对，确认一致后再替换写入逻辑。
//
// 【依赖】
//   QXlsx（读写 .xlsx）、Windows COM（打印/预览、.xls 转换）、currentTicket 数据
//=============================================================================

void MainWindow::printWithExcel(bool usePreview)
{
#ifdef Q_OS_WIN
    // 通过Excel COM接口打印或预览
    QString actionType = usePreview ? "打印预览" : "打印";
    
    // 保存当前数据
    saveCurrentTicketData();
    
    // 创建临时Excel文件路径（使用桌面路径，避免中文路径问题）
    QString desktopPath = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    if (desktopPath.isEmpty()) {
        // 如果无法获取桌面路径，回退到临时目录
        desktopPath = QDir::temp().absolutePath();
    }
    QString tempExcelPath = QDir(desktopPath).absoluteFilePath(QString("temp_print_ticket_%1.xlsx").arg(QDateTime::currentDateTime().toString("yyyyMMddhhmmsszzz")));
    
    try {
        // 步骤1：生成临时Excel文件
        try {
#ifdef QXLSX_LIBRARY
            saveToExcelWithQXlsx(tempExcelPath, false, "");  // 使用QXlsx生成临时Excel文件
#elif defined(Q_OS_WIN)
            saveToExcelWithCOM(tempExcelPath, false, "");  // 使用COM接口生成临时Excel文件
#else
            saveToExcel(tempExcelPath, false, "");  // 非Windows平台使用默认方法
#endif
        } catch (const QString &excelError) {
            QString errorMsg = QString("生成临时Excel文件时发生错误：\n\n%1\n\n文件路径: %2").arg(excelError).arg(tempExcelPath);
            throw errorMsg;
        } catch (...) {
            QString errorMsg = QString("生成临时Excel文件时发生未知错误\n\n文件路径: %1").arg(tempExcelPath);
            throw errorMsg;
        }
        
        // 等待文件完全写入
        QApplication::processEvents();
        QThread::msleep(1000);
        
        // 验证临时Excel文件是否存在
        if (!QFile::exists(tempExcelPath)) {
            throw QString("无法创建临时Excel文件\n\n文件路径: %1\n\n请检查：\n1. 是否有写入权限\n2. 磁盘空间是否充足\n3. 文件是否被其他程序占用").arg(tempExcelPath);
        }
        
        LOG(QString("步骤2: 打开Excel并%1...").arg(actionType));
        
        // 初始化COM
        HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        bool comInitialized = (hr == S_OK || hr == S_FALSE);
        if (hr != S_OK && hr != S_FALSE) {
            throw QString("无法初始化COM组件，错误代码: 0x%1").arg(hr, 0, 16);
        }
        
        // 步骤2：打开Excel并打印/预览
        QAxObject *excel = nullptr;
        QAxObject *workbooks = nullptr;
        QAxObject *workbook = nullptr;
        QAxObject *worksheet = nullptr;
        
        try {
            // 优先使用WPS Office（ET.Application和Ket.Application）
            QStringList wpsProgIDs;
            wpsProgIDs << "ET.Application";
            wpsProgIDs << "Ket.Application";
            
            bool excelCreated = false;
            for (const QString &progID : wpsProgIDs) {
                LOG(QString("尝试创建WPS Office: %1").arg(progID));
                excel = new QAxObject(progID);
                if (excel) {
                    QApplication::processEvents();
                    QThread::msleep(500);
                    QVariant var = excel->property("Name");
                    if (var.isValid() && !var.toString().isEmpty()) {
                        LOG(QString("成功创建WPS Office: %1").arg(var.toString()));
                        excelCreated = true;
                        break;
                    } else {
                        delete excel;
                        excel = nullptr;
                    }
                }
            }
            
            if (!excelCreated || !excel) {
                throw QString("无法创建WPS Office应用程序对象。请确保已安装WPS Office。");
            }
            
            // 预览时需要显示窗口
            excel->setProperty("Visible", usePreview);
            excel->setProperty("DisplayAlerts", false);
            
            // 打开临时Excel文件
            workbooks = excel->querySubObject("Workbooks");
            if (!workbooks) {
                throw QString("无法获取WPS Office工作簿集合");
            }
            
            // 转换为绝对路径，确保路径正确
            QString absolutePath = QFileInfo(tempExcelPath).absoluteFilePath();
            QString nativePath = QDir::toNativeSeparators(absolutePath);
            LOG("打开临时Excel文件: " + nativePath);
            
            // 检查文件是否存在
            QFileInfo fileInfo(absolutePath);
            if (!fileInfo.exists()) {
                throw QString("临时Excel文件不存在: %1").arg(absolutePath);
            }
            
            QApplication::processEvents();
            QThread::msleep(500);
            
            // 使用WPS Office打开文件
            LOG("使用WPS Office打开文件...");
            QVariant openResult = workbooks->dynamicCall("Open(const QString&)", nativePath);
            QApplication::processEvents();
            QThread::msleep(800);  // WPS需要更长的等待时间
            
            // 检查是否成功打开
            QAxObject *testWorkbook = excel->querySubObject("ActiveWorkbook");
            if (!testWorkbook || testWorkbook->isNull()) {
                if (testWorkbook) delete testWorkbook;
                throw QString("无法打开临时Excel文件\n\n"
                            "WPS Office无法打开文件，请检查：\n"
                            "1. 文件是否被其他程序占用\n"
                            "2. 文件路径是否正确\n"
                            "3. WPS Office是否正常运行\n\n"
                            "文件路径: %1").arg(nativePath);
            }
            
            LOG("✓ WPS Office成功打开文件");
            delete testWorkbook;
            
            LOG("✓ 文件打开成功");
            
            workbook = excel->querySubObject("ActiveWorkbook");
            if (!workbook) {
                throw QString("无法获取活动工作簿");
            }
            
            worksheet = workbook->querySubObject("ActiveSheet");
            if (!worksheet) {
                throw QString("无法获取活动工作表");
            }
            
            LOG(QString("步骤3: 执行%1...").arg(actionType));

            // ===== 只打印实际用到的页 =====
            // 模板共有 10 页的边框/合并单元格，未写入数据的页也会被 Excel 当成有效区域打印出来
            // （实测整表 A1:R260 会被 WPS 算成 30 页，A1:I260 是 10 页）。
            // 这里按"实际用到的页数"设置打印区域，预览和打印都只包含这几页。
            const int usedPages = qMax(1, m_lastSavedPageCount);
            const int areaEndRow = qMin(260, 26 * usedPages + 1);   // 每页 26 行，第 1 页从第 2 行开始
            // 表单有效列是 A..I：J 列之后只有空白的合并单元格，
            // 若把 UsedRange 整块纳入打印区域，一页宽会被撑成三页（实测 A1:R27 = 3 页）。
            const QString lastColumn = QStringLiteral("I");
            const QString printArea = QString("$A$1:$%1$%2").arg(lastColumn).arg(areaEndRow);
            LOG(QString("打印区域: %1（实际页数 %2）").arg(printArea).arg(usedPages));

            QAxObject *pageSetup = worksheet->querySubObject("PageSetup");
            if (pageSetup) {
                pageSetup->setProperty("Zoom", 94);
                pageSetup->setProperty("PrintArea", printArea);
                const QString appliedArea = pageSetup->property("PrintArea").toString();
                if (appliedArea.isEmpty()) {
                    LOG("⚠ 打印区域设置未生效，仍可能按整表（10 页）打印");
                } else {
                    LOG(QString("✓ 打印区域已生效: %1").arg(appliedArea));
                }
                delete pageSetup;
            } else {
                LOG("⚠ 无法获取 PageSetup 对象，打印区域未设置");
            }

            if (usePreview) {
                // 打印预览：打印区域已在上面设置，预览只会显示实际用到的页
                worksheet->dynamicCall("PrintPreview()");
                LOG(QString("✓ 打印预览窗口已打开（共 %1 页）").arg(usedPages));
                
                // 预览模式下，等待用户关闭预览窗口
                // Excel/WPS会保持打开状态，直到用户关闭预览窗口
                // 注意：这里不立即关闭Excel，让用户可以在预览窗口中操作
                
                // 显示提示信息
                QMessageBox::information(this, "打印预览",
                    QString("打印预览窗口已打开！\n\n"
                        "在预览窗口中，您可以：\n"
                        "1. 查看打印效果\n"
                        "2. 选择打印范围（从第几页到第几页）\n"
                        "3. 设置打印份数\n"
                        "4. 调整页面设置\n"
                        "5. 直接打印或关闭预览\n\n"
                        "关闭预览窗口后，临时文件将自动清理。"));
                
            } else {
                LOG(QString("打印任务：第 1 ~ %1 页（共 %2 页）").arg(usedPages).arg(usedPages));

                // 直接打印：打印区域已限制为实际用到的页，这里再显式指定页码范围
                worksheet->dynamicCall("PrintOut(QVariant, QVariant)", 1, usedPages);
                LOG(QString("✓ 打印任务已发送（第1页 ~ 第%1页）").arg(usedPages));
                
                // 等待打印对话框处理
                QApplication::processEvents();
                QThread::msleep(1000);
                
                // 关闭工作簿（不保存）
                workbook->dynamicCall("Close(bool)", false);
                QApplication::processEvents();
                
                // 退出Excel
                excel->dynamicCall("Quit()");
                QApplication::processEvents();
                QThread::msleep(300);
                
                // 清理
                if (worksheet) { delete worksheet; worksheet = nullptr; }
                if (workbook) { delete workbook; workbook = nullptr; }
                if (workbooks) { delete workbooks; workbooks = nullptr; }
                if (excel) { delete excel; excel = nullptr; }
                
                // 清理COM
                if (comInitialized) {
                    CoUninitialize();
                    LOG("COM已卸载");
                }
                
                // 删除临时Excel文件
                if (QFile::exists(tempExcelPath)) {
                    QFile::remove(tempExcelPath);
                    LOG("临时Excel文件已删除");
                }
                
                LOG("========== 打印流程完成 ==========");
                
                // 显示成功消息
                QMessageBox::information(this, "打印成功", "打印任务已发送到打印机！\n\n请在打印对话框中选择打印机和设置，然后点击\"打印\"。");
            }
            
        } catch (const QString &error) {
            // 清理Excel对象
            if (worksheet) { delete worksheet; worksheet = nullptr; }
            if (workbook) {
                try { workbook->dynamicCall("Close(bool)", false); } catch (...) {}
                delete workbook;
                workbook = nullptr;
            }
            if (workbooks) { delete workbooks; workbooks = nullptr; }
            if (excel) {
                try { excel->dynamicCall("Quit()"); QApplication::processEvents(); QThread::msleep(300); } catch (...) {}
                delete excel;
                excel = nullptr;
            }
            throw error;
        }
        
        // 预览模式下，延迟清理（等待用户关闭预览窗口）
        if (usePreview) {
            // 在预览模式下，Excel窗口保持打开，让用户在预览窗口中操作
            // 资源清理将在用户关闭预览窗口后自动进行，或通过定时器延迟清理
            // 使用定时器延迟清理资源，给用户足够时间查看预览（60秒后自动清理）
            QString previewTempPath = tempExcelPath;  // 保存路径用于lambda捕获
            
            // 注意：在预览模式下，Excel对象（excel, workbook, worksheet等）不会被立即删除
            // 因为它们还在被预览窗口使用。当用户关闭预览窗口后，Excel会自动处理这些对象
            // 临时文件可以通过定时器延迟清理
            
            QTimer::singleShot(60000, this, [previewTempPath]() {
                // 60秒后尝试清理临时文件（用户应该已经完成预览操作）
                // 注意：如果用户还在使用预览窗口，文件可能仍被Excel占用
                if (QFile::exists(previewTempPath)) {
                    // 尝试删除临时文件，如果文件被占用则稍后重试
                    if (QFile::remove(previewTempPath)) {
                        LOG("临时Excel文件已删除（预览后）: " + previewTempPath);
                    } else {
                        // 文件可能仍被Excel占用，记录日志但不报错
                        LOG("临时Excel文件可能仍被占用，将在程序退出时清理: " + previewTempPath);
                    }
                }
                // 注意：Excel COM对象会在Excel应用程序退出时自动清理
                // 这里不手动清理COM对象，避免干扰用户正在使用的预览窗口
            });
            
            // 注意：预览模式下，excel、workbook等对象不会被立即删除
            // 它们会在用户关闭预览窗口后由Excel自动处理
            // COM也会在Excel退出时自动清理
            
            LOG("========== 打印预览流程完成 ==========");
            LOG("提示：关闭预览窗口后，资源将自动清理");
        } else {
            // 直接打印模式下，已经清理了资源，这里不需要额外处理
        }
        
    } catch (const QString &error) {
        LOG(QString("========== %1错误 ==========").arg(actionType));
        LOG("错误信息: " + error);
        
        // 清理临时文件
        if (QFile::exists(tempExcelPath)) {
            QFile::remove(tempExcelPath);
        }
        
        QMessageBox::critical(this, QString("%1失败").arg(actionType), 
            QString("%1时发生错误：\n\n%2\n\n请检查：\n1. 是否已安装Microsoft Excel或WPS Office\n2. 打印机是否正常工作\n3. 临时文件是否被占用").arg(actionType).arg(error));
    }
    
#else
    QMessageBox::information(this, "提示", "打印功能仅在Windows平台上可用。");
#endif
}

QString MainWindow::findExcelTemplatePath()
{
    const QString appDir = QApplication::applicationDirPath();
    // 优先查找 .xlsx 格式（QXlsx 支持），如果没有则查找 .xls 格式（COM 接口使用）
    QStringList templateFileNames;
    templateFileNames << "resource/空白操作票.xlsx";  // 优先使用 .xlsx 格式
    templateFileNames << "resource/空白操作票.xls";   // 备用 .xls 格式

    // 优先查找 .xlsx 格式，如果没有则查找 .xls 格式
    for (const QString &templateFileName : templateFileNames) {
        QStringList possiblePaths;

        // 1. 当前目录
        possiblePaths << "./" + templateFileName;
        possiblePaths << "../" + templateFileName;
        possiblePaths << "../../" + templateFileName;

        // 2. 应用程序目录相关
        possiblePaths << appDir + "/" + templateFileName;
        possiblePaths << appDir + "/../" + templateFileName;
        possiblePaths << appDir + "/../../" + templateFileName;
        possiblePaths << appDir + "/../../../" + templateFileName;

        // 3. 源代码目录
        possiblePaths << appDir + "/../../Ticket_System_zero/" + templateFileName;
        possiblePaths << appDir + "/../../../Ticket_System_zero/" + templateFileName;
        possiblePaths << appDir + "/../../../../Ticket_System_zero/" + templateFileName;

        // 4. 向上查找 Ticket_System_zero 目录
        QDir dir(appDir);
        int maxLevels = 10;
        int level = 0;

        while (level < maxLevels && dir.cdUp()) {
            level++;
            QString currentPath = dir.absolutePath();

            // 在当前目录查找
            QString templatePath = QDir(currentPath).filePath(templateFileName);
            if (QFile::exists(templatePath)) {
                LOGV(QString("找到Excel模板（向上查找，第%1层）: %2").arg(level).arg(templatePath));
                return QFileInfo(templatePath).absoluteFilePath();
            }

            // 在Ticket_System_zero目录查找
            QString ticketSysPath = QDir(currentPath).filePath("Ticket_System_zero/" + templateFileName);
            if (QFile::exists(ticketSysPath)) {
                LOGV(QString("找到Excel模板（Ticket_System_zero目录，第%1层）: %2").arg(level).arg(ticketSysPath));
                return QFileInfo(ticketSysPath).absoluteFilePath();
            }

            if (currentPath == dir.rootPath()) {
                break;
            }
        }

        // 5. 兜底遍历 possiblePaths
        for (const QString &path : possiblePaths) {
            QFileInfo fileInfo(path);
            if (fileInfo.exists() && fileInfo.isFile()) {
                LOGV(QString("找到Excel模板: %1").arg(fileInfo.absoluteFilePath()));
                return fileInfo.absoluteFilePath();
            }
        }
    }

    LOG("警告: 未找到Excel模板文件（已尝试: " + templateFileNames.join(", ") + "）");
    return QString();
}

/**
 * @brief 探测并记录 Excel 模板的版式（阶段一：只读 + 日志，不改变写入行为）
 *
 * 目的：把模板里"每页几行、从第几行开始、备注/签名在哪"读出来，
 * 与当前 saveToExcelWithQXlsx() 中的硬编码常量做比对。
 * 确认一致后，后续即可把写入逻辑改为"读版式 → 填数据"。
 */
void MainWindow::logTemplateLayout()
{
    const QString templatePath = findExcelTemplatePath();
    if (templatePath.isEmpty()) {
        LOG(QString::fromUtf8("模板版式探测：未找到 Excel 模板，已跳过"));
        return;
    }

    LOG(QString::fromUtf8("========== 模板版式探测开始 =========="));
    LOG(QString::fromUtf8("模板路径：%1").arg(templatePath));

    const TicketTemplateLayout layout = detectTicketTemplateLayout(templatePath);
    if (!layout.valid) {
        LOG(QString::fromUtf8("模板版式探测失败：%1").arg(layout.error));
        return;
    }

    const QStringList summaryLines = layout.summary().split('\n');
    for (const QString &line : summaryLines) {
        LOG(line);
    }

    // 与 saveToExcelWithQXlsx() 目前使用的硬编码常量比对
    // （这些常量是"阶段一"暂时保留的旧实现，改造完成后由版式探测结果取代）
    static const int kHardcodedStartRows[] = { 10, 31, 57, 83, 109, 135, 161, 187, 213, 239 };
    static const int kHardcodedCapacities[] = { 14, 19, 19, 19, 19, 19, 19, 19, 19, 19 };
    static const int kHardcodedNextPageRows[] = { 24, 50, 76, 102, 128, 154, 180, 206, 232, 257 };
    const int hardcodedCount = int(sizeof(kHardcodedStartRows) / sizeof(kHardcodedStartRows[0]));

    bool matched = (layout.pages.size() >= hardcodedCount);
    if (!matched) {
        LOG(QString::fromUtf8("注意：模板只有 %1 个页块，少于代码里的 %2 个")
                .arg(layout.pages.size())
                .arg(hardcodedCount));
    }

    for (int i = 0; i < hardcodedCount && i < layout.pages.size(); ++i) {
        const TicketPage &page = layout.pages.at(i);
        const bool sameFirstRow = (page.firstStepRow == kHardcodedStartRows[i]);
        const bool sameCapacity = (page.capacity == kHardcodedCapacities[i]);
        const bool sameNextPage = (page.nextPageRow == kHardcodedNextPageRows[i]);
        if (!sameFirstRow || !sameCapacity || !sameNextPage) {
            matched = false;
            LOG(QString::fromUtf8("  第%1页与硬编码不一致：探测(起始行=%2, 容量=%3, 转下页=%4) / "
                                  "硬编码(起始行=%5, 容量=%6, 转下页=%7)")
                    .arg(i + 1)
                    .arg(page.firstStepRow)
                    .arg(page.capacity)
                    .arg(page.nextPageRow)
                    .arg(kHardcodedStartRows[i])
                    .arg(kHardcodedCapacities[i])
                    .arg(kHardcodedNextPageRows[i]));
        }
    }

    if (matched) {
        LOG(QString::fromUtf8("结论：版式探测结果与当前写入代码的硬编码完全一致"));
    } else {
        LOG(QString::fromUtf8("结论：版式探测结果与硬编码不一致，改写入逻辑前请先核对模板"));
    }
    LOG(QString::fromUtf8("========== 模板版式探测结束 =========="));
}

#ifdef Q_OS_WIN
QAxObject* MainWindow::getExcelRange(QAxObject *worksheet, const QString &rangeAddress)
{
    if (!worksheet) {
        LOG(QString("  ✗ 错误: worksheet对象为空，无法获取Range %1").arg(rangeAddress));
        return nullptr;
    }
    
    // 首先验证worksheet对象是否有效
    if (worksheet->isNull()) {
        LOG(QString("  ✗ 错误: worksheet对象未初始化（isNull()=true），无法获取Range %1").arg(rangeAddress));
        return nullptr;
    }
    
    // 方法1: 使用querySubObject（标准方法，最常用）
    QAxObject *range = nullptr;
    try {
        range = worksheet->querySubObject("Range(const QString&)", rangeAddress);
        if (range) {
            // 验证Range对象是否有效
            if (!range->isNull()) {
                // 等待一小段时间让COM对象完全初始化
                QApplication::processEvents();
                QThread::msleep(50);
                
                // 放宽验证：只要对象不为null且isNull()为false，就认为有效
                // 即使无法读取属性，对象可能仍然可以写入
                try {
                    // 尝试读取Address属性验证（可选，不强制）
                    QVariant test = range->property("Address");
                    if (test.isValid()) {
                        LOG(QString("  ✓ 使用querySubObject成功获取Range对象 %1 (Address=%2)").arg(rangeAddress).arg(test.toString()));
                        return range;
                    }
                    // 如果Address无效，尝试使用Value属性验证（某些情况下Address可能不可用）
                    QVariant valueTest = range->property("Value");
                    if (valueTest.isValid()) {
                        LOG(QString("  ✓ 使用querySubObject成功获取Range对象 %1 (可以读取Value)").arg(rangeAddress));
                        return range;
                    }
                    // 即使无法读取属性，只要对象不为null，也认为有效（可能可以写入）
                    LOG(QString("  ⚠ 使用querySubObject获取Range对象 %1，但无法读取属性，仍尝试使用").arg(rangeAddress));
                    return range;
                } catch (...) {
                    // 即使访问属性时出错，只要对象不为null，也认为有效
                    LOG(QString("  ⚠ 使用querySubObject获取Range对象 %1，访问属性时异常，仍尝试使用").arg(rangeAddress));
                    return range;
                }
            } else {
                delete range;
                range = nullptr;
            }
        }
    } catch (...) {
        if (range) {
            delete range;
            range = nullptr;
        }
    }
    
    // 方法1.5: 如果querySubObject失败，尝试使用dynamicCall
    if (!range) {
        try {
            QVariant rangeVar = worksheet->dynamicCall("Range(const QString&)", rangeAddress);
            if (rangeVar.isValid() && !rangeVar.isNull()) {
                // 尝试从QVariant创建QAxObject
                // QVariant可能包含IDispatch*指针
                if (rangeVar.type() == QVariant::UserType || rangeVar.type() == QVariant::Invalid) {
                    // 尝试直接使用QVariant创建QAxObject
                    // 注意：这需要QVariant包含有效的COM对象指针
                    void *ptr = nullptr;
                    if (rangeVar.canConvert<void*>()) {
                        ptr = rangeVar.value<void*>();
                    }
                    if (ptr) {
                        // 使用IDispatch指针创建QAxObject
                        IUnknown *unk = static_cast<IUnknown*>(ptr);
                        if (unk) {
                            range = new QAxObject(unk, this);
                            if (range && !range->isNull()) {
                                // 验证对象
                                QVariant test = range->property("Address");
                                if (test.isValid()) {
                                    return range;
                                } else {
                                    delete range;
                                    range = nullptr;
                                }
                            } else {
                                if (range) delete range;
                                range = nullptr;
                            }
                        }
                    }
                }
            }
        } catch (...) {
            // 忽略异常
        }
    }
    
    // 方法2: 使用Cells方式（适用于单个单元格，例如 "B10", "G3"）
    // 只对简单的单单元格地址使用此方法（不包含冒号的地址）
    // 注意：长度限制放宽，支持"B100"这样的地址（最多5个字符：列1-2个字符+行最多3位数字）
    if (!rangeAddress.contains(':') && rangeAddress.length() >= 2 && rangeAddress.length() <= 5) {
        // 解析单元格地址，例如 "G3" -> row=3, col=7
        int splitPos = -1;
        for (int i = 0; i < rangeAddress.length(); i++) {
            if (rangeAddress[i].isDigit()) {
                splitPos = i;
                break;
            }
        }
        
        if (splitPos > 0 && splitPos < rangeAddress.length()) {
            QString colStr = rangeAddress.left(splitPos);
            QString rowStr = rangeAddress.mid(splitPos);
            bool ok;
            int row = rowStr.toInt(&ok);
            if (ok && row > 0 && !colStr.isEmpty()) {
                // 验证列字符串只包含字母
                bool validCol = true;
                for (int i = 0; i < colStr.length(); i++) {
                    if (!colStr[i].isLetter() || !colStr[i].isUpper()) {
                        validCol = false;
                        break;
                    }
                }
                
                if (validCol) {
                    // 计算列号：A=1, B=2, ..., Z=26, AA=27, ...
                    int col = 0;
                    for (int i = 0; i < colStr.length(); i++) {
                        col = col * 26 + (colStr[i].toLatin1() - 'A' + 1);
                    }
                    try {
                        QAxObject *cells = worksheet->querySubObject("Cells(int,int)", row, col);
                        if (cells && !cells->isNull()) {
                            // 等待一小段时间让COM对象完全初始化
                            QApplication::processEvents();
                            QThread::msleep(50);
                            
                            // 放宽验证：只要对象不为null且isNull()为false，就认为有效
                            try {
                                QVariant test = cells->property("Address");
                                if (test.isValid()) {
                                    LOG(QString("  ✓ 使用Cells方式成功获取Range对象 %1 (行%2,列%3, Address=%4)").arg(rangeAddress).arg(row).arg(col).arg(test.toString()));
                                    return cells;
                                } else {
                                    // 即使无法读取Address，只要对象不为null，也认为有效
                                    LOG(QString("  ⚠ 使用Cells方式获取Range对象 %1 (行%2,列%3)，但无法读取Address，仍尝试使用").arg(rangeAddress).arg(row).arg(col));
                                    return cells;
                                }
                            } catch (...) {
                                // 即使访问属性时出错，只要对象不为null，也认为有效
                                LOG(QString("  ⚠ 使用Cells方式获取Range对象 %1 (行%2,列%3)，访问属性时异常，仍尝试使用").arg(rangeAddress).arg(row).arg(col));
                                return cells;
                            }
                        } else {
                            if (cells) {
                                delete cells;
                            }
                        }
                    } catch (...) {
                        // 忽略异常
                    }
                }
            }
        }
    }
    
    // 如果所有方法都失败，记录错误
    LOG(QString("  ✗ 所有方法都无法获取Range对象 %1").arg(rangeAddress));
    return nullptr;
}
#endif

//-----------------------------------------------------------------------------
// 区域1: 保存到Excel - 主入口
// 功能: 按"是否编译了 QXlsx"选择实现（QXlsx 优先，COM 兜底），
//       不是按 excelType 选择；excelType 只在 COM 实现里用于自动识别 WPS/Office。
//-----------------------------------------------------------------------------
void MainWindow::saveToExcel(const QString &filePath, bool showMessage, const QString &excelType)
{
#ifdef QXLSX_LIBRARY
    // 使用 QXlsx 库（不依赖 COM）
    saveToExcelWithQXlsx(filePath, showMessage, excelType);
#elif defined(Q_OS_WIN)
    // 使用 COM 接口（需要安装 Excel 或 WPS）
    saveToExcelWithCOM(filePath, showMessage, excelType);
#else
    Q_UNUSED(showMessage);
    Q_UNUSED(excelType);
    QMessageBox::information(this, "提示", "Excel导出功能仅在Windows平台上可用。");
#endif
}

#ifdef QXLSX_LIBRARY
//-----------------------------------------------------------------------------
// 区域2: 保存到Excel - QXlsx方式（当前实际使用）
// 功能: 复制模板 → 打开副本 → 填写基本信息与操作步骤 → 另存为 .xlsx
// 依赖: QXlsx库, currentTicket对象, 模板文件
// 注意: 本函数内"页起始行/每页容量/转下页行"仍是模板的硬编码副本，
//       模板改动后必须同步修改，否则会出现步骤错位或漏项。
//       版式探测见 excel/ticketlayout.h（阶段一只写日志，尚未接管写入）。
//-----------------------------------------------------------------------------
void MainWindow::saveToExcelWithQXlsx(const QString &filePath, bool showMessage, const QString &excelType)
{
    Q_UNUSED(excelType);  // QXlsx 不区分 WPS/Microsoft
    
    // 保存当前页的数据（顺序列和操作项目列的数据会自动保存）
    // 注意：已删除操作√列，completed 状态不再从界面读取

    // 保存数据到currentTicket
    currentTicket->ticketNumber = ticketNumberEdit->text();
    currentTicket->issuingUnit = issuingUnitEdit->currentText();
    currentTicket->issuer = issuerEdit->currentText();
    currentTicket->recipient = recipientEdit->currentText();
    // 时间：直接保存用户选择的时间（默认是当前时间，但只有用户修改过才写入 Excel）
    if (orderDatePicker && orderTimePicker) {
        currentTicket->orderTime = QDateTime(orderDatePicker->getSelectedDate(), orderTimePicker->time());
    }
    if (operationStartDatePicker && operationStartTimePicker) {
        currentTicket->operationStartTime = QDateTime(operationStartDatePicker->getSelectedDate(), operationStartTimePicker->time());
    }
    if (operationEndDatePicker && operationEndTimePicker) {
        currentTicket->operationEndTime = QDateTime(operationEndDatePicker->getSelectedDate(), operationEndTimePicker->time());
    }
    currentTicket->remarks = remarksEdit->toPlainText();
    currentTicket->operatorName = operatorEdit->text();
    currentTicket->supervisorName = supervisorEdit->text();
    currentTicket->dutyOfficerName = dutyOfficerEdit->text();
    // 保存操作任务
    if (operationTaskCombo) {
        currentTicket->operationTask = operationTaskCombo->currentText().trimmed();
    }

    QString templatePath = findExcelTemplatePath();
    if (templatePath.isEmpty()) {
        QString errorMsg = QString("未找到Excel模板文件（空白操作票.xlsx 或 空白操作票.xls）\n\n")
            + "请确保模板文件位于以下位置之一：\n"
            + "- 应用程序目录\n"
            + "- 应用程序目录的上级目录\n"
            + "- 与exe文件同目录\n\n"
            + "注意：QXlsx 库优先使用 .xlsx 格式模板文件\n"
            + "应用程序目录: " + QApplication::applicationDirPath();
        LOG("错误: 未找到Excel模板文件");
        LOG("应用程序目录: " + QApplication::applicationDirPath());
        if (showMessage) {
            QMessageBox::warning(this, "错误", errorMsg);
        }
        return;  // 不显示消息时，静默返回
    }
    
    // 检查模板文件格式
    QFileInfo templateInfo(templatePath);
    QString suffix = templateInfo.suffix().toLower();
    if (suffix != "xlsx") {
        QString errorMsg = QString("QXlsx 库只支持 .xlsx 格式，但找到的模板文件是 .%1 格式\n\n")
            .arg(suffix)
            + "模板文件路径: " + templatePath + "\n\n"
            + "请将模板文件转换为 .xlsx 格式，或使用 COM 接口保存（需要安装 Excel/WPS）";
        LOG("错误: 模板文件格式不支持 - " + templatePath);
        if (showMessage) {
            QMessageBox::warning(this, "错误", errorMsg);
        }
        return;
    }

    LOGV(QString("找到Excel模板文件: %1").arg(templatePath));

    // 使用 QXlsx 库操作 Excel（不依赖 COM）
    LOG("========== 开始使用 QXlsx 写入Excel文件 ==========");
    
    // 确保目标文件扩展名是 .xlsx（QXlsx 只支持 .xlsx 格式）
    QString finalPath = filePath;
    QFileInfo fileInfo(filePath);
    if (fileInfo.suffix().toLower() != "xlsx") {
        // 如果扩展名不是 .xlsx，替换为 .xlsx
        finalPath = fileInfo.path() + "/" + fileInfo.completeBaseName() + ".xlsx";
        LOG("调整文件扩展名为 .xlsx: " + finalPath);
    }
    
    // 复制模板文件到最终目标位置
    if (QFile::exists(finalPath)) {
        LOGV(QString("目标文件已存在，删除旧文件: %1").arg(finalPath));
        QFile::remove(finalPath);
    }

    LOG("复制模板文件到目标位置...");
    LOG("源文件: " + templatePath);
    LOG("目标文件: " + finalPath);
    
    if (!QFile::copy(templatePath, finalPath)) {
        QString errorMsg = QString("无法复制模板文件到目标位置\n\n")
            + "源文件: " + templatePath + "\n"
            + "目标文件: " + finalPath + "\n\n"
            + "可能的原因：\n"
            + "1. 目标路径不可写\n"
            + "2. 目标文件被其他程序占用\n"
            + "3. 磁盘空间不足\n"
            + "4. 权限不足";
        LOG("错误: 无法复制模板文件");
        if (showMessage) {
            QMessageBox::warning(this, "错误", errorMsg);
        }
        return;  // 不显示消息时，静默返回
    }

    LOGV("模板文件复制成功");
    LOG("目标文件路径: " + finalPath);
    LOG("模板文件路径: " + templatePath);

    try {
        // 验证最终文件是否存在（从模板复制过来的）
        if (!QFile::exists(finalPath)) {
            throw QString("目标文件不存在: " + finalPath);
        }
        
        // 验证文件格式
        QFileInfo finalFileInfo(finalPath);
        QString suffix = finalFileInfo.suffix().toLower();
        if (suffix != "xlsx") {
            throw QString("QXlsx 只支持 .xlsx 格式，但文件是 ." + suffix + " 格式: " + finalPath);
        }
        
        LOG("正在打开Excel文件: " + finalPath);
        LOG("文件大小: " + QString::number(finalFileInfo.size()) + " 字节");
        
        // 打开Excel文件（从模板复制过来的，现在要写入数据）
        QXlsx::Document xlsx(finalPath);
        if (!xlsx.load()) {
            throw QString("QXlsx 无法加载Excel文件，可能文件已损坏或格式不正确: " + finalPath + "\n\n请检查：\n1. 文件是否为有效的 .xlsx 格式\n2. 文件是否被其他程序占用\n3. 文件是否已损坏\n4. 模板文件是否正确");
        }
        
        LOG("Excel文件加载成功");

        // 获取第一个工作表
        // QXlsx 加载模板后，应该已经有工作表了
        // 注意：QXlsx 的 Document 类可以直接使用 write() 方法，不需要获取 Worksheet 对象
        // 但为了确保工作表存在，我们需要选择或创建一个工作表
        QStringList sheetNames = xlsx.sheetNames();
        if (sheetNames.isEmpty()) {
            // 如果没有工作表，创建一个
            xlsx.addSheet("Sheet1");
        } else {
            // 选择第一个工作表
            xlsx.selectSheet(sheetNames.first());
        }
        
        // 验证当前工作表
        QXlsx::Worksheet *sheet = xlsx.currentWorksheet();
        if (!sheet) {
            throw QString("无法获取或创建Excel工作表");
        }

        LOG("========== 开始使用 QXlsx 填充数据 ==========");
        
        // ========== 标题行 ==========
        // 标题固定使用模板 A2 里的"广西水电集团桂茂公司倒闸操作票"，
        // 不再把"设置"里的大标题写进来：两者解耦，改系统标题不会影响票面。
        // 模板里 A2:G2 已经是合并单元格，这里不需要再合并或改字号。
        LOGV(QString("标题沿用模板：%1").arg(currentTicket->ticketTitle));

        // ========== 填充基本信息 ==========
        // 编号 - G3:I3（合并单元格，列索引7-9，行索引3）
        xlsx.write(3, 7, currentTicket->ticketNumber);
        if (sheet) {
            sheet->mergeCells(QXlsx::CellRange(3, 7, 3, 9));
        }
        
        // 发令单位 - C5:E5（合并单元格，列索引3-5，行索引5）
        xlsx.write(5, 3, currentTicket->issuingUnit);
        if (sheet) {
            sheet->mergeCells(QXlsx::CellRange(5, 3, 5, 5));
        }
        
        // 发令人 - G5:I5（合并单元格，列索引7-9，行索引5）
        xlsx.write(5, 7, currentTicket->issuer);
        if (sheet) {
            sheet->mergeCells(QXlsx::CellRange(5, 7, 5, 9));
        }
        
        // 受令人 - C6:E6（合并单元格，列索引3-5，行索引6）
        xlsx.write(6, 3, currentTicket->recipient);
        if (sheet) {
            sheet->mergeCells(QXlsx::CellRange(6, 3, 6, 5));
        }
        
        // 受令时间 - G6:I6（合并单元格，格式：年 月 日 时 分）
        // 默认时间（当前时间）与用户修改过的时间都会写入；
        // 只有"从 Excel/票库导入且源文件该时间为空"时标志才为 false，此时留空
        QString orderTimeStr = "";
        if (orderTimeModifiedByUser) {
            orderTimeStr = currentTicket->orderTime.toString("yyyy年MM月dd日hh时mm分");
        }
        xlsx.write(6, 7, orderTimeStr);
        if (sheet) {
            sheet->mergeCells(QXlsx::CellRange(6, 7, 6, 9));
        }
        LOGV(QString("受令时间: %1").arg(orderTimeStr.isEmpty() ? "未选择" : orderTimeStr));
        
        // 操作开始时间 - C7:E7（合并单元格，格式：年 月 日 时 分）
        // 默认时间与用户修改过的时间都会写入（导入且源时间为空时除外）
        QString startTimeStr = "";
        if (operationStartTimeModifiedByUser) {
            startTimeStr = currentTicket->operationStartTime.toString("yyyy年MM月dd日hh时mm分");
        }
        xlsx.write(7, 3, startTimeStr);
        if (sheet) {
            sheet->mergeCells(QXlsx::CellRange(7, 3, 7, 5));
        }
        LOGV(QString("操作开始时间: %1").arg(startTimeStr.isEmpty() ? "未选择" : startTimeStr));
        
        // 操作结束时间 - G7:I7（合并单元格，格式：年 月 日 时 分）
        // 默认时间与用户修改过的时间都会写入（导入且源时间为空时除外）
        QString endTimeStr = "";
        if (operationEndTimeModifiedByUser) {
            endTimeStr = currentTicket->operationEndTime.toString("yyyy年MM月dd日hh时mm分");
        }
        xlsx.write(7, 7, endTimeStr);
        if (sheet) {
            sheet->mergeCells(QXlsx::CellRange(7, 7, 7, 9));
        }
        LOGV(QString("操作结束时间: %1").arg(endTimeStr.isEmpty() ? "未选择" : endTimeStr));
        
        // 操作任务 - C8:I8（合并单元格，列索引3-9，行索引8）
        xlsx.write(8, 3, currentTicket->operationTask);
        if (sheet) {
            sheet->mergeCells(QXlsx::CellRange(8, 3, 8, 9));
        }
        
        // ========== 填充操作项目 ==========
        // 规则说明：
        // 第一组：从第10行开始填充，填充到第23行结束（共14行），一共填写14个操作项
        // 第二组：从第31行开始写，写19个操作项目，写到第49行
        // 第三组：从第57行开始写，写19个操作项目
        // 第四组：从第83行开始写，写19个操作项目
        // 从第二组开始，每组开头都差26行（31到57差26，57到83差26...）
        // 填充列数：C列到H列（列索引3-8）
        // 模板可以容纳十组，获取数据后判断最多写到多少组，然后填充到对应的组
        
        LOG("========== 开始填充操作步骤 ==========");
        int totalSteps = currentTicket->steps.size();
        LOG("总步骤数: " + QString::number(totalSteps));
        
        // 定义组起始行数组（第一组到第十组）
        // 第一组：10-23（14行），14个操作项
        // 第二组：31-49（19行），19个操作项
        // 第三组：57-75（19行），19个操作项
        // 第四组：83-101（19行），19个操作项
        // 第五组：109-127（19行），19个操作项
        // 第六组：135-153（19行），19个操作项
        // 第七组：161-179（19行），19个操作项
        // 第八组：187-205（19行），19个操作项
        // 第九组：213-231（19行），19个操作项
        // 第十组：239-257（19行），19个操作项
        static const int groupStartRows[] = {10, 31, 57, 83, 109, 135, 161, 187, 213, 239};
        static const int groupMaxRows[] = {14, 19, 19, 19, 19, 19, 19, 19, 19, 19};
        
        // 计算需要填充到第几组
        // 第一组：14项，第二组：19项，第三组及以后：每组19项
        int currentGroupIndex = 0;
        int stepsInCurrentGroup = 0;
        int currentGroupStartRow = groupStartRows[0];
        int currentGroupMaxRows = groupMaxRows[0];
        
        // 仅当字数>45时触发延续行；延续行固定17字，首行=总字数-17，B列为空
        const int continuationTriggerChars = 45;  // 超过45字才拆成顺序行+延续行
        const int continuationChars = 17;         // 延续行固定17字
        
        // 遍历所有操作步骤进行填充
        for (int i = 0; i < totalSteps; i++) {
            const OperationStep &step = currentTicket->steps[i];
            QString description = step.description;
            bool hasContinuation = description.length() > continuationTriggerChars;
            int rowsNeeded = hasContinuation ? 2 : 1;
            
            // 检查当前步骤是否能完整放入当前组
            if (stepsInCurrentGroup + rowsNeeded > currentGroupMaxRows) {
                // 如果当前组还有空间容纳首行，但无法容纳延续行
                if (hasContinuation && stepsInCurrentGroup < currentGroupMaxRows) {
                    // 当前组只剩 1 行空间：写入带序号的首行，延续行留到下一组
                    // 不需要换组，直接在当前组最后一行写入首行
                } else {
                    // 当前组已无空间或无需延续行，跳到下一组
                    currentGroupIndex++;
                    if (currentGroupIndex < 10) {
                        currentGroupStartRow = groupStartRows[currentGroupIndex];
                        currentGroupMaxRows = groupMaxRows[currentGroupIndex];
                    } else {
                        currentGroupStartRow = groupStartRows[9] + (currentGroupIndex - 9) * 26;
                        currentGroupMaxRows = 19;
                    }
                    stepsInCurrentGroup = 0;
                }
            }
            
            int currentRow = currentGroupStartRow + stepsInCurrentGroup;
            
            xlsx.write(currentRow, 2, step.sequence);
            // 首行：无延续行则全文；有延续行则 总字数 -17
            QString firstLineText = hasContinuation ? description.left(description.length() - continuationChars) : description;
            xlsx.write(currentRow, 3, firstLineText);
            if (sheet) {
                sheet->mergeCells(QXlsx::CellRange(currentRow, 3, currentRow, 8));
            }
            
            if (hasContinuation) {
                // 检查延续行是否超出当前组边界
                if (stepsInCurrentGroup + 1 < currentGroupMaxRows) {
                    // 延续行可以在当前组
                    currentRow++;
                    QString lineContent = description.right(continuationChars);
                    xlsx.write(currentRow, 3, lineContent);
                    if (sheet) {
                        sheet->mergeCells(QXlsx::CellRange(currentRow, 3, currentRow, 8));
                    }
                    stepsInCurrentGroup += rowsNeeded;
                } else {
                    // 延续行需要放到下一组
                    // 切换到下一组
                    currentGroupIndex++;
                    if (currentGroupIndex < 10) {
                        currentGroupStartRow = groupStartRows[currentGroupIndex];
                        currentGroupMaxRows = groupMaxRows[currentGroupIndex];
                    } else {
                        currentGroupStartRow = groupStartRows[9] + (currentGroupIndex - 9) * 26;
                        currentGroupMaxRows = 19;
                    }
                    stepsInCurrentGroup = 0;
                    
                    // 在下一组写入延续行（不带序号）
                    currentRow = currentGroupStartRow + stepsInCurrentGroup;
                    QString lineContent = description.right(continuationChars);
                    xlsx.write(currentRow, 3, lineContent);
                    if (sheet) {
                        sheet->mergeCells(QXlsx::CellRange(currentRow, 3, currentRow, 8));
                    }
                    stepsInCurrentGroup += 1;  // 只增加 1 行（延续行）
                }
            } else {
                stepsInCurrentGroup += rowsNeeded;
            }
        }
        
        LOG(QString("========== 操作步骤填充完成，共填充%1个步骤，填充到第%2组 ==========")
            .arg(totalSteps).arg(currentGroupIndex + 1));

        // 记录实际使用的页数：打印时据此设置打印区域，避免把模板里没用到的页也打出来
        m_lastSavedPageCount = currentGroupIndex + 1;
        
        // ========== 填充"转下页"标记 ==========
        // "转下页"行号数组：24, 50, 76, 102, 128, 154, 180, 206, 232, 257
        // 判断逻辑（适配延续行跨页逻辑）：
        // - 如果 currentGroupIndex > 0（表示使用了多组），则除了最后一组外，其他组都写"转下页"
        // - 延续行跨页场景：第一组最后一行是带序号的首行，延续行在第二组第一行，此时第一组也需要写"转下页"
        static const int nextPageRows[] = {24, 50, 76, 102, 128, 154, 180, 206, 232, 257};
        int lastGroupIndex = currentGroupIndex;  // 最后一组的索引（0 表示第一组，1 表示第二组...）
        
        // 如果使用了多组（currentGroupIndex > 0），需要写"转下页"
        if (currentGroupIndex > 0) {
            // 遍历所有组，除了最后一组，其他组都写"转下页"
            for (int groupIdx = 0; groupIdx < lastGroupIndex; groupIdx++) {
                if (groupIdx < 10) {  // 最多支持 10 组
                    int nextPageRow = nextPageRows[groupIdx];
                    xlsx.write(nextPageRow, 3, "转下页");
                    if (sheet) {
                        sheet->mergeCells(QXlsx::CellRange(nextPageRow, 3, nextPageRow, 8));
                    }
                }
            }
        }
        
        // ========== 填充备注和签名 ==========
        // 备注：B到I列，只在最后一组的那页写
        // 操作人：B到C列，监护人：E到F列，值班负责人：H到I列，这三个行数比备注行多1
        // 判断逻辑：
        // - 如果操作项目 <= 14，固定在25行写备注，26行写签名
        // - 如果操作项目 > 14，确定最后一组是哪一组，备注在最后一组起始行+20行，签名在备注行+1
        int remarkRow = 0;
        int signatureRow = 0;
        
        if (totalSteps <= 14) {
            // 只有第一组，备注固定在25行，签名在26行
            remarkRow = 25;
            signatureRow = 26;
        } else {
            // 有多组，需要计算最后一组的起始行
            // 组起始行数组：第一组10，第二组31，第三组57，第四组83，第五组109，第六组135，第七组161，第八组187，第九组213，第十组239
            static const int groupStartRows[] = {10, 31, 57, 83, 109, 135, 161, 187, 213, 239};
            int lastGroupIndex = currentGroupIndex;  // 最后一组的索引（0表示第一组，1表示第二组...）
            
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
        
        // 填充备注 - B到I列（合并单元格）
        xlsx.write(remarkRow, 2, currentTicket->remarks);
        if (sheet) {
            sheet->mergeCells(QXlsx::CellRange(remarkRow, 2, remarkRow, 9));
        }
        
        // 填充签名
        // 操作人 - B到C列（合并单元格）
        xlsx.write(signatureRow, 2, currentTicket->operatorName);
        if (sheet) {
            sheet->mergeCells(QXlsx::CellRange(signatureRow, 2, signatureRow, 3));
        }
        
        // 监护人 - E到F列（合并单元格）
        xlsx.write(signatureRow, 5, currentTicket->supervisorName);
        if (sheet) {
            sheet->mergeCells(QXlsx::CellRange(signatureRow, 5, signatureRow, 6));
        }
        
        // 值班负责人 - H到I列（合并单元格）
        xlsx.write(signatureRow, 8, currentTicket->dutyOfficerName);
        if (sheet) {
            sheet->mergeCells(QXlsx::CellRange(signatureRow, 8, signatureRow, 9));
        }
        
        // ========== 保存Excel文件 ==========
        LOG("========== 保存Excel文件 ==========");
        LOG("保存路径: " + finalPath);
        
        // 确保目标目录存在
        QFileInfo fileInfo(finalPath);
        QDir dir = fileInfo.absoluteDir();
        if (!dir.exists()) {
            if (!dir.mkpath(".")) {
                throw QString("无法创建目标目录: " + dir.absolutePath());
            }
        }
        
        // 如果文件已存在，先删除
        if (QFile::exists(finalPath)) {
            if (!QFile::remove(finalPath)) {
                LOG("警告: 无法删除已存在的文件: " + finalPath);
            }
        }
        
        if (!xlsx.saveAs(finalPath)) {
            throw QString("QXlsx 无法保存Excel文件到: " + finalPath + "\n\n请检查：\n1. 目标路径是否有效\n2. 是否有写入权限\n3. 磁盘空间是否充足\n4. 文件是否被其他程序占用");
        }
        
        // 重要：在Document对象销毁前，确保所有操作完成
        // 先清空sheet指针（避免悬空指针）
        sheet = nullptr;
        
        // 等待文件系统同步（增加等待时间，确保文件完全写入和释放）
        QApplication::processEvents();
        QThread::msleep(500);  // 增加等待时间，确保文件完全写入
        
        // 验证文件是否真的保存成功
        if (!QFile::exists(finalPath)) {
            throw QString("Excel文件保存失败，文件不存在: " + finalPath);
        }
        
        QFileInfo savedInfo(finalPath);
        if (savedInfo.size() == 0) {
            throw QString("Excel文件保存失败，文件大小为0: " + finalPath);
        }
        
        LOG("Excel文件保存成功: " + finalPath);
        LOG("保存的文件大小: " + QString::number(savedInfo.size()) + " 字节");
        
        LOG("========== Excel文件写入完成 ==========");
        LOG("文件路径: " + finalPath);
        
        // 重要：Document对象会在try块结束时自动销毁，释放文件句柄
        // 这样其他程序（如Excel）才能打开这个文件

        // 显示成功消息
        if (showMessage) {
            QString msg1 = QString::fromUtf8("Excel文件已成功保存到:\n%1\n\n使用QXlsx库（不依赖Office/WPS）");
            QString successMsg = msg1.arg(finalPath);
            QString title = QString::fromUtf8("成功");
            QMessageBox::information(this, title, successMsg);
        }

    } catch (const QString &error) {
        LOG("Excel写入错误: " + error);
        QString title = QString::fromUtf8("Excel写入错误");
        QString msg = QString::fromUtf8("写入Excel文件时发生错误：\n\n%1\n\n请检查：\n1. 模板文件是否存在\n2. 文件路径是否有效\n3. 是否有写入权限");
        QMessageBox::critical(this, title, msg.arg(error));

        // 如果出错，删除已创建的文件
        if (QFile::exists(filePath)) {
            QFile::remove(filePath);
        }
    }

    // 到这里 QXlsx 的 Document 已经销毁、文件句柄已释放，再恢复模板里的"盖章处"文本框。
    // （在 Document 仍存活时删除文件会失败，日志里会出现"未能恢复"）
    if (QFile::exists(finalPath)) {
        if (restoreTemplateDrawing(finalPath, templatePath)) {
            LOG(QString::fromUtf8("已恢复模板中的\"盖章处\"文本框"));
        } else {
            LOG(QString::fromUtf8("⚠ 未能恢复模板文本框（盖章处），请确认模板包含 xl/drawings/drawing1.xml"));
        }
    }

    LOG("========== QXlsx Excel写入流程结束 ==========");
}
#endif


#ifdef Q_OS_WIN
//-----------------------------------------------------------------------------
// 区域3: 保存到Excel - COM方式（兜底）
// 功能: 在没有编译 QXlsx 的版本里，用 Windows COM 调用 Excel/WPS 保存
// 依赖: Windows COM组件, currentTicket对象, 本机已安装 Excel 或 WPS
// 注意: 这里的版式逻辑与区域2重复（同样的行号常量写了两份），
//       两边很容易改漏其中一份；后续改造时会优先删除本实现。
//-----------------------------------------------------------------------------
void MainWindow::saveToExcelWithCOM(const QString &filePath, bool showMessage, const QString &excelType)
{
    // 保存当前页的数据（顺序列和操作项目列的数据会自动保存）
    // 注意：已删除操作√列，completed 状态不再从界面读取

    // 查找Excel模板文件
    QString templatePath = findExcelTemplatePath();
    if (templatePath.isEmpty()) {
        QMessageBox::critical(this, QString::fromUtf8("错误"), QString::fromUtf8("找不到Excel模板文件！\n\n请确保模板文件存在于以下位置之一：\n1. 程序目录/excel_template.xls\n2. 程序目录/excel_template.xlsx\n3. 程序目录/resources/excel_template.xls\n4. 程序目录/resources/excel_template.xlsx"));
        return;
    }

    // 复制模板文件到目标位置
    if (QFile::exists(filePath)) {
        QFile::remove(filePath);
    }
    if (!QFile::copy(templatePath, filePath)) {
        QMessageBox::critical(this, QString::fromUtf8("错误"), QString::fromUtf8("无法复制模板文件到目标位置！\n\n源文件: %1\n目标文件: %2").arg(templatePath).arg(filePath));
        return;
    }
    LOGV("模板文件复制成功");

    // 初始化COM（必需）
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    bool comInitialized = false;
    bool needUninitialize = false;
    
    if (hr == S_OK) {
        comInitialized = true;
        needUninitialize = true;
        LOG("COM初始化成功（首次初始化）");
    } else if (hr == S_FALSE) {
        comInitialized = true;
        needUninitialize = false;
        LOG("COM已经初始化（S_FALSE）");
    } else if (hr == RPC_E_CHANGED_MODE) {
        LOG("警告: COM已在不同模式初始化（RPC_E_CHANGED_MODE），继续使用");
        comInitialized = true;
        needUninitialize = false;
    } else {
        QString errorMsg = QString("无法初始化COM组件，错误代码: 0x%1").arg(hr, 8, 16, QChar('0'));
        LOG("错误: " + errorMsg);
        QMessageBox::critical(this, QString::fromUtf8("错误"), errorMsg);
        return;
    }

    QAxObject *excel = nullptr;
    QAxObject *workbooks = nullptr;
    QAxObject *workbook = nullptr;
    QAxObject *worksheet = nullptr;
    QString excelAppName;
    QStringList excelProgIDs;
    
    try {
        // 根据用户选择或自动检测，确定要尝试的ProgID列表
        if (excelType.toUpper() == "WPS") {
            // 用户明确选择WPS - 尝试所有可能的WPS ProgID
            excelProgIDs << "ET.Application";     // WPS Office 表格（新版本）
            excelProgIDs << "Ket.Application";   // WPS Office 表格（旧版本）
            excelProgIDs << "WPS.Application";    // WPS Office（某些版本）
            excelProgIDs << "Kingsoft.ET.Application";  // WPS Office 完整ProgID
            excelProgIDs << "Kingsoft.Ket.Application"; // WPS Office 旧版本完整ProgID
        } else if (excelType.toUpper() == "MICROSOFT") {
            // 用户明确选择Microsoft
            excelProgIDs << "Excel.Application";  // Microsoft Excel
        } else {
            // 自动检测：先尝试Microsoft，再尝试WPS
            excelProgIDs << "Excel.Application";  // Microsoft Excel
            excelProgIDs << "ET.Application";     // WPS Office 表格
            excelProgIDs << "Ket.Application";    // WPS Office 旧版本
            excelProgIDs << "Kingsoft.ET.Application";  // WPS Office 完整ProgID
        }

        bool excelCreated = false;
        QString lastError;
        qDebug() << "========== 开始创建Excel应用程序对象 ==========";
        qDebug() << "要尝试的ProgID列表:" << excelProgIDs;
        
        for (const QString &progID : excelProgIDs) {
            qDebug() << "--- 尝试创建:" << progID << "---";
            try {
                qDebug() << "  调用 new QAxObject(" << progID << ")";
                excel = new QAxObject(progID, this);  // 指定parent，确保对象生命周期管理
                qDebug() << "  QAxObject指针:" << (void*)excel;
                
                if (excel) {
                    // 等待一小段时间让COM对象完全创建
                    QApplication::processEvents();
                    QThread::msleep(300);  // 增加等待时间，特别是WPS需要更长时间
                    qDebug() << "  等待300ms后检查对象状态";
                    
                    // 检查对象是否已初始化
                    bool isNull = excel->isNull();
                    qDebug() << "  isNull():" << isNull;
                    
                    if (!isNull) {
                        // 检查对象是否有效
                        qDebug() << "  尝试读取Name属性...";
                        QVariant var = excel->property("Name");
                        qDebug() << "  Name属性读取结果 - isValid:" << var.isValid() << "value:" << var.toString();
                        
                        if (var.isValid() && !var.toString().isEmpty()) {
                            excelAppName = var.toString();
                            qDebug() << "  ✓ 成功创建Excel应用程序:" << excelAppName;
                            qDebug() << "  使用的ProgID:" << progID;
                            
                            // 如果用户选择WPS，但Name是Microsoft Excel，检查ProgID
                            if (excelType.toUpper() == "WPS" && excelAppName.contains("Microsoft Excel", Qt::CaseInsensitive)) {
                                qDebug() << "  ⚠ 警告: 用户选择WPS，但ProgID" << progID << "返回的是Microsoft Excel";
                                qDebug() << "  这可能表示WPS Office未正确安装或COM组件未注册";
                                qDebug() << "  继续尝试下一个ProgID...";
                                lastError = QString("ProgID %1 返回的是Microsoft Excel而不是WPS").arg(progID);
                                delete excel;
                                excel = nullptr;
                                QApplication::processEvents();
                                QThread::msleep(200);
                                // 不设置excelCreated = true，继续循环尝试下一个ProgID
                                continue;  // 继续尝试下一个ProgID
                            }
                            
                            // 检查是否为真正的WPS（如果用户选择WPS）
                            if (excelType.toUpper() == "WPS") {
                                // 验证是否为WPS
                                bool isRealWPS = excelAppName.contains("WPS", Qt::CaseInsensitive) || 
                                                excelAppName.contains("Kingsoft", Qt::CaseInsensitive);
                                if (!isRealWPS) {
                                    qDebug() << "  ⚠ 警告: 应用程序名称不包含WPS或Kingsoft，继续尝试...";
                                    lastError = QString("ProgID %1 返回的应用程序不是WPS").arg(progID);
                                    delete excel;
                                    excel = nullptr;
                                    QApplication::processEvents();
                                    QThread::msleep(200);
                                    continue;  // 继续尝试下一个ProgID
                                }
                            }
                            
                            excelCreated = true;
                            break;
                        } else {
                            lastError = QString("对象创建成功但Name属性无效或为空");
                            qDebug() << "  ✗" << lastError;
                            delete excel;
                            excel = nullptr;
                            QApplication::processEvents();
                            QThread::msleep(100);
                        }
                    } else {
                        lastError = QString("QAxObject对象未初始化（isNull()返回true）");
                        qDebug() << "  ✗" << lastError;
                        delete excel;
                        excel = nullptr;
                        QApplication::processEvents();
                        QThread::msleep(100);
                    }
                } else {
                    lastError = QString("QAxObject构造函数返回nullptr");
                    qDebug() << "  ✗" << lastError;
                }
            } catch (const std::exception &e) {
                lastError = QString("创建Excel对象时发生异常: %1").arg(e.what());
                qDebug() << "  ✗ 异常:" << lastError;
                if (excel) {
                    delete excel;
                    excel = nullptr;
                }
                QApplication::processEvents();
                QThread::msleep(100);
            } catch (...) {
                lastError = QString("创建Excel对象时发生未知异常");
                qDebug() << "  ✗" << lastError;
                if (excel) {
                    delete excel;
                    excel = nullptr;
                }
                QApplication::processEvents();
                QThread::msleep(100);
            }
        }
        
        qDebug() << "========== Excel应用程序对象创建结果 ==========";
        qDebug() << "创建成功:" << excelCreated;
        qDebug() << "应用程序名称:" << excelAppName;
        qDebug() << "最后错误:" << lastError;

        if (!excelCreated || !excel) {
            qDebug() << "========== Excel应用程序对象创建失败 ==========";
            qDebug() << "最后错误:" << lastError;
            qDebug() << "尝试的ProgID列表:" << excelProgIDs;
            qDebug() << "用户选择:" << excelType;
            LOG("错误: 所有Excel应用程序对象创建都失败 - " + lastError);
            
            QString errorMsg;
            if (excelType.toUpper() == "WPS") {
                // 如果用户选择WPS但所有ProgID都失败，询问是否使用Microsoft Excel
                qDebug() << "所有WPS ProgID都失败，询问用户是否使用Microsoft Excel";
                QString title = QString::fromUtf8("WPS Office未找到");
                QString msg1 = QString::fromUtf8("无法创建WPS Office应用程序对象。");
                QString msg2 = QString::fromUtf8("\n\n最后错误: %1");
                QString msg3 = QString::fromUtf8("\n\n可能的原因：");
                QString msg4 = QString::fromUtf8("\n1. WPS Office未安装或未正确安装");
                QString msg5 = QString::fromUtf8("\n2. WPS Office的COM组件未注册");
                QString msg6 = QString::fromUtf8("\n3. WPS Office版本过旧，不支持COM自动化");
                QString msg7 = QString::fromUtf8("\n\n是否使用Microsoft Excel继续保存？");
                QString msg8 = QString::fromUtf8("\n\n（如果选择\"否\"，将取消保存操作）");
                QString message = msg1 + msg2 + msg3 + msg4 + msg5 + msg6 + msg7 + msg8;
                QString errorText = lastError.isEmpty() ? QString::fromUtf8("未知错误") : lastError;
                
                QMessageBox::StandardButton reply = QMessageBox::question(
                    this,
                    title,
                    message.arg(errorText),
                    QMessageBox::Yes | QMessageBox::No,
                    QMessageBox::Yes
                );
                
                if (reply == QMessageBox::Yes) {
                    // 用户同意使用Microsoft Excel，重新尝试
                    qDebug() << "用户同意使用Microsoft Excel，重新尝试创建...";
                    excelProgIDs.clear();
                    excelProgIDs << "Excel.Application";
                    
                    // 清理之前的excel对象（如果存在）
                    if (excel) {
                        delete excel;
                        excel = nullptr;
                    }
                    
                    // 重新尝试创建Microsoft Excel
                    for (const QString &progID : excelProgIDs) {
                        qDebug() << "--- 重新尝试创建: " << progID << " ---";
                        try {
                            excel = new QAxObject(progID, this);
                            if (excel) {
                                QApplication::processEvents();
                                QThread::msleep(300);
                                
                                if (!excel->isNull()) {
                                    QVariant var = excel->property("Name");
                                    if (var.isValid() && !var.toString().isEmpty()) {
                                        excelAppName = var.toString();
                                        qDebug() << "  ✓ 成功创建Microsoft Excel:" << excelAppName;
                                        excelCreated = true;
                                        break;
                                    }
                                }
                                
                                if (excel) {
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
                    }
                    
                    if (!excelCreated || !excel) {
                        errorMsg = QString::fromUtf8("无法创建Microsoft Excel应用程序对象。\n\n请确保已安装Microsoft Excel。");
                        throw errorMsg;
                    }
                } else {
                    // 用户取消
                    errorMsg = QString::fromUtf8("用户取消了保存操作。");
                    throw errorMsg;
                }
            } else {
                QString msg1 = QString::fromUtf8("无法创建Excel应用程序对象。\n\n最后错误: %1\n\n请确保已安装以下软件之一：\n1. Microsoft Excel\n2. WPS Office（包含WPS表格组件）\n\n如果已安装但仍无法使用：\n- 请尝试不以管理员权限运行程序\n- 检查COM组件是否已正确注册\n- 查看日志文件了解详细信息\n\n注意：某些情况下，以管理员权限运行可能导致COM访问失败。");
                QString errText = lastError.isEmpty() ? QString::fromUtf8("未知错误") : lastError;
                errorMsg = msg1.arg(errText);
                throw errorMsg;
            }
        }
        
        qDebug() << "========== Excel应用程序对象创建成功 ==========";
        qDebug() << "使用的应用程序:" << excelAppName;

        // 获取版本信息
        QVariant versionVar = excel->property("Version");
        QString versionStr = versionVar.isValid() ? versionVar.toString() : "未知";
        
        // 检查是否为WPS Office
        // 注意：不要包含"ET"，因为Ket.Application可能返回Microsoft Excel
        bool isWPS = excelAppName.contains("WPS", Qt::CaseInsensitive) || 
                     excelAppName.contains("Kingsoft", Qt::CaseInsensitive);
        
        qDebug() << "========== Excel应用程序信息 ==========";
        qDebug() << "应用程序名称:" << excelAppName;
        qDebug() << "版本:" << versionStr;
        qDebug() << "是否为WPS:" << isWPS;

        // 设置Excel属性（Microsoft Excel和WPS Office都支持这些属性）
        try {
            excel->setProperty("Visible", false);  // 不显示Excel窗口
        } catch (...) {
            LOG("警告: 设置Visible属性时出现异常");
        }
        
        try {
            excel->setProperty("DisplayAlerts", false);  // 不显示警告对话框
        } catch (...) {
            LOG("警告: 设置DisplayAlerts属性时出现异常");
        }
        
        try {
            excel->setProperty("ScreenUpdating", false);  // 禁用屏幕更新以提高性能
        } catch (...) {
            LOG("警告: 设置ScreenUpdating属性时出现异常");
        }

        // 获取工作簿集合
        workbooks = excel->querySubObject("Workbooks");
        if (!workbooks) {
            throw QString("无法获取Excel工作簿集合，请检查Excel是否正常运行。");
        }

        // 打开目标文件
        qDebug() << "========== 打开Excel文件 ==========";
        qDebug() << "文件路径:" << filePath;
        qDebug() << "文件是否存在:" << QFile::exists(filePath);
        if (QFile::exists(filePath)) {
            QFileInfo fileInfo(filePath);
            qDebug() << "文件大小:" << fileInfo.size() << "字节";
        }
        qDebug() << "是否为WPS:" << isWPS;
        
        // WPS Office可能需要不同的打开方式
        QVariant openResult;
        try {
            if (isWPS) {
                qDebug() << "--- WPS打开方式 ---";
                // WPS Office: 尝试使用ReadOnly=false参数打开
                // 参数: FileName, UpdateLinks, ReadOnly
                try {
                    qDebug() << "  尝试Open(文件路径, 0, false)";
                    openResult = workbooks->dynamicCall("Open(const QString&, int, bool)", filePath, 0, false);
                    qDebug() << "  Open返回值 - isValid:" << openResult.isValid() << "value:" << openResult.toString();
                } catch (const QString &error) {
                    qDebug() << "  ✗ Open(带参数)失败:" << error;
                    // 如果带参数失败，尝试不带参数
                    qDebug() << "  尝试Open(文件路径)";
                    openResult = workbooks->dynamicCall("Open(const QString&)", filePath);
                    qDebug() << "  Open返回值 - isValid:" << openResult.isValid() << "value:" << openResult.toString();
                } catch (...) {
                    qDebug() << "  ✗ Open(带参数)未知异常";
                    // 如果带参数失败，尝试不带参数
                    qDebug() << "  尝试Open(文件路径)";
                    openResult = workbooks->dynamicCall("Open(const QString&)", filePath);
                    qDebug() << "  Open返回值 - isValid:" << openResult.isValid() << "value:" << openResult.toString();
                }
            } else {
                qDebug() << "--- Microsoft Excel打开方式 ---";
                // Microsoft Excel标准打开方式
                qDebug() << "  执行Open(文件路径)";
                openResult = workbooks->dynamicCall("Open(const QString&)", filePath);
                qDebug() << "  Open返回值 - isValid:" << openResult.isValid() << "value:" << openResult.toString();
            }
            
            if (!openResult.isValid()) {
                qDebug() << "✗ Open返回值无效";
                throw QString("无法打开Excel文件，请检查文件路径是否正确，文件是否存在且未被占用。\n\n文件路径: " + filePath);
            }
            
            qDebug() << "✓ 文件打开成功";
            // WPS需要额外的等待时间让文件完全打开
            if (isWPS) {
                qDebug() << "  WPS需要额外等待300ms";
                QApplication::processEvents();
                QThread::msleep(300);
            }
        } catch (const QString &error) {
            qDebug() << "✗ 打开文件异常:" << error;
            throw;
        } catch (...) {
            qDebug() << "✗ 打开文件未知异常";
            throw QString("无法打开Excel文件，发生未知异常。\n\n文件路径: " + filePath);
        }

        workbook = excel->querySubObject("ActiveWorkbook");
        if (!workbook) {
            throw QString("无法获取活动工作簿。");
        }

        // 获取第一个工作表
        qDebug() << "获取工作表集合...";
        QAxObject *sheets = workbook->querySubObject("Worksheets");
        if (!sheets) {
            qDebug() << "✗ 无法获取工作表集合";
            throw QString("无法获取工作表集合。");
        }
        qDebug() << "✓ 工作表集合获取成功";
        
        // 获取工作表数量
        try {
            QVariant sheetCount = sheets->property("Count");
            qDebug() << "工作表数量:" << sheetCount.toInt();
        } catch (...) {
            qDebug() << "⚠ 无法读取工作表数量";
        }

        // 方法1: 尝试使用ActiveSheet（更可靠）
        qDebug() << "尝试获取ActiveSheet...";
        worksheet = workbook->querySubObject("ActiveSheet");
        if (!worksheet || worksheet->isNull()) {
            qDebug() << "  ActiveSheet失败，尝试Item(1)...";
            if (worksheet) {
                delete worksheet;
                worksheet = nullptr;
            }
            // 方法2: 使用Item(1)获取第一个工作表
            worksheet = sheets->querySubObject("Item(int)", 1);
            if (!worksheet || worksheet->isNull()) {
                qDebug() << "  ✗ Item(1)也失败";
                if (worksheet) {
                    delete worksheet;
                    worksheet = nullptr;
                }
                delete sheets;
                throw QString("无法获取有效的工作表对象。工作表对象未正确初始化。");
            } else {
                qDebug() << "  ✓ Item(1)成功";
            }
        } else {
            qDebug() << "  ✓ ActiveSheet成功";
        }
        
        // 验证工作表名称
        try {
            QVariant sheetName = worksheet->property("Name");
            qDebug() << "工作表名称:" << sheetName.toString();
        } catch (...) {
            qDebug() << "⚠ 无法读取工作表名称";
        }
        
        // 检查工作表是否被保护
        try {
            QVariant isProtected = worksheet->property("ProtectContents");
            if (isProtected.isValid() && isProtected.toBool()) {
                LOG("警告: 工作表被保护，可能无法写入数据！");
            }
        } catch (...) {
        }
        
        delete sheets;  // 释放工作表集合对象

        // 激活工作表（重要：某些Excel版本需要先激活才能操作）
        if (worksheet && !worksheet->isNull()) {
            try {
                worksheet->dynamicCall("Activate()");
                QApplication::processEvents();
                QThread::msleep(100);
                
                // 重新验证工作表对象（激活后可能需要重新获取）
                QVariant nameCheck = worksheet->property("Name");
                if (!nameCheck.isValid()) {
                    // 重新获取ActiveSheet
                    QAxObject *newSheet = workbook->querySubObject("ActiveSheet");
                    if (newSheet && !newSheet->isNull()) {
                        delete worksheet;
                        worksheet = newSheet;
                    } else {
                        if (newSheet) delete newSheet;
                    }
                }
            } catch (...) {
            }
        }
        // 开始填充数据

        // ========== 填充数据 ==========
        // 获取 Range 对象用于写入数据
        QAxObject *range = nullptr;

        // ========== 标题行 ==========
        // 与 QXlsx 分支一致：标题沿用模板 A2 的固定文案，不再写入"设置"里的大标题
        LOGV(QString("标题沿用模板：%1").arg(currentTicket->ticketTitle));

        // 根据Excel模板的实际单元格位置填充数据


        // 1. 填充基本信息
        // 编号 - G3:I3（合并单元格）
        range = getExcelRange(worksheet, "G3:I3");
        if (range) {
            range->setProperty("Value", currentTicket->ticketNumber);
            // WPS需要额外的刷新操作
            if (isWPS) {
                QApplication::processEvents();
                QThread::msleep(50);
            }
            delete range;
            range = nullptr;
        } else {
            LOG("错误: 无法获取编号单元格 G3:I3");
        }

        // 发令单位 - C5:E5（合并单元格）
        qDebug() << "填充发令单位到 C5:E5:" << currentTicket->issuingUnit;
        range = getExcelRange(worksheet, "C5:E5");
        if (range) {
            qDebug() << "  Range对象获取成功，准备写入值";
            range->setProperty("Value", currentTicket->issuingUnit);
            QApplication::processEvents();
            QThread::msleep(50);
            QVariant verify = range->property("Value");
            qDebug() << "  写入后验证值:" << verify.toString();
            if (verify.toString() != currentTicket->issuingUnit && !currentTicket->issuingUnit.isEmpty()) {
                qDebug() << "  ⚠ 警告: 写入值与读取值不一致！";
                // 尝试再次写入
                range->setProperty("Value", currentTicket->issuingUnit);
                QApplication::processEvents();
                QThread::msleep(50);
            }
            delete range;
            range = nullptr;
        } else {
            LOG("错误: 无法获取发令单位单元格 C5:E5");
            qDebug() << "  ✗ 无法获取发令单位单元格 C5:E5";
        }

        // 发令人 - G5:I5（合并单元格）
        qDebug() << "填充发令人到 G5:I5:" << currentTicket->issuer;
        range = getExcelRange(worksheet, "G5:I5");
        if (range) {
            qDebug() << "  Range对象获取成功，准备写入值";
            range->setProperty("Value", currentTicket->issuer);
            QApplication::processEvents();
            QThread::msleep(50);
            QVariant verify = range->property("Value");
            qDebug() << "  写入后验证值:" << verify.toString();
            if (verify.toString() != currentTicket->issuer && !currentTicket->issuer.isEmpty()) {
                qDebug() << "  ⚠ 警告: 写入值与读取值不一致！";
                // 尝试再次写入
                range->setProperty("Value", currentTicket->issuer);
                QApplication::processEvents();
                QThread::msleep(50);
            }
            delete range;
            range = nullptr;
        } else {
            LOG("错误: 无法获取发令人单元格 G5:I5");
            qDebug() << "  ✗ 无法获取发令人单元格 G5:I5";
        }

        // 受令人 - C6:E6（合并单元格）
        qDebug() << "填充受令人到 C6:E6:" << currentTicket->recipient;
        range = getExcelRange(worksheet, "C6:E6");
        if (range) {
            qDebug() << "  Range对象获取成功，准备写入值";
            range->setProperty("Value", currentTicket->recipient);
            QApplication::processEvents();
            QThread::msleep(50);
            QVariant verify = range->property("Value");
            qDebug() << "  写入后验证值:" << verify.toString();
            if (verify.toString() != currentTicket->recipient && !currentTicket->recipient.isEmpty()) {
                qDebug() << "  ⚠ 警告: 写入值与读取值不一致！";
                // 尝试再次写入
                range->setProperty("Value", currentTicket->recipient);
                QApplication::processEvents();
                QThread::msleep(50);
            }
            delete range;
            range = nullptr;
        } else {
            LOG("错误: 无法获取受令人单元格 C6:E6");
            qDebug() << "  ✗ 无法获取受令人单元格 C6:E6";
        }

        // 受令时间 - 6G:6I（合并单元格，格式：年 月 日 时 分）
        // 判断：只有用户主动修改过时间才填充到操作表，默认时间（当前时间）不写入
        QString orderTimeStr = "";
        if (orderTimeModifiedByUser) {
            orderTimeStr = currentTicket->orderTime.toString("yyyy年MM月dd日hh时mm分");
        }
        range = getExcelRange(worksheet, "G6:I6");
        if (range) {
            range->setProperty("Value", orderTimeStr);
            LOGV(QString("受令时间: %1").arg(orderTimeStr.isEmpty() ? "未选择" : orderTimeStr));
            delete range;
        } else {
            LOG(QString("警告: 无法获取受令时间单元格(G6:I6)"));
        }

        // 操作开始时间 - 7C:7E（合并单元格，格式：年 月 日 时 分）
        // 判断：只有用户主动修改过时间才填充，默认不写入
        QString startTimeStr = "";
        if (operationStartTimeModifiedByUser) {
            startTimeStr = currentTicket->operationStartTime.toString("yyyy年MM月dd日hh时mm分");
        }
        range = getExcelRange(worksheet, "C7:E7");
        if (range) {
            range->setProperty("Value", startTimeStr);
            LOGV(QString("操作开始时间: %1").arg(startTimeStr.isEmpty() ? "未选择" : startTimeStr));
            delete range;
        } else {
            LOG(QString("警告: 无法获取操作开始时间单元格(C7:E7)"));
        }

        // 操作结束时间 - 7G:7I（合并单元格，格式：年 月 日 时 分）
        // 判断：只有用户主动修改过时间才填充，默认不写入
        QString endTimeStr = "";
        if (operationEndTimeModifiedByUser) {
            endTimeStr = currentTicket->operationEndTime.toString("yyyy年MM月dd日hh时mm分");
        }
        range = getExcelRange(worksheet, "G7:I7");
        if (range) {
            range->setProperty("Value", endTimeStr);
            LOGV(QString("操作结束时间: %1").arg(endTimeStr.isEmpty() ? "未选择" : endTimeStr));
            delete range;
        } else {
            LOG(QString("警告: 无法获取操作结束时间单元格(G7:I7)"));
        }

        // 操作任务 - C8:I8（合并单元格）
        range = getExcelRange(worksheet, "C8:I8");
        if (range) {
            range->setProperty("Value", currentTicket->operationTask);
            delete range;
            range = nullptr;
        } else {
            LOG("错误: 无法获取操作任务单元格 C8:I8");
        }

        // 2. 填充操作步骤
        LOG("========== 开始填充操作步骤 ==========");
        int totalSteps = currentTicket->steps.size();
        LOG("总步骤数: " + QString::number(totalSteps));
        
        // 新规则：
        // - 第一组：从第10行开始，列数为C到H，只能写14行（到第23行）
        //   如果总数大于14，在第24行写"转下页"
        //   然后隔7行（行25-31）
        // - 第二组：从第31行开始，可以写19行（到第49行）
        //   如果总数大于33，在第50行写"转下页"
        //   然后隔7行（行51-57）
        // - 第三组及以后：从第57行开始，每组可以写19行，每组间隔7行
        //   如果总数大于52，在第三组后写"转下页"，以此类推

        int successCount = 0;
        int accumulatedRowOffset = 0;  // 累积的行偏移量，用于处理多行内容
        int currentGroupStartRow = 10;  // 当前组的起始行号
        int currentGroupMaxRows = 14;   // 当前组的最大行数（第一组14行，其他组19行）
        int stepsInCurrentGroup = 0;    // 当前组已写入的步骤数
        int currentGroupIndex = 0;      // 当前组索引（0=第一组，1=第二组...）
        
        qDebug() << "========== 开始填充操作步骤，调试信息 ==========";
        qDebug() << "总步骤数:" << totalSteps;
        qDebug() << "初始累积偏移量:" << accumulatedRowOffset;
        
        for (int i = 0; i < totalSteps; i++) {
            const OperationStep &step = currentTicket->steps[i];
            
            QString description = step.description;
            int continuationTriggerChars = 45;  // 超过 45 字才触发延续行
            int continuationChars = 17;        // 延续行固定 17 字
            bool hasContinuation = description.length() > continuationTriggerChars;
            
            qDebug() << QString("--- 步骤%1 ---").arg(i+1);
            qDebug() << "  原始序号:" << step.sequence;
            qDebug() << "  内容长度:" << description.length() << "字符";
            qDebug() << "  是否有延续行:" << hasContinuation;
            qDebug() << "  当前组:" << currentGroupIndex << "起始行:" << currentGroupStartRow << "最大行数:" << currentGroupMaxRows;
            qDebug() << "  当前组已写入行数:" << (stepsInCurrentGroup + accumulatedRowOffset);
            
            // 检查当前步骤的首行是否能放入当前组
            int currentRowInGroup = stepsInCurrentGroup + accumulatedRowOffset;
            
            if (currentRowInGroup >= currentGroupMaxRows) {
                // 当前组已无空间，跳到下一组
                qDebug() << "  ⚠ 当前组已满，跳到下一组";
                
                // 切换到下一组
                if (currentGroupIndex == 0) {
                    currentGroupStartRow = 31;
                    currentGroupMaxRows = 19;
                } else if (currentGroupIndex == 1) {
                    currentGroupStartRow = 57;
                    currentGroupMaxRows = 19;
                } else {
                    static const int groupStartRows[] = {57, 83, 109, 135, 161, 187, 213, 239};
                    int groupArrayIndex = currentGroupIndex - 2;
                    
                    if (groupArrayIndex >= 0 && groupArrayIndex < 8) {
                        if (groupArrayIndex + 1 < 8) {
                            currentGroupStartRow = groupStartRows[groupArrayIndex + 1];
                        } else {
                            currentGroupStartRow = groupStartRows[7] + 26;
                        }
                    } else {
                        currentGroupStartRow = 239 + (groupArrayIndex - 7) * 26;
                    }
                    currentGroupMaxRows = 19;
                }
                currentGroupIndex++;
                stepsInCurrentGroup = 0;
                accumulatedRowOffset = 0;
                
                qDebug() << "  新组:" << currentGroupIndex << "起始行:" << currentGroupStartRow << "最大行数:" << currentGroupMaxRows;
            }
            
            // 计算基础行号（首行位置）
            int baseRow = currentGroupStartRow + stepsInCurrentGroup + accumulatedRowOffset;
            int currentRow = baseRow;
            
            qDebug() << "  写入首行，行号:" << currentRow << "序号:" << step.sequence;
            
            // 写入首行（包含序号）
            QString seqCell = QString("B%1").arg(currentRow);
            range = getExcelRange(worksheet, seqCell);
            if (range) {
                range->setProperty("Value", step.sequence);
                delete range;
                range = nullptr;
            } else {
                LOG(QString("错误：无法获取序号单元格 %1").arg(seqCell));
            }

            // 操作项目 - 首行：无延续行则全文，有延续行则 总字数 -17
            QString firstLineDesc = hasContinuation ? description.left(description.length() - continuationChars) : description;
            QString descRange = QString("C%1:H%1").arg(currentRow);
            range = getExcelRange(worksheet, descRange);
            if (range) {
                range->setProperty("Value", firstLineDesc);
                delete range;
                range = nullptr;
            } else {
                LOG(QString("错误：无法获取操作项目单元格 %1").arg(descRange));
            }

            // 处理延续行
            if (hasContinuation) {
                int nextRowInGroup = stepsInCurrentGroup + accumulatedRowOffset + 1;
                
                if (nextRowInGroup < currentGroupMaxRows) {
                    // 延续行可以在当前组
                    currentRow = baseRow + 1;
                    int groupEndRow = currentGroupStartRow + currentGroupMaxRows - 1;
                    if (currentRow <= groupEndRow) {
                        QString lineDesc = description.right(continuationChars);
                        descRange = QString("C%1:H%1").arg(currentRow);
                        range = getExcelRange(worksheet, descRange);
                        if (range) {
                            range->setProperty("Value", lineDesc);
                            delete range;
                        }
                        qDebug() << "  写入延续行，行号:" << currentRow;
                    }
                    accumulatedRowOffset += 1;
                } else {
                    // 延续行需要放到下一组
                    qDebug() << "  ⚠ 延续行超出当前组边界，放到下一组";
                    
                    // 切换到下一组
                    if (currentGroupIndex == 0) {
                        currentGroupStartRow = 31;
                        currentGroupMaxRows = 19;
                    } else if (currentGroupIndex == 1) {
                        currentGroupStartRow = 57;
                        currentGroupMaxRows = 19;
                    } else {
                        static const int groupStartRows[] = {57, 83, 109, 135, 161, 187, 213, 239};
                        int groupArrayIndex = currentGroupIndex - 2;
                        
                        if (groupArrayIndex >= 0 && groupArrayIndex < 8) {
                            if (groupArrayIndex + 1 < 8) {
                                currentGroupStartRow = groupStartRows[groupArrayIndex + 1];
                            } else {
                                currentGroupStartRow = groupStartRows[7] + 26;
                            }
                        } else {
                            currentGroupStartRow = 239 + (groupArrayIndex - 7) * 26;
                        }
                        currentGroupMaxRows = 19;
                    }
                    currentGroupIndex++;
                    stepsInCurrentGroup = 0;
                    accumulatedRowOffset = 0;
                    
                    qDebug() << "  新组:" << currentGroupIndex << "起始行:" << currentGroupStartRow << "最大行数:" << currentGroupMaxRows;
                    
                    // 在下一组写入延续行（不带序号）
                    currentRow = currentGroupStartRow + stepsInCurrentGroup;
                    QString lineDesc = description.right(continuationChars);
                    descRange = QString("C%1:H%1").arg(currentRow);
                    range = getExcelRange(worksheet, descRange);
                    if (range) {
                        range->setProperty("Value", lineDesc);
                        delete range;
                        qDebug() << "  在下一组写入延续行，行号:" << currentRow;
                    }
                    accumulatedRowOffset += 1;
                }
            }
            
            // 更新当前组的状态
            stepsInCurrentGroup++;  // 当前组步骤数 +1
            
            successCount++;
        }
        
        // ========== 填充"转下页"标记 ==========
        // "转下页"行号数组：24, 50, 76, 102, 128, 154, 180, 206, 232, 257
        // 判断逻辑（适配延续行跨页逻辑）：
        // - 如果 currentGroupIndex > 0（表示使用了多组），则除了最后一组外，其他组都写"转下页"
        // - 延续行跨页场景：第一组最后一行是带序号的首行，延续行在第二组第一行，此时第一组也需要写"转下页"
        static const int nextPageRows[] = {24, 50, 76, 102, 128, 154, 180, 206, 232, 257};
        int lastGroupIndex = currentGroupIndex;  // 最后一组的索引（0 表示第一组，1 表示第二组...）
        
        // 如果使用了多组（currentGroupIndex > 0），需要写"转下页"
        if (currentGroupIndex > 0) {
            // 遍历所有组，除了最后一组，其他组都写"转下页"
            for (int groupIdx = 0; groupIdx < lastGroupIndex; groupIdx++) {
                if (groupIdx < 10) {  // 最多支持 10 组
                    int nextPageRow = nextPageRows[groupIdx];
                    QString nextPageRange = QString("C%1:H%1").arg(nextPageRow);
                    range = getExcelRange(worksheet, nextPageRange);
                    if (range) {
                        range->setProperty("Value", "转下页");
                        delete range;
                        range = nullptr;
                    }
                }
            }
        }

        // ========== 填充备注和签名 ==========
        // 备注：B到I列，只在最后一组的那页写
        // 操作人：B到C列，监护人：E到F列，值班负责人：H到I列，这三个行数比备注行多1
        // 判断逻辑：
        // - 如果操作项目 <= 14，固定在25行写备注，26行写签名
        // - 如果操作项目 > 14，确定最后一组是哪一组，备注在最后一组起始行+20行，签名在备注行+1
        int remarkRow = 0;
        int signatureRow = 0;
        
        if (totalSteps <= 14) {
            // 只有第一组，备注固定在25行，签名在26行
            remarkRow = 25;
            signatureRow = 26;
        } else {
            // 有多组，需要计算最后一组的起始行
            // 组起始行数组：第一组10，第二组31，第三组57，第四组83，第五组109，第六组135，第七组161，第八组187，第九组213，第十组239
            static const int groupStartRows[] = {10, 31, 57, 83, 109, 135, 161, 187, 213, 239};
            int lastGroupIndex = currentGroupIndex;  // 最后一组的索引（0表示第一组，1表示第二组...）
            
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

        // 填充备注 - B到I列（合并单元格）
        QString remarkRange = QString("B%1:I%1").arg(remarkRow);
        range = getExcelRange(worksheet, remarkRange);
        if (range) {
            range->setProperty("Value", currentTicket->remarks);
            delete range;
            range = nullptr;
        } else {
            LOG("警告: 无法获取备注单元格(" + remarkRange + ")");
        }

        // 填充签名
        // 操作人 - B到C列（合并单元格）
        QString operatorRange = QString("B%1:C%1").arg(signatureRow);
        range = getExcelRange(worksheet, operatorRange);
        if (range) {
            range->setProperty("Value", currentTicket->operatorName);
            delete range;
            range = nullptr;
        } else {
            LOG("警告: 无法获取操作人单元格(" + operatorRange + ")");
        }

        // 监护人 - E到F列（合并单元格）
        QString supervisorRange = QString("E%1:F%1").arg(signatureRow);
        range = getExcelRange(worksheet, supervisorRange);
        if (range) {
            range->setProperty("Value", currentTicket->supervisorName);
            delete range;
            range = nullptr;
        } else {
            LOG("警告: 无法获取监护人单元格(" + supervisorRange + ")");
        }

        // 值班负责人 - H到I列（合并单元格）
        QString dutyOfficerRange = QString("H%1:I%1").arg(signatureRow);
        range = getExcelRange(worksheet, dutyOfficerRange);
        if (range) {
            range->setProperty("Value", currentTicket->dutyOfficerName);
            delete range;
            range = nullptr;
        } else {
            LOG("警告: 无法获取值班负责人单元格(" + dutyOfficerRange + ")");
        }

        // 步骤6: 不再裁剪多余空白页（保留所有行）
        // 注释：用户要求保存后不进行剪裁，保留完整的Excel文件
        
        // 强制刷新计算和应用所有更改
        qDebug() << "========== 刷新计算和应用更改 ==========";
        try {
            qDebug() << "设置ScreenUpdating = true";
            excel->setProperty("ScreenUpdating", true);
            qDebug() << "  ✓ ScreenUpdating设置成功";
        } catch (...) {
            qDebug() << "  ✗ ScreenUpdating设置失败";
        }
        
        try {
            qDebug() << "执行excel->Calculate()";
            excel->dynamicCall("Calculate");
            qDebug() << "  ✓ excel->Calculate()成功";
        } catch (...) {
            qDebug() << "  ✗ excel->Calculate()失败";
        }
        
        try {
            qDebug() << "执行worksheet->Calculate()";
            worksheet->dynamicCall("Calculate");
            qDebug() << "  ✓ worksheet->Calculate()成功";
        } catch (...) {
            qDebug() << "  ✗ worksheet->Calculate()失败";
        }
        
        // WPS Office需要额外的数据刷新操作
        if (isWPS) {
            qDebug() << "--- WPS额外刷新操作 ---";
            // 强制刷新工作表数据
            try {
                qDebug() << "  WPS: 再次执行worksheet->Calculate()";
                worksheet->dynamicCall("Calculate");
                QApplication::processEvents();
                QThread::msleep(300);
                qDebug() << "  ✓ WPS Calculate()完成";
            } catch (...) {
                qDebug() << "  ✗ WPS Calculate()失败";
            }
            
            // 尝试刷新工作簿
            try {
                qDebug() << "  WPS: 尝试RefreshAll()";
                workbook->dynamicCall("RefreshAll()");
                qDebug() << "  ✓ WPS RefreshAll()成功";
            } catch (...) {
                qDebug() << "  ⚠ WPS不支持RefreshAll()，忽略";
                // WPS可能不支持RefreshAll，忽略错误
            }
        }
        
        qDebug() << "等待" << (isWPS ? 800 : 500) << "ms确保计算完成";
        QApplication::processEvents();
        QThread::msleep(isWPS ? 800 : 500);  // WPS需要更长的等待时间，确保计算完成
        qDebug() << "刷新完成";
        
        // 保存文件（确保数据写入）
        // WPS Office需要特殊处理：可能需要使用SaveAs或需要额外的刷新操作
        if (isWPS) {
            // WPS Office特殊处理
            // WPS可能需要使用SaveAs而不是Save，并且需要明确指定文件格式
            bool saveSuccess = false;
            try {
                // 方法1: 先尝试使用SaveAs保存（明确指定格式）
                // xlExcel8 = 56 (Excel 97-2003格式)
                QVariant saveResult = workbook->dynamicCall("SaveAs(const QString&, int)", filePath, 56);
                // WPS可能不返回有效值，但保存可能已成功
                saveSuccess = true;
                QApplication::processEvents();
                QThread::msleep(300);
            } catch (...) {
                // SaveAs失败，尝试使用Save
                try {
                    workbook->dynamicCall("Save()");
                    saveSuccess = true;
                } catch (const QString &error) {
                    LOG("错误: WPS Save()调用时发生错误: " + error);
                } catch (...) {
                    LOG("错误: WPS Save()调用时发生未知异常");
                }
            }
            
            // WPS需要额外的等待和刷新时间
            QApplication::processEvents();
            QThread::msleep(800);  // WPS需要更长的等待时间
            
            // 无论SaveAs是否成功，都再执行一次Save确保数据写入
            // 这对于WPS很重要，因为WPS可能需要多次保存才能确保数据写入
            if (saveSuccess) {
                try {
                    workbook->dynamicCall("Save()");
                    QApplication::processEvents();
                    QThread::msleep(300);
                } catch (...) {
                    // 忽略第二次保存的错误，第一次可能已成功
                }
            }
        } else {
            // Microsoft Excel标准保存方式
            try {
                workbook->dynamicCall("Save()");
            } catch (const QString &error) {
                LOG("错误: Save()调用时发生错误: " + error);
            } catch (...) {
                LOG("错误: Save()调用时发生未知异常");
            }
        }
        
        // 等待保存完成（给Excel/WPS写盘时间）
        QApplication::processEvents();
        QThread::msleep(isWPS ? 1000 : 500);  // WPS需要更长的等待时间
        
        // 验证文件是否保存成功
        qDebug() << "========== 验证文件保存结果 ==========";
        if (QFile::exists(filePath)) {
            QFileInfo fileInfo(filePath);
            qint64 fileSize = fileInfo.size();
            QDateTime lastModified = fileInfo.lastModified();
            qDebug() << "文件存在: 是";
            qDebug() << "文件大小:" << fileSize << "字节";
            qDebug() << "最后修改时间:" << lastModified.toString("yyyy-MM-dd hh:mm:ss");
            
            if (fileSize < 5000) {
                LOG(QString("警告: 文件大小异常小（%1字节），可能保存失败或内容为空！").arg(fileSize));
                qDebug() << "⚠ 警告: 文件大小异常小，可能保存失败或内容为空！";
            } else {
                qDebug() << "✓ 文件大小正常";
            }
            
            // 尝试读取文件前几个字节验证
            QFile testFile(filePath);
            if (testFile.open(QIODevice::ReadOnly)) {
                QByteArray header = testFile.read(100);
                testFile.close();
                qDebug() << "文件头信息: 前100字节已读取，大小=" << header.size() << "字节";
                qDebug() << "文件头十六进制(前32字节):" << header.left(32).toHex().toUpper();
            } else {
                qDebug() << "⚠ 无法打开文件进行验证";
            }
        } else {
            LOG("错误: 文件不存在，保存失败！");
            qDebug() << "✗ 错误: 文件不存在，保存失败！";
        }

        // 关闭工作簿
        // WPS Office可能需要不同的关闭方式
        if (isWPS) {
            // WPS Office: 先确保保存完成，然后关闭
            try {
                // 再次确保保存
                workbook->dynamicCall("Save()");
                QApplication::processEvents();
                QThread::msleep(500);
            } catch (...) {
                // 忽略保存错误
            }
            // WPS可能需要使用Close(false)或不带参数的Close
            try {
                workbook->dynamicCall("Close(bool)", false);
            } catch (...) {
                // 如果失败，尝试不带参数
                try {
                    workbook->dynamicCall("Close()");
                } catch (...) {
                    LOG("警告: WPS关闭工作簿时出错");
                }
            }
        } else {
            // Microsoft Excel: false表示不保存，因为已经Save()了
            workbook->dynamicCall("Close(bool)", false);
        }
        QApplication::processEvents();
        QThread::msleep(isWPS ? 500 : 300);  // WPS需要更长的等待时间

        if (excel) {
            excel->dynamicCall("Quit()");
            QApplication::processEvents();
            QThread::msleep(isWPS ? 1000 : 500);  // WPS需要更长的等待时间
        }

        LOG("========== Excel文件写入完成 ==========");
        LOG("文件路径: " + filePath);

        // 验证文件是否保存成功
        if (!QFile::exists(filePath)) {
            LOG("✗ 错误: 文件不存在，保存可能失败！");
        }

        // 清理
        if (worksheet) {
            delete worksheet;
            worksheet = nullptr;
        }
        if (workbook) {
            delete workbook;
            workbook = nullptr;
        }
        if (workbooks) {
            delete workbooks;
            workbooks = nullptr;
        }
        if (excel) {
            delete excel;
            excel = nullptr;
        }

        // 显示成功消息（如果需要）
        if (showMessage) {
            QString successMsg = QString::fromUtf8("Excel文件已成功保存到:\n%1\n\n使用的软件: %2").arg(filePath).arg(excelAppName);
            QMessageBox::information(this, QString::fromUtf8("成功"), successMsg);
        }
    } catch (const QString &error) {
        LOG("Excel写入错误: " + error);
        QString title = QString::fromUtf8("Excel写入错误");
        QString msg = QString::fromUtf8("写入Excel文件时发生错误：\n\n%1\n\n请检查：\n1. 是否已安装Microsoft Excel或WPS Office（包含WPS表格）\n2. COM组件是否已正确注册\n3. 文件路径是否有效\n4. 文件是否被其他程序占用\n\n提示：程序会自动尝试Microsoft Excel和WPS Office，如果都不可用会显示此错误。");
        QMessageBox::critical(this, title, msg.arg(error));

        // 清理资源
        if (worksheet) {
            delete worksheet;
            worksheet = nullptr;
        }
        if (workbook) {
            try {
                workbook->dynamicCall("Close(false)");  // 不保存
            } catch (...) {
                LOG("关闭工作簿时出错");
            }
            delete workbook;
            workbook = nullptr;
        }
        if (workbooks) {
            delete workbooks;
            workbooks = nullptr;
        }
        if (excel) {
            try {
                excel->dynamicCall("Quit()");
                QApplication::processEvents();
                QThread::msleep(300);
            } catch (...) {
                LOG("退出Excel时出错");
            }
            delete excel;
            excel = nullptr;
        }

        // 如果出错，删除已创建的文件
        if (QFile::exists(filePath)) {
            QFile::remove(filePath);
        }
    }

    // 清理COM（注意：不要卸载COM，因为Qt可能还需要使用）
    // COM的卸载应该由Qt或系统自动管理
    // 手动卸载可能导致Qt的COM支持失效
    LOG("========== Excel写入流程结束 ==========");
}
#endif


//-----------------------------------------------------------------------------
// 区域4: 从Excel导入
// 功能: 读取基本信息与操作步骤，回填到界面
// 依赖: QXlsx库（.xls 需借助 COM 先转成 .xlsx）, stepsTable, currentTicket
// 读取规则:
//   - 基本信息固定读 G3 / C5 / G5 / C6 / G6 / C7 / G7 / C8（与区域2的写入位置对应）
//   - 步骤按"块"读取：B 列有序号即视为新步骤，C 列为内容
//   - 序号为空且内容以"。"结尾的行，视为上一行的"延续行"拼回去
//-----------------------------------------------------------------------------
void MainWindow::onImportFromExcelClicked()
{
    QString fileName = QFileDialog::getOpenFileName(this, "选择Excel文件", "", "Excel文件 (*.xlsx *.xls)");
    if (fileName.isEmpty()) {
        return;
    }
    
#ifdef QXLSX_LIBRARY
    QString actualFileName = fileName;  // 实际要读取的文件名
    QString tempXlsxFile;  // 临时转换后的.xlsx文件路径
    
    // 检查文件扩展名，如果是.xls，需要转换为.xlsx
    QFileInfo fileInfo(fileName);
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
            workbook = workbooks->querySubObject("Open(const QString&)", fileName);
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
        
        LOG("========== 开始从Excel导入数据 ==========");
        LOG("文件路径: " + fileName);
        
        // 1. 读取基本信息
        LOG("读取基本信息...");
        QString ticketNumber = xlsx.read("G3").toString().trimmed();
        QString issuingUnit = xlsx.read("C5").toString().trimmed();
        QString issuer = xlsx.read("G5").toString().trimmed();
        QString recipient = xlsx.read("C6").toString().trimmed();
        QString orderTimeStr = xlsx.read("G6").toString().trimmed();
        QString startTimeStr = xlsx.read("C7").toString().trimmed();
        QString endTimeStr = xlsx.read("G7").toString().trimmed();
        QString operationTask = xlsx.read("C8").toString().trimmed();  // 从C8读取（合并单元格C8:I8的数据在C8）
        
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
            // 组起始行数组：第一组10，第二组31，第三组57，第四组83，第五组109，第六组135，第七组161，第八组187，第九组213，第十组239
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
        // 合并单元格的数据在左上角单元格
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
            return;
        }
        
        // 4. 填充到UI和数据结构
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
        
        // 日期时间：从 Excel 导入的时间视为用户设置的时间
        // 如果时间有效，设置为导入的时间；如果无效，设置为当前时间（默认值）
        QDateTime currentDateTime = QDateTime::currentDateTime();
        if (orderTime.isValid() && orderTime.date() != minDate) {
            // 导入有效时间时，允许信号触发（因为这是用户导入的数据）
            if (orderDatePicker) orderDatePicker->setSelectedDate(orderTime.date());
            if (orderTimePicker) orderTimePicker->setTime(orderTime.time());
            orderTimeModifiedByUser = true;  // 从 Excel 导入的时间视为用户设置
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
            operationStartTimeModifiedByUser = true;  // 从 Excel 导入的时间视为用户设置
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
            operationEndTimeModifiedByUser = true;  // 从 Excel 导入的时间视为用户设置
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
        
        // 操作任务（下拉框）
        if (!operationTask.isEmpty()) {
            QLineEdit *taskLineEdit = operationTaskCombo->lineEdit();
            if (taskLineEdit) {
                taskLineEdit->setText(operationTask);
            }
            // 直接设置到currentTicket对象，确保数据正确
            currentTicket->operationTask = operationTask;
        } else {
            QLineEdit *taskLineEdit = operationTaskCombo->lineEdit();
            if (taskLineEdit) {
                taskLineEdit->clear();
            }
            operationTaskCombo->setCurrentIndex(-1);
            currentTicket->operationTask = "";
        }
        
        // 操作步骤
        currentTicket->steps = importedSteps;
        
        // 备注和签名
        remarksEdit->setPlainText(remarks);
        operatorEdit->setText(operatorName);
        supervisorEdit->setText(supervisorName);
        dutyOfficerEdit->setText(dutyOfficerName);
        
        // 保存到currentTicket对象（更新其他字段）
        saveCurrentTicketData();
        
        // 刷新表格显示
        currentPage = 1;
        updateStepsTable();
        
        LOG("========== Excel导入完成 ==========");
        QMessageBox::information(this, "导入成功", 
            QString("成功导入数据：\n\n")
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
        LOG("Excel导入错误: " + error);
        QMessageBox::critical(this, "导入错误", QString("导入Excel文件时发生错误：\n\n%1").arg(error));
        
        // 如果使用了临时转换文件，删除它
        if (!tempXlsxFile.isEmpty() && QFile::exists(tempXlsxFile)) {
            QFile::remove(tempXlsxFile);
        }
    } catch (...) {
        LOG("Excel导入错误: 未知错误");
        QMessageBox::critical(this, "导入错误", "导入Excel文件时发生未知错误。");
        
        // 如果使用了临时转换文件，删除它
        if (!tempXlsxFile.isEmpty() && QFile::exists(tempXlsxFile)) {
            QFile::remove(tempXlsxFile);
        }
    }
#else
    QMessageBox::warning(this, "功能不可用", "Excel导入功能需要QXlsx库支持。\n\n当前编译版本未包含QXlsx库。");
#endif
}

//-----------------------------------------------------------------------------
// 区域5: 从文本导入
// 功能: 从文本文件读取操作步骤（格式: 序号:操作描述）
// 依赖: stepsTable, currentTicket
//-----------------------------------------------------------------------------
void MainWindow::onImportFromTextClicked()
{
    QString fileName = QFileDialog::getOpenFileName(this, "选择文本文件", "", "文本文件 (*.txt)");
    if (fileName.isEmpty()) {
        return;
    }
    
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "错误", "无法打开文件: " + fileName);
        return;
    }
    
    QTextStream in(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    in.setCodec("UTF-8");
#endif
    
    QList<OperationStep> importedSteps;
    int lineNumber = 0;
    
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        lineNumber++;
        
        if (line.isEmpty()) {
            continue;
        }
        
        // 解析格式：序号:操作项目描述
        int colonIndex = line.indexOf(':');
        if (colonIndex <= 0) {
            LOG(QString("警告: 第%1行格式不正确，跳过: %2").arg(lineNumber).arg(line));
            continue;
        }
        
        bool ok;
        int sequence = line.left(colonIndex).trimmed().toInt(&ok);
        if (!ok) {
            LOG(QString("警告: 第%1行序号格式不正确，跳过: %2").arg(lineNumber).arg(line));
            continue;
        }
        
        QString description = line.mid(colonIndex + 1).trimmed();
        if (description.isEmpty()) {
            continue;
        }
        
        OperationStep step;
        step.sequence = sequence;
        step.description = description;
        step.rehearsed = false;
        step.completed = false;
        importedSteps.append(step);
    }
    
    file.close();
    
    if (importedSteps.isEmpty()) {
        QMessageBox::warning(this, "提示", "文本文件中没有有效的操作步骤数据。");
        return;
    }
    
    // 确认导入
    int ret = QMessageBox::question(this, "确认导入", 
        QString("将导入 %1 个操作步骤，是否继续？\n\n注意：这将替换当前的所有操作步骤。").arg(importedSteps.size()),
        QMessageBox::Yes | QMessageBox::No);
    
    if (ret == QMessageBox::Yes) {
        // 替换当前操作步骤
        currentTicket->steps = importedSteps;
        
        // 重新编号，确保序号连续
        for (int i = 0; i < currentTicket->steps.size(); i++) {
            currentTicket->steps[i].sequence = i + 1;
        }
        
        // 刷新表格显示
        currentPage = 1;
        updateStepsTable(); 
        QMessageBox::information(this, "导入成功", QString("成功导入 %1 个操作步骤！").arg(importedSteps.size())); 
    } 
}
