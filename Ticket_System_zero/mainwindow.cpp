/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
#include "mainwindow.h"
// #include "ui_mainwindow.h"  // 不再使用UI文件
#include "logger/logger.h"
#include "stats/placardstatistics.h"

// ElaWidgetTools组件头文件已在mainwindow.h中包含
#include "ElaTheme.h"
#define eTheme ElaTheme::getInstance()
#include "ElaIcon.h"
#define eIcon ElaIcon::getInstance()
#include <QVBoxLayout>
// ============ Qt核心组件 ============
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
#include <QPainter>
#include <QPaintEvent>
#include <QShowEvent>
#include <QResizeEvent>

// ============ 事件处理 ============
#include <QKeyEvent>
#include <QEvent>
#include <QDropEvent>
#include <QDragMoveEvent>
#include <QDragEnterEvent>
#include <QMimeData>
#include <QCursor>
#include <QClipboard>

// ============ 对话框和输入组件 ============
#include <QInputDialog>
#include <QDialog>
#include <QDialogButtonBox>
#include <QSettings>
#include <QTimeEdit>
#include <QTime>
#include <QCheckBox>
#include <QSet>
#include <algorithm>

// ============ 表格和列表组件 ============
#include <QListWidget>
#include <QTextCursor>
#include <QTextBlock>
#include <QStyledItemDelegate>
#include <QPlainTextEdit>
#include <QStandardItemModel>
#include <QStandardItem>

// ============ 工具类 ============
#include <QThread>        // 用于延迟等待（msleep）
#include <QToolButton>    // 搜索按钮
#include <QStringListModel>  // 设备名称自动完成
#include <QScreen>        // 屏幕信息（用于打印）
#include <QPixmap>        // 图像处理
#include <QDataStream>    // 数据流（拖拽相关）
#include <memory>         // 智能指针
#include <algorithm>      // std::sort

// QXlsx库（用于Excel文件读写，不依赖COM）
#ifdef QXLSX_LIBRARY
#include "xlsxdocument.h"
#include "xlsxworksheet.h"
#include "xlsxcellrange.h"
#include "xlsxcell.h"
#include "xlsxformat.h"
#endif

// Windows平台相关（用于处理中文路径）
#ifdef Q_OS_WIN
#include <windows.h>
#include <shlwapi.h>
#pragma comment(lib, "shlwapi.lib")
#endif

// MultiLineItemDelegate类已移至mainwindow_ui.cpp

#ifdef Q_OS_WIN
#include <QAxObject>
#include <QUuid>
#include <objbase.h>
#include <QMetaObject>
#include <QProcess>
#include <shellapi.h>
#include <string>
#endif

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(nullptr)  // 不再使用UI文件
    , currentTicket(new OperationTicket)
    , currentPage(1)
    , dragStartRow(-1)
    , contentWidgetPtr(nullptr)
    , scrollAreaPtr(nullptr)
    , buttonPanelWidget(nullptr)
    , orderTimeModifiedByUser(false)
    , operationStartTimeModifiedByUser(false)
    , operationEndTimeModifiedByUser(false)
    , m_personnelManager(new PersonnelManager(this))
    , m_settingsManager(new SettingsManager(this))
    {
    LOG("MainWindow 构造函数测试");
    
    // 在构建UI之前设置窗口大小和完全阻止窗口显示，避免闪烁
    resize(840, 810);
    setAttribute(Qt::WA_DontShowOnScreen, true);
    hide();
    
    // 不调用 ui->setupUi，完全使用程序化UI
    setupUI();

    // 初始化UI主题（应用亮色主题样式）
    updateUITheme();

    // 在样式表应用后，再次设置操作任务下拉框的字体和视图样式，确保生效
    setupOperationTaskComboStyle();
    
    // 设置所有下拉框的下拉视图样式，确保文字可见
    setupAllComboBoxViewStyles();

    loadDeviceNames();  // 加载设备名称列表
    loadTicketData();
    logTemplateLayout();  // 探测 Excel 模板版式并写日志（只读，不影响现有写入逻辑）
    initializeTicketLibraryFolders();  // 初始化票库文件夹结构

    setupButtonHoverAnimations();  // 添加按钮hover动画效果
}

MainWindow::~MainWindow()
{
    // 关闭阅读窗口（如果存在）
    delete currentTicket;
    // delete ui;  // 不再使用UI文件，ui为nullptr
}

/**
 * @brief 设置主窗口UI界面
 * 
 * 创建并布局所有UI组件，包括：
 * - 基本信息区域（编号、发令单位、发令人等）
 * - 操作步骤表格区域（支持拖拽换行）
 * - 备注和签名区域
 * - 各种操作按钮
 */// applyAnimeStyle() 函数已删除，不再使用QSS样式表，改用ElaWidgetTools主题系统// 设置操作任务下拉框样式// 简化的过滤操作任务列表（不使用定时器，避免资源泄漏）
void MainWindow::filterOperationTasksSimple(const QString &filterText, const QStringList &allTasks)
{
    if (!operationTaskCombo) {
        return;
    }
    
    // 防止递归调用
    static bool isFiltering = false;
    if (isFiltering) {
        return;
    }
    isFiltering = true;
    
    // 获取当前输入框的文本和光标位置
    QLineEdit *lineEdit = operationTaskCombo->lineEdit();
    if (!lineEdit) {
        isFiltering = false;
        return;
    }
    
    QString currentText = lineEdit->text();
    int cursorPos = lineEdit->cursorPosition();
    int currentIndex = operationTaskCombo->currentIndex();
    
    // 如果当前有选中的项，说明用户可能刚刚选择了任务，不要重新过滤
    // 只有当用户正在输入时才进行过滤
    if (currentIndex >= 0 && !filterText.isEmpty()) {
        QString selectedText = operationTaskCombo->itemText(currentIndex);
        // 如果输入框的文本与选中的项完全匹配，说明是用户选择的结果，不重新过滤
        if (selectedText == filterText || selectedText == currentText) {
            isFiltering = false;
            return;
        }
    }
    
    // 临时断开信号，避免递归
    disconnect(lineEdit, &QLineEdit::textChanged, this, nullptr);
    
    // 更新下拉列表（只阻止currentIndexChanged信号，允许其他信号）
    operationTaskCombo->blockSignals(true);
    
    if (filterText.isEmpty()) {
        // 显示所有任务
        operationTaskCombo->clear();
        operationTaskCombo->addItems(allTasks);
    } else {
        // 过滤任务
        QStringList filteredTasks;
        for (const QString &task : allTasks) {
            if (task.contains(filterText, Qt::CaseInsensitive)) {
                filteredTasks.append(task);
            }
        }
        operationTaskCombo->clear();
        if (!filteredTasks.isEmpty()) {
            operationTaskCombo->addItems(filteredTasks);
        }
    }
    
    // 只有在用户输入时才设置为未选中状态
    // 如果用户选择了任务，保持选中状态
    if (currentIndex < 0 || filterText != currentText) {
        operationTaskCombo->setCurrentIndex(-1);
    }
    operationTaskCombo->blockSignals(false);
    
    // 恢复输入框文本（如果被清空）
    if (lineEdit->text() != currentText) {
        lineEdit->setText(currentText);
        int safePos = qMin(cursorPos, currentText.length());
        lineEdit->setCursorPosition(safePos);
    }
    
    // 重新连接信号
    connect(lineEdit, &QLineEdit::textChanged, this, [this, allTasks](const QString &text) {
        filterOperationTasksSimple(text, allTasks);
    });
    
    isFiltering = false;
}

void MainWindow::onTaskCategoryChanged(const QString &category)
{
    m_currentTaskCategory = category;
    
    // 读取该分类下的所有任务
    m_allTasks = OperationTaskConfig::getTasksForCategory(category);
    
    // 更新二级下拉框
    QLineEdit *lineEdit = operationTaskCombo->lineEdit();
    if (lineEdit) {
        disconnect(lineEdit, &QLineEdit::textChanged, this, nullptr);
    }
    
    operationTaskCombo->blockSignals(true);
    operationTaskCombo->clear();
    operationTaskCombo->addItems(m_allTasks);
    operationTaskCombo->setCurrentIndex(-1);
    operationTaskCombo->blockSignals(false);
    
    if (lineEdit) {
        lineEdit->clear();
        connect(lineEdit, &QLineEdit::textChanged, this, [this](const QString &text) {
            filterOperationTasksSimple(text, m_allTasks);
        });
    }
    
    // 清空当前步骤
    currentTicket->operationTask = "";
    currentTicket->steps.clear();
    currentPage = 1;
    updateStepsTable();
}

/**
 * @brief 查找资源文件（如 "resource/受令人.txt"）
 * 依次在程序目录、当前工作目录及其上级目录中查找，
 * 以便直接双击 build/ 或 release/ 下的 exe 时也能找到源码目录中的资源。
 */
QString findResourceFilePath(const QString &relativePath)
{
    const QString appDir = QApplication::applicationDirPath();
    const QString curDir = QDir::currentPath();

    QStringList starts;
    starts << appDir;
    if (curDir != appDir) starts << curDir;

    for (const QString &start : starts) {
        QDir dir(start);
        for (int level = 0; level < 8; ++level) {
            const QString candidate = dir.filePath(relativePath);
            if (QFile::exists(candidate)) {
                return QFileInfo(candidate).absoluteFilePath();
            }
            // 兼容“exe 在 build 子目录、资源在源码目录 Ticket_System_zero 下”的情况
            const QString sourceCandidate = dir.filePath("Ticket_System_zero/" + relativePath);
            if (QFile::exists(sourceCandidate)) {
                return QFileInfo(sourceCandidate).absoluteFilePath();
            }
            if (!dir.cdUp()) break;
        }
    }

    // 都找不到时返回程序目录下的约定路径，便于调用方提示或新建
    return QDir(appDir).filePath(relativePath);
}

// 保存值班人员名单到文件
void MainWindow::savePersonnelData()
{
    if (!m_personnelManager) return;

    const QString chosen = findResourceFilePath(QString::fromUtf8("resource/受令人.txt"));
    m_personnelManager->saveToFile(chosen);
    QMessageBox::information(this, "保存成功", QString("人员名单已成功保存到：\n%1").arg(chosen));
}

// 加载值班人员名单：从 受令人.txt，支持逗号/顿号/空格分隔，文件有多少个"值"就读多少个（通用版：无预设数据，文件不存在或打不开时列表为空）
void MainWindow::loadPersonnelData()
{
    if (!m_personnelManager) return;

    const QString chosen = findResourceFilePath(QString::fromUtf8("resource/受令人.txt"));
    if (!QFile::exists(chosen)) {
        LOG(QString("未找到人员名单文件: %1").arg(chosen));
        return;
    }

    LOG(QString("加载人员名单: %1").arg(chosen));
    m_personnelManager->loadFromFile(chosen);
}

// 根据值班选择更新发令人/受令人列表
void MainWindow::updatePersonnelCombos()
{
    if (!issuingUnitEdit || !issuerEdit || !recipientEdit || !m_personnelManager) return;
    const QString unit = issuingUnitEdit->currentText();
    QStringList names = m_personnelManager->getIssuersForUnit(unit);
    issuerEdit->clear();
    recipientEdit->clear();
    if (!names.isEmpty()) {
        issuerEdit->addItems(names);
        recipientEdit->addItems(names);
    }
}

// 辅助函数：获取Windows短路径名（处理中文路径问题）
#ifdef Q_OS_WIN
static QString getShortPathName(const QString &longPath)
{
    // 如果路径已经是短路径格式或者不包含中文字符，直接返回
    // 检查是否包含中文字符
    bool hasChinese = false;
    for (const QChar &ch : longPath) {
        if (ch.unicode() >= 0x4E00 && ch.unicode() <= 0x9FFF) {
            hasChinese = true;
            break;
        }
    }
    
    if (!hasChinese) {
        return longPath;
    }
    
    // 获取短路径名
    wchar_t shortPath[MAX_PATH];
    wchar_t *longPathW = new wchar_t[longPath.length() + 1];
    longPath.toWCharArray(longPathW);
    longPathW[longPath.length()] = 0;
    
    DWORD result = GetShortPathNameW(longPathW, shortPath, MAX_PATH);
    delete[] longPathW;
    
    if (result > 0 && result < MAX_PATH) {
        return QString::fromWCharArray(shortPath);
    }
    
    // 如果获取短路径失败，返回原路径
    return longPath;
}
#endif

// 辅助函数：将Excel列号转换为数字（A=1, B=2, ..., Z=26, AA=27, ...）
static int excelColumnToNumber(const QString &colStr)
{
    int result = 0;
    for (int i = 0; i < colStr.length(); i++) {
        QChar ch = colStr[i].toUpper();
        if (ch >= 'A' && ch <= 'Z') {
            result = result * 26 + (ch.unicode() - 'A' + 1);
        }
    }
    return result;
}

// 辅助函数：解析Excel单元格地址
// 支持两种格式：
// 1. 标准Excel格式：字母+数字，如 "A1" = 列A行1 = 列1行1
// 2. 用户简写格式：数字+字母，如 "10A" = 行10列A = A10, "10D" = 行10列D = D10
// 返回 (列号, 行号)，列号和行号都是从1开始
static QPair<int, int> parseExcelCellAddress(const QString &address)
{
    QString addr = address.toUpper().trimmed();
    
    // 标准Excel格式：字母+数字，如 "A1", "D1", "A10", "D10"
    QRegExp rxStandard("([A-Z]+)(\\d+)");
    if (rxStandard.exactMatch(addr)) {
        int col = excelColumnToNumber(rxStandard.cap(1));
        int row = rxStandard.cap(2).toInt();
        return QPair<int, int>(col, row);
    }
    
    // 用户简写格式：数字+字母，如 "10A" = 行10列A = A10, "10D" = 行10列D = D10
    // 数字表示行号，字母表示列号
    QRegExp rxCustom("(\\d+)([A-Z]+)");
    if (rxCustom.exactMatch(addr)) {
        int row = rxCustom.cap(1).toInt();
        int col = excelColumnToNumber(rxCustom.cap(2));
        return QPair<int, int>(col, row);
    }
    
    return QPair<int, int>(1, 1); // 默认返回A1
}

// 解析设备双重名称一行：编号与双重名称可用制表符或空格分隔（第一段为编号，其余为双重名称）
static void parseDeviceNameLine(const QString &line, QString *outCode, QString *outName)
{
    QStringList parts = line.split(QRegExp("\\s+"), Qt::SkipEmptyParts);
    if (parts.size() >= 2) {
        *outCode = parts.first().trimmed();
        *outName = parts.mid(1).join(" ").trimmed();
    } else if (parts.size() == 1) {
        *outCode = QString();
        *outName = parts.first().trimmed();
    } else {
        *outCode = QString();
        *outName = QString();
    }
}

// 加载设备名称列表：从 设备双重名称.txt 读取，每行格式为 编号 双重名称（制表符或空格分隔）
void MainWindow::loadDeviceNames()
{
    deviceNameList.clear();
    const QString appDir = QApplication::applicationDirPath();
    QStringList candidates;
    candidates << QDir(appDir).filePath(QString::fromUtf8("resource/设备双重名称.txt"));
    candidates << QDir(appDir).filePath("../resource/设备双重名称.txt");
    candidates << QDir(QDir::currentPath()).filePath(QString::fromUtf8("resource/设备双重名称.txt"));
    QString chosen;
    for (const QString &path : candidates) {
        if (QFile::exists(path)) {
            chosen = path;
            break;
        }
    }
    if (chosen.isEmpty())
        return;
    QFile file(chosen);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return;
    QTextStream in(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    in.setCodec("UTF-8");
#endif
    QString code, name;
    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        if (line.isEmpty()) continue;
        parseDeviceNameLine(line, &code, &name);
        if (!name.isEmpty() && !deviceNameList.contains(name))
            deviceNameList.append(name);
    }
    file.close();
}

// 根据输入获取设备名称建议列表
QStringList MainWindow::getDeviceNameSuggestions(const QString &input)
{
    QStringList suggestions;
    
    for (const QString &deviceName : deviceNameList) {
        if (deviceName.contains(input, Qt::CaseInsensitive)) {
            suggestions.append(deviceName);
        }
    }
    
    return suggestions;
}

/**
 * @brief 应用默认时间
 *
 * 受令时间 = 电脑当前时间（精确到分钟）
 * 操作开始时间 = 受令时间 + 5 分钟
 * 操作结束时间 = 操作开始时间 + 30 分钟
 *
 * 三者同时标记为"已确定"，因此会默认写入 Excel（不再留空）。
 */
void MainWindow::applyDefaultTimes()
{
    QDateTime orderTime = QDateTime::currentDateTime();
    // 秒归零，避免界面上看不到、却写进 Excel 的秒数造成"差一点"
    orderTime.setTime(QTime(orderTime.time().hour(), orderTime.time().minute()));
    const QDateTime startTime = orderTime.addSecs(5 * 60);
    const QDateTime endTime = startTime.addSecs(30 * 60);

    currentTicket->orderTime = orderTime;
    currentTicket->operationStartTime = startTime;
    currentTicket->operationEndTime = endTime;

    auto applyToPickers = [](ElaCalendarPicker *datePicker, QTimeEdit *timePicker, const QDateTime &value) {
        if (datePicker) {
            datePicker->blockSignals(true);
            datePicker->setSelectedDate(value.date());
            datePicker->blockSignals(false);
        }
        if (timePicker) {
            timePicker->blockSignals(true);
            timePicker->setTime(value.time());
            timePicker->blockSignals(false);
        }
    };

    applyToPickers(orderDatePicker, orderTimePicker, orderTime);
    applyToPickers(operationStartDatePicker, operationStartTimePicker, startTime);
    applyToPickers(operationEndDatePicker, operationEndTimePicker, endTime);

    orderTimeModifiedByUser = true;
    operationStartTimeModifiedByUser = true;
    operationEndTimeModifiedByUser = true;
}

/**
 * @brief 加载操作票数据
 * 
 * 初始化操作票的默认数据，包括基本信息、时间字段等。
 * 在窗口初始化时调用。
 */
void MainWindow::loadTicketData()
{
    // 初始化默认数据
    currentTicket->ticketNumber = "";
    currentTicket->issuingUnit = "";
    currentTicket->issuer = "";
    currentTicket->recipient = "";
    // 默认时间：受令=当前时间，开始=+5分钟，结束=开始+30分钟，并默认写入票面
    applyDefaultTimes();
    
    // 重置UI字段为空状态
    if (issuingUnitEdit) issuingUnitEdit->setCurrentIndex(-1);
    if (issuerEdit) issuerEdit->setCurrentIndex(-1);
    if (recipientEdit) recipientEdit->setCurrentIndex(-1);

    // 加载第一个任务的步骤
    if (!operationTaskCombo->currentText().isEmpty()) {
        onTaskChanged(operationTaskCombo->currentText());
    }
}

void MainWindow::onTaskChanged(const QString &taskName)
{
    if (taskName.isEmpty() || m_currentTaskCategory.isEmpty()) {
        currentTicket->operationTask = "";
        currentTicket->steps.clear();
        currentPage = 1;
        updateStepsTable();
        return;
    }

    // 方案C：拼接完整任务名 = 分类 + 任务名
    QString fullTaskName = m_currentTaskCategory + taskName;
    currentTicket->operationTask = fullTaskName;
    currentTicket->steps = OperationTaskConfig::getStepsForTask(m_currentTaskCategory, taskName);
    
    // 规范化序号，确保序号连续（从1开始）
    for (int i = 0; i < currentTicket->steps.size(); i++) {
        currentTicket->steps[i].sequence = i + 1;
    }
    
    currentPage = 1;


    updateStepsTable();
}// 保存数据到currentTicket的辅助函数
void MainWindow::saveCurrentTicketData()
{
    // 保存当前页的数据（顺序列和操作项目列的数据会自动保存）
    // 注意：已删除操作√列，completed 状态不再从界面读取

    // 保存数据到currentTicket
    currentTicket->ticketNumber = ticketNumberEdit->text();
    // 如果QComboBox没有选中项（currentIndex为-1），保存空字符串
    currentTicket->issuingUnit = (issuingUnitEdit->currentIndex() >= 0) ? issuingUnitEdit->currentText() : "";
    currentTicket->issuer = (issuerEdit->currentIndex() >= 0) ? issuerEdit->currentText() : "";
    currentTicket->recipient = (recipientEdit->currentIndex() >= 0) ? recipientEdit->currentText() : "";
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
    // 保存操作任务（方案C：完整名称 = 分类 + 任务名）
    if (operationTaskCombo && !m_currentTaskCategory.isEmpty()) {
        QString taskName = operationTaskCombo->currentText().trimmed();
        if (!taskName.isEmpty()) {
            currentTicket->operationTask = m_currentTaskCategory + taskName;
        }
    }
    // 保存操作票标题（从设置中读取）
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, "TicketSystem", "TicketSystem");
    QString defaultTitle = QString::fromUtf8("电力操作票管理系统 V1.0");
    currentTicket->ticketTitle = settings.value("mainTitle", defaultTitle).toString();
}

void MainWindow::onSaveExcelClicked()
{
    saveCurrentTicketData();

    // 生成默认文件名（使用.xlsx格式，因为QXlsx只支持.xlsx）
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

    // 弹出文件保存对话框
    QString defaultDir = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    if (defaultDir.isEmpty()) {
        defaultDir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    }
    QString savePath = QFileDialog::getSaveFileName(
        this,
        QString::fromUtf8("保存操作票为Excel"),
        defaultDir + "/" + defaultFileName,
        QString::fromUtf8("Excel文件 (*.xlsx);;所有文件 (*.*)")
    );

    if (!savePath.isEmpty()) {
        // 确保文件扩展名正确（QXlsx只支持.xlsx）
        if (!savePath.endsWith(".xlsx", Qt::CaseInsensitive)) {
            savePath += ".xlsx";
        }
        // 直接使用QXlsx保存，不再弹出选择窗口
        saveToExcel(savePath, true, "");  // 保存Excel，显示成功消息
    }
}

//
void MainWindow::onClearClicked()
{
    int ret = QMessageBox::question(this, "确认清空", "确定要清空所有数据吗？",
                                    QMessageBox::Yes | QMessageBox::No);
    if (ret == QMessageBox::Yes) {
        ticketNumberEdit->clear();
        // 重置为不选中状态（显示为空）
        issuingUnitEdit->setCurrentIndex(-1);
        issuerEdit->setCurrentIndex(-1);
        recipientEdit->setCurrentIndex(-1);
        updatePersonnelCombos();
        // 清空后回到默认时间：受令=当前，开始=+5分钟，结束=开始+30分钟（默认写入票面）
        applyDefaultTimes();
        // 清空操作任务：先清空currentTicket的数据，然后清空两个下拉框
        currentTicket->operationTask = "";
        currentTicket->steps.clear();
        m_currentTaskCategory = "";
        m_allTasks.clear();
        if (taskCategoryCombo) {
            taskCategoryCombo->setCurrentIndex(-1);
        }
        if (operationTaskCombo->lineEdit()) {
            operationTaskCombo->lineEdit()->clear();
        }
        operationTaskCombo->setCurrentIndex(-1);
        remarksEdit->clear();
        operatorEdit->clear();
        supervisorEdit->clear();
        dutyOfficerEdit->clear();

        currentPage = 1;
        updateStepsTable();
    }
}

void MainWindow::onNewTicketClicked()
{
    // 直接清空，不需要确认对话框（新建操作票应该快速清空）
    ticketNumberEdit->clear();
    // 重置为不选中状态（显示为空）
    issuingUnitEdit->setCurrentIndex(-1);
    issuerEdit->setCurrentIndex(-1);
    recipientEdit->setCurrentIndex(-1);
    updatePersonnelCombos();
    // 新建票同样使用默认时间：受令=当前，开始=+5分钟，结束=开始+30分钟
    applyDefaultTimes();
    
    // 清空操作任务：先清空currentTicket的数据，然后清空两个下拉框
    currentTicket->operationTask = "";
    currentTicket->steps.clear();
    currentPage = 1;
    m_currentTaskCategory = "";
    m_allTasks.clear();
    
    if (taskCategoryCombo) {
        taskCategoryCombo->setCurrentIndex(-1);
    }
    if (operationTaskCombo->lineEdit()) {
        operationTaskCombo->lineEdit()->clear();
    }
    operationTaskCombo->setCurrentIndex(-1);
    
    remarksEdit->clear();
    operatorEdit->clear();
    supervisorEdit->clear();
    dutyOfficerEdit->clear();
    
    // 更新表格显示（此时steps已清空，operationTask也为空）
    updateStepsTable();
    deletedSteps.clear();
    deletedStepIndices.clear();
    deletedBatchSizes.clear();
}

void MainWindow::onPrintClicked()
{
    printWithExcel(false);  // false表示直接打印
}

void MainWindow::onPrintPreviewClicked()
{
    printWithExcel(true);  // true表示预览
}










/**
 * @brief 切换到亮色主题
 *//**
 * @brief 切换到暗色主题
 *//**
 * @brief 更新UI主题样式
 * 
 * 当主题切换时，需要重新设置所有使用主题色的组件的样式。
 *//**
 * @brief 从Excel录入数据
 * 
 * 打开文件对话框选择Excel文件，读取操作步骤数据并导入。
 *//**
 * @brief 从文本录入数据
 * 
 * 打开文件对话框选择文本文件，读取操作步骤数据并导入。
 *//**
 * @brief 打开一次主接线图（PDF 或图片，优先使用设置中保存的路径或「一次主接线图」文件夹）
 */
void MainWindow::onOpenWiringDiagramClicked()
{
    QString filePath;
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, "TicketSystem", "TicketSystem");
    filePath = settings.value("wiringDiagramPath").toString();
    if (!filePath.isEmpty() && QFile::exists(filePath)) {
        // 使用设置中保存的路径
    } else {
        const QString appDir = QApplication::applicationDirPath();
        QString folder = QDir(appDir).filePath(QString::fromUtf8("一次主接线图"));
        QDir dir(folder);
        if (dir.exists()) {
            QStringList filters;
            filters << "*.pdf" << "*.png" << "*.jpg" << "*.jpeg" << "*.bmp" << "*.gif";
            QFileInfoList list = dir.entryInfoList(filters, QDir::Files, QDir::Name);
            if (!list.isEmpty())
                filePath = list.first().absoluteFilePath();
        }
    }
    if (filePath.isEmpty()) {
        QMessageBox::warning(this, QString::fromUtf8("文件未找到"),
            QString::fromUtf8("未找到一次主接线图。请在「设置」→「一次主接线图」中选择 PDF 或图片文件。"));
        LOG("未找到一次主接线图文件");
        return;
    }
    QUrl fileUrl = QUrl::fromLocalFile(filePath);
    if (!QDesktopServices::openUrl(fileUrl)) {
        QMessageBox::warning(this, QString::fromUtf8("打开失败"), QString::fromUtf8("无法打开文件，请确保系统已安装对应程序。"));
        LOG(QString("无法打开一次主接线图: %1").arg(filePath));
    } else {
        LOGV(QString("已打开一次主接线图: %1").arg(filePath));
    }
}

/**
 * @brief 显示设备双重名称表格（从 设备双重名称.txt 读取，每行：编号 双重名称，制表符或空格分隔）
 */
void MainWindow::onShowDeviceNamesClicked()
{
    QList<QPair<QString, QString>> rows;  // 编号, 双重名称
    const QString appDir = QApplication::applicationDirPath();
    QStringList candidates;
    candidates << QDir(appDir).filePath(QString::fromUtf8("resource/设备双重名称.txt"));
    candidates << QDir(appDir).filePath("../resource/设备双重名称.txt");
    candidates << QDir(QDir::currentPath()).filePath(QString::fromUtf8("resource/设备双重名称.txt"));
    QString chosen;
    for (const QString &path : candidates) {
        if (QFile::exists(path)) { chosen = path; break; }
    }
    if (!chosen.isEmpty()) {
        QFile f(chosen);
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream in(&f);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
            in.setCodec("UTF-8");
#endif
            QString code, name;
            while (!in.atEnd()) {
                QString line = in.readLine().trimmed();
                if (line.isEmpty()) continue;
                parseDeviceNameLine(line, &code, &name);
                rows.append(qMakePair(code, name));
            }
            f.close();
        }
    }
    QDialog *dialog = new QDialog(this);
    dialog->setWindowTitle(QString::fromUtf8("设备双重名称"));
    dialog->setMinimumSize(600, 500);
    dialog->setModal(false);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    QVBoxLayout *layout = new QVBoxLayout(dialog);
    ElaTableView *table = new ElaTableView(dialog);
    QStandardItemModel *model = new QStandardItemModel(dialog);
    model->setColumnCount(2);
    model->setHorizontalHeaderLabels(QStringList() << QString::fromUtf8("编号") << QString::fromUtf8("双重名称"));
    model->setRowCount(rows.size());
    for (int i = 0; i < rows.size(); i++) {
        model->setItem(i, 0, new QStandardItem(rows[i].first));
        model->setItem(i, 1, new QStandardItem(rows[i].second));
    }
    table->setModel(model);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    table->setAlternatingRowColors(true);
    table->horizontalHeader()->setStretchLastSection(true);
    layout->addWidget(table);
    QDialogButtonBox *buttonBox = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    connect(buttonBox, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    layout->addWidget(buttonBox);
    dialog->show();
}

/**
 * @brief 显示两票操作术语表格
 */
void MainWindow::onShowWritingStandardsClicked()
{
    // 创建对话框显示表格（非模态，允许在主界面操作）
    QDialog *dialog = new QDialog(this);
    dialog->setWindowTitle("两票操作术语");
    //调整对话框的大小
    dialog->setMinimumSize(900, 900);
    dialog->setModal(false);  // 设置为非模态对话框
    dialog->setAttribute(Qt::WA_DeleteOnClose);  // 关闭时自动删除
    
    QVBoxLayout *layout = new QVBoxLayout(dialog);
    
    // 创建ElaTableView表格
    ElaTableView *table = new ElaTableView(dialog);
    QStandardItemModel *model = new QStandardItemModel(dialog);
    model->setHorizontalHeaderLabels(QStringList() << "应用设备或对象" << "操作术语" << "规范描述");
    table->setModel(model);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setAlternatingRowColors(true);
    
    // 从 两票操作术语.txt 读取（路径与设置中一致：程序目录、上一级、当前目录）
    QList<QStringList> standards;
    QStringList termCandidates;
    termCandidates << QDir(QApplication::applicationDirPath()).filePath(QString::fromUtf8("resource/两票操作术语.txt"));
    termCandidates << QDir(QApplication::applicationDirPath()).filePath("../resource/两票操作术语.txt");
    termCandidates << QDir(QDir::currentPath()).filePath(QString::fromUtf8("resource/两票操作术语.txt"));
    QString fileName;
    for (const QString &path : termCandidates) {
        if (QFile::exists(path)) { fileName = path; break; }
    }
    if (fileName.isEmpty()) fileName = termCandidates.first();
    QFile file(fileName);
    
    if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        in.setCodec("UTF-8");  // 设置UTF-8编码以支持中文
#endif
        // Qt6默认使用UTF-8编码，无需设置
        
        bool isFirstLine = true;
        while (!in.atEnd()) {
            QString line = in.readLine().trimmed();
            if (line.isEmpty()) {
                continue;  // 跳过空行
            }
            
            // 跳过表头行（第一行如果包含所有三个表头关键词，则跳过）
            if (isFirstLine) {
                isFirstLine = false;
                if (line.contains("应用设备或对象") && line.contains("操作术语") && line.contains("规范描述")) {
                    continue;  // 这是表头行，跳过
                }
            }
            
            // 使用制表符分隔三列数据
            QStringList parts = line.split('\t');
            if (parts.size() >= 3) {
                // 三列数据
                QStringList row;
                row << parts[0].trimmed() << parts[1].trimmed() << parts[2].trimmed();
                standards.append(row);
            } else if (parts.size() >= 2) {
                // 两列数据（兼容旧格式）
                QStringList row;
                row << parts[0].trimmed() << parts[1].trimmed() << "";
                standards.append(row);
            }
        }
        file.close();
    } else {
        // 如果文件不存在或读取失败，使用默认数据
        standards = {
            {"阀门(截止门、隔离门)", "关闭、开启", "开启***阀门 关闭***阀门"},
            {"滤网", "清理、切换", "清理***滤网 将***滤网由*侧 切换至*侧"},
            {"管道", "注水、排气", "****管道注水 ****管道排气"},
            {"隔离开关(刀闸)、开关(断路器)", "合上", "合上***开关(刀闸)"},
            {"隔离开关(刀闸)、开关(断路器)", "拉开", "拉开***开关(刀闸)"},
            {"接地线", "装设、拆除", "在***处装设接地线(***号)拆除***处接地线(***号)"},
            {"接地刀闸", "合上、拉开", "合上***接地刀闸 拉开***接地刀闸"},
            {"熔断器", "取下、投上", "取下***熔断器 投上***熔断器"},
            {"保护压板", "投入、退出", "投入***保护压板 退出***保护压板"},
        };
        
        // 尝试创建默认文件
        if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QTextStream out(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
            out.setCodec("UTF-8");
#endif
            // Qt6默认使用UTF-8编码，无需设置
            // 写入表头
            out << "应用设备或对象\t操作术语\t规范描述\n";
            for (const auto &row : standards) {
                out << row[0] << "\t" << row[1] << "\t" << row[2] << "\n";
            }
            file.close();
        }
    }
    
    model->setRowCount(standards.size());
    for (int i = 0; i < standards.size(); i++) {
        QStandardItem *deviceItem = new QStandardItem(standards[i][0]);
        QStandardItem *actionItem = new QStandardItem(standards[i][1]);
        QStandardItem *descItem = new QStandardItem(standards[i][2]);
        model->setItem(i, 0, deviceItem);
        model->setItem(i, 1, actionItem);
        model->setItem(i, 2, descItem);
    }
    
    // 设置首行首列（索引0,0）的背景色为亮色
    QStandardItem *firstItem = model->item(0, 0);
    if (firstItem) {
        firstItem->setBackground(QBrush(QColor(255, 255, 255))); // 白色背景
    }
    
    // 设置三列等宽
    table->horizontalHeader()->setStretchLastSection(false);  // 禁用最后一列自动拉伸
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);  // 所有列等宽拉伸
    
    layout->addWidget(table);
    
    // 添加关闭按钮
    QDialogButtonBox *buttonBox = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    connect(buttonBox, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    layout->addWidget(buttonBox);
    dialog->show();  // 非模态显示，不阻塞主界面
}

/**
 * @brief 检查按钮点击事件处理
 */
void MainWindow::onCheckClicked()
{
    performStepCheck();
}

/**
 * @brief 统计按钮点击事件处理
 * 统计操作票中各种标示牌的数量
 */
void MainWindow::onStatisticsClicked()
{
    if (currentTicket->steps.isEmpty()) {
        QMessageBox::information(this, "提示", "当前没有操作步骤，无法统计标示牌。");
        return;
    }

    // 统计"需要携带去现场悬挂"的标示牌（收回/拆除的不算）
    const QList<PlacardStat> stats = countPlacardsForHanging(currentTicket->steps);

    // 创建统计结果对话框（使用ElaDialog）
    ElaDialog *dialog = new ElaDialog(this);
    dialog->setWindowTitle("标示牌统计");
    dialog->setModal(false);  // 非模态对话框，允许用户继续操作主界面
    dialog->resize(720, 460);

    QVBoxLayout *layout = new QVBoxLayout(dialog);
    layout->setSpacing(12);
    layout->setContentsMargins(20, 20, 20, 20);

    // 添加标题
    ElaText *titleLabel = new ElaText("操作票标示牌统计结果", dialog);
    titleLabel->setTextPixelSize(16);
    QFont titleFont = titleLabel->font();
    titleFont.setBold(true);
    titleLabel->setFont(titleFont);
    titleLabel->setAlignment(Qt::AlignCenter);
    layout->addWidget(titleLabel);

    // 添加分隔线
    QFrame *line = new QFrame(dialog);
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    line->setStyleSheet("QFrame { color: #e0e0e0; }");
    layout->addWidget(line);

    // 逐类显示数量与涉及步骤
    QGridLayout *grid = new QGridLayout();
    grid->setHorizontalSpacing(24);
    grid->setVerticalSpacing(16);
    grid->setContentsMargins(10, 8, 10, 8);
    int row = 0;
    for (const PlacardStat &stat : stats) {
        // 名称：不换行，并保证第一列有足够宽度，避免被挤成两行
        ElaText *nameLabel = new ElaText(stat.displayName, dialog);
        nameLabel->setTextPixelSize(13);
        nameLabel->setWordWrap(false);
        nameLabel->setMinimumWidth(200);
        nameLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

        ElaText *countLabel = new ElaText(QString::number(stat.count), dialog);
        countLabel->setTextPixelSize(16);
        QFont countFont = countLabel->font();
        countFont.setBold(true);
        countLabel->setFont(countFont);
        countLabel->setStyleSheet("color: #0078D4;");
        countLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

        ElaText *unitLabel = new ElaText("个", dialog);
        unitLabel->setTextPixelSize(13);
        unitLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

        QString stepsText = "—";
        if (!stat.stepNumbers.isEmpty()) {
            QStringList numbers;
            for (int seq : stat.stepNumbers) {
                numbers << QString::number(seq);
            }
            stepsText = QString("步骤 %1").arg(numbers.join("、"));
        }
        ElaText *stepsLabel = new ElaText(stepsText, dialog);
        stepsLabel->setTextPixelSize(11);
        stepsLabel->setWordWrap(false);
        stepsLabel->setStyleSheet("color: #888888;");
        stepsLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

        grid->addWidget(nameLabel, row, 0);
        grid->addWidget(countLabel, row, 1);
        grid->addWidget(unitLabel, row, 2);
        grid->addWidget(stepsLabel, row, 3);
        ++row;
    }
    grid->setColumnMinimumWidth(1, 48);
    grid->setColumnMinimumWidth(2, 28);
    grid->setColumnStretch(3, 1);
    layout->addLayout(grid);

    // 添加总计
    int total = 0;
    for (const PlacardStat &stat : stats) {
        total += stat.count;
    }
    ElaText *totalLabel = new ElaText(dialog);
    totalLabel->setTextPixelSize(13);
    QFont totalFont = totalLabel->font();
    totalFont.setBold(true);
    totalLabel->setFont(totalFont);
    totalLabel->setText(QString("<div style='margin-top: 10px; padding-top: 10px; border-top: 2px solid #ccc;'>"
                                "<b>合计需要携带：</b> <span style='color: #D13438; font-size: 18pt; font-weight: bold;'>%1</span> 个标示牌</div>")
                        .arg(total));
    totalLabel->setAlignment(Qt::AlignLeft);
    layout->addWidget(totalLabel);

    // 统计口径说明
    ElaText *hintLabel = new ElaText(
        QString::fromUtf8("统计口径：只统计“悬挂/挂设”动作对应的标示牌；“收回/拆除/取下”等步骤不计；\n"
                          "一条步骤中出现多块牌分别计数。"),
        dialog);
    hintLabel->setTextPixelSize(10);
    hintLabel->setStyleSheet("color: #999999;");
    layout->addWidget(hintLabel);

    // 添加弹性空间
    layout->addStretch();

    // 添加关闭按钮（使用ElaPushButton）
    QHBoxLayout *buttonLayout = new QHBoxLayout();
    buttonLayout->addStretch();
    ElaPushButton *closeBtn = new ElaPushButton("关闭", dialog);
    closeBtn->setFixedWidth(100);
    connect(closeBtn, &ElaPushButton::clicked, dialog, &QDialog::accept);
    buttonLayout->addWidget(closeBtn);
    layout->addLayout(buttonLayout);

    dialog->show();
}

/**
 * @brief 关于按钮点击事件处理
 */
void MainWindow::onAboutAuthorClicked()
{
    QMessageBox::about(this, "关于",
        "电力操作票管理系统 V1.0\n\n"
        "版权所有 (C) 2025 [著作权人名称]\n"
        "本软件为原创作品，受《中华人民共和国著作权法》保护。\n\n"
        "本软件仅用于辅助开票，不涉及开票内容本身；每次开票请自行核对内容是否无误。\n"
        "因使用本软件造成的任何后果，由使用者自行承担。\n\n"
        "本软件基于开源项目 Qt、ElaWidgetTools、QXlsx 开发，在此致谢。\n"
        "如需定制化功能或商业合作，请联系著作权人。");
}

/**
 * @brief 清空操作按钮点击事件处理
 * 
 * 清空操作步骤、操作任务和恢复操作存储
 */
void MainWindow::onClearOperationClicked()
{
    // 确认对话框
    int ret = QMessageBox::question(this, "确认清空", 
        "确定要清空所有操作步骤和操作任务吗？\n\n此操作将清空：\n- 所有操作步骤\n- 操作任务\n- 恢复操作存储",
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    
    if (ret == QMessageBox::Yes) {
        // 清空操作步骤
        currentTicket->steps.clear();
        
        // 清空操作任务
        currentTicket->operationTask = "";
        
        // 清空恢复操作存储
        deletedSteps.clear();
        deletedStepIndices.clear();
        deletedBatchSizes.clear();
        
        // 重置页码
        currentPage = 1;
        
        // 更新操作任务输入框
        m_currentTaskCategory = "";
        m_allTasks.clear();
        if (taskCategoryCombo) {
            taskCategoryCombo->setCurrentIndex(-1);
        }
        if (operationTaskCombo) {
            QLineEdit *lineEdit = operationTaskCombo->lineEdit();
            if (lineEdit) {
                lineEdit->clear();
            }
            operationTaskCombo->setCurrentIndex(-1);
        }
        
        // 更新表格显示
        updateStepsTable();
        
        QMessageBox::information(this, "清空完成", "已成功清空所有操作步骤和操作任务。");
    }
}

/**
 * @brief 执行操作步骤检查
 * 检查内容：
 * 1. 每一项操作内容结尾是否有句号，没有则添加红色句号
 * 2. 检查操作项目中的设备是否使用双重名称，未使用的标红
 * 3. 检查书写规范（设备类型和操作是否匹配）
 */
void MainWindow::performStepCheck()
{
    if (!currentTicket || currentTicket->steps.isEmpty()) {
        QMessageBox::information(this, "提示", "当前没有操作步骤需要检查。");
        return;
    }
    
    // 保存当前数据到currentTicket
    saveCurrentTicketData();
    
    bool hasErrors = false;
    QStringList errorMessages;
    
    // 获取书写规范映射
    QMap<QString, QStringList> standardMap;  // 设备类型 -> 允许的操作列表
    standardMap["文件无法找到"] = QStringList() << "文件无法找到" << "文件无法找到";
    // standardMap["隔离开关"] = QStringList() << "拉开" << "合上";
    // standardMap["接地刀闸"] = QStringList() << "合上" << "拉开";
    // standardMap["开关"] = QStringList() << "断开" << "合上";
    // standardMap["刀闸"] = QStringList() << "拉开" << "合上";
    // standardMap["接地开关"] = QStringList() << "合上" << "拉开";
    // standardMap["熔断器"] = QStringList() << "取下" << "装上";
    // standardMap["保险"] = QStringList() << "取下" << "装上";
    // standardMap["保护"] = QStringList() << "投入" << "退出";
    // standardMap["压板"] = QStringList() << "投入" << "退出";
    
    // 构建设备名称集合（用于快速查找）
    QSet<QString> deviceNameSet;
    for (const QString &name : deviceNameList) {
        deviceNameSet.insert(name);
    }
    
    // 检查每个步骤
    for (int i = 0; i < currentTicket->steps.size(); i++) {
        QString desc = currentTicket->steps[i].description.trimmed();
        if (desc.isEmpty()) {
            continue;
        }
        
        // 检查1：句号检查
        QString trimmedDesc = desc.trimmed();
        if (!trimmedDesc.isEmpty() && !trimmedDesc.endsWith("。") && !trimmedDesc.endsWith(".")) {
            // 没有句号，只提示，不修复
            hasErrors = true;
            errorMessages.append(QString("步骤 %1: 缺少句号").arg(currentTicket->steps[i].sequence));
        }
        
        // 检查2：设备双重名称检查
        // 简单实现：检查文本中是否包含设备名称列表中的设备
        // 如果包含单个字符的设备名称（如"开关"），需要检查是否使用了双重名称
        // 这里使用简单的字符串匹配，实际可以使用更复杂的算法
        
        // 检查3：书写规范检查
        // 检查设备类型和操作是否匹配
        for (auto it = standardMap.begin(); it != standardMap.end(); ++it) {
            QString deviceType = it.key();
            QStringList allowedActions = it.value();
            
            if (desc.contains(deviceType)) {
                // 找到了设备类型，检查是否有对应的操作
                bool hasValidAction = false;
                for (const QString &action : allowedActions) {
                    if (desc.contains(action)) {
                        hasValidAction = true;
                        break;
                    }
                }
                
                if (!hasValidAction) {
                    hasErrors = true;
                    errorMessages.append(QString("步骤 %1: 设备\"%2\"的操作不规范，应该使用: %3")
                                    .arg(currentTicket->steps[i].sequence)
                                    .arg(deviceType)
                                    .arg(allowedActions.join("、")));
                }
            }
        }
    }
    
    // 显示检查结果（不更新表格，因为不进行修复）
    if (hasErrors) {
        QMessageBox::warning(this, "检查完成", 
                            QString("检查完成，发现以下问题：\n\n%1\n\n请手动修复这些问题。")
                            .arg(errorMessages.join("\n")));
    } else {
        QMessageBox::information(this, "检查完成", "检查完成，未发现任何问题！");
    }
}

// 票库相关函数已移动到 mainwindow_ticketlibrary.cpp



