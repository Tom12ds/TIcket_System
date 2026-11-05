/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTableWidget>
#include <QDateTimeEdit>
#include <QTimeEdit>
#include <QWidget>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include "operationticket/operationticket.h"

// 设备类型枚举
enum EquipmentType {
    EquipType_None = 0,
    EquipType_HydroGenerator,    // 水轮发电机
    EquipType_WindGenerator,     // 风力发电机
    EquipType_Transformer,       // 变压器
    EquipType_Governor,          // 调速器
    EquipType_Brake,             // 刹车设备
    EquipType_CircuitBreaker,    // 断路器
    EquipType_DisconnectSwitch,  // 隔离开关
    EquipType_GroundSwitch,      // 接地刀
    EquipType_VoltageTransformer, // 电压互感器PT
    EquipType_CurrentTransformer, // 电流互感器CT
    EquipType_Valve,             // 阀门
    EquipType_WaterPump,         // 水泵
    EquipType_Motor,             // 电动机
    EquipType_Fuse,              // 熔断器
    EquipType_LightningArrester, // 避雷器
    EquipType_Capacitor,         // 电容器
    EquipType_Busbar,            // 母线
    EquipType_LocalCabinet       // 机旁柜
};

#include "equi/equipmentroom.h"

// ElaWidgetTools组件
#include "ElaPushButton.h"
#include "ElaLineEdit.h"
#include "ElaComboBox.h"
#include "ElaText.h"
#include "ElaPlainTextEdit.h"
#include "ElaScrollArea.h"
#include "ElaCalendarPicker.h"
#include "ElaToolButton.h"
#include "ElaMenu.h"
#include "ElaTableView.h"
#include "ElaDialog.h"
#include "ElaCheckBox.h"
#include "personnel/personnelmanager.h"
#include "settings/settingsmanager.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class QAxObject;       // 前向声明（用于Excel操作）

/**
 * @brief 查找资源文件（如 "resource/受令人.txt"）
 * 依次在程序目录、当前工作目录及其上级目录中查找，
 * 以便直接双击 build/ 或 release/ 下的 exe 时也能找到源码目录中的资源。
 * @param relativePath 相对路径，如 "resource/受令人.txt"
 * @return 文件绝对路径；都不存在时返回程序目录下的约定路径
 */
QString findResourceFilePath(const QString &relativePath);

/**
 * @brief 获取票库根目录（票库位于项目源码目录下，含 历史票/ 与 典型票/）
 */
QString getTicketLibraryPath();

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();
    
    PersonnelManager* getPersonnelManager() const { return m_personnelManager; }
    SettingsManager* getSettingsManager() const { return m_settingsManager; }
    
    // 公共方法：翻到下一页并在第一行开始编辑（供委托类调用）
    bool navigateToNextPageAndEditFirstRow(QTableWidget *table);

private slots:
    void onTaskChanged(const QString &taskName);
    void onPrintClicked();      // 直接打印
    void onPrintPreviewClicked();  // 打印预览
    void onSaveExcelClicked();  // 保存为Excel
    void onSaveToTicketLibraryClicked();  // 保存到票库（历史票/典型票，历史票可选值）
    void onClearClicked();
    void updateStepsTable();
    void onAddStepClicked();
    void onAddStepSingleClicked();  // 单行插入
    void onAddStepMultiClicked();   // 多行插入
    void onReplaceStepClicked();  // 替换操作按钮
    void onRestoreStepClicked();//恢复操作按钮
    void onDeleteStepClicked();//删除操作按钮
    void onNewTicketClicked();  // 新建操作票
    void onPrevPageClicked();  // 上一页（通用函数）
    void onNextPageClicked();  // 下一页（通用函数）
    void onThemeLightClicked();  // 切换到亮色主题
    void onThemeDarkClicked();   // 切换到暗色主题
    void onImportFromExcelClicked();  // 从Excel录入
    void onImportFromTextClicked();   // 从文本录入
    void onOpenWiringDiagramClicked();  // 打开一次主接线图PDF
    void onShowDeviceNamesClicked();    // 显示设备双重名称表格
    void onShowWritingStandardsClicked(); // 显示两票操作术语表格
    void onCheckClicked();              // 检查操作步骤
    void onStatisticsClicked();         // 统计标示牌数量
    void onAboutAuthorClicked();        // 有关作者
    void onClearOperationClicked();     // 清空操作
    void onTicketLibraryHistoryClicked();  // 票库-历史票
    void onTicketLibraryStandardClicked(); // 票库-标准票
    void onSettingsClicked();              // 设置（标题、发令单位/发令人/受令人）
    void onEquipmentRoomClicked();         // 电厂设备室

protected:
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    void setupUI();
    // void applyAnimeStyle();  // 不再使用QSS样式表，改用ElaWidgetTools主题系统
    void loadTicketData();
    void applyDefaultTimes();  // 受令时间=当前时间，操作开始=+5分钟，操作结束=开始+30分钟（默认写入票面）
    void saveStepsToFile();
    void saveCurrentTicketData();  // 保存当前票面数据到currentTicket
    void saveToExcel(const QString &filePath, bool showMessage = true, const QString &excelType = "");  // 保存到Excel文件，showMessage控制是否显示成功消息，excelType指定使用"WPS"或"Microsoft"（空字符串表示自动检测）
#ifdef QXLSX_LIBRARY
    void saveToExcelWithQXlsx(const QString &filePath, bool showMessage, const QString &excelType);  // 使用QXlsx库保存Excel
#endif
#ifdef Q_OS_WIN
    void saveToExcelWithCOM(const QString &filePath, bool showMessage, const QString &excelType);  // 使用COM接口保存Excel（Windows only）
#endif
    void setupOperationTaskComboStyle();  // 设置操作任务下拉框样式
    void setupAllComboBoxViewStyles();  // 设置所有下拉框的下拉视图样式，确保文字可见
    void filterOperationTasksSimple(const QString &filterText, const QStringList &allTasks);  // 简化的过滤操作任务列表（不使用定时器）
    void onTaskCategoryChanged(const QString &category);  // 操作任务分类切换
    QString findExcelTemplatePath();  // 查找Excel模板文件路径
    void logTemplateLayout();         // 探测并记录Excel模板版式（只读，不修改写入逻辑）
    void loadPersonnelData();         // 加载值班人员名单
    void savePersonnelData();         // 保存值班人员名单到文件
    void updatePersonnelCombos();     // 根据值班选择更新发令/受令人
    void printWithExcel(bool usePreview);  // 统一的打印/预览函数，usePreview=true为预览，false为打印
    void loadDeviceNames();           // 加载设备名称列表
    QStringList getDeviceNameSuggestions(const QString &input);  // 根据输入获取设备名称建议
    QAxObject* getExcelRange(QAxObject *worksheet, const QString &rangeAddress);  // 辅助函数：获取Excel Range对象（支持多种方式）
    void updateUITheme();  // 更新UI主题样式
    void setupButtonHoverAnimations();  // 为按钮添加hover动画效果
    void performStepCheck();  // 执行操作步骤检查
    void initializeTicketLibraryFolders();  // 初始化票库文件夹结构
    void importTicketFromFile(const QString &filePath, bool preserveTaskName = false, bool asTemplate = false);  // 从文件导入票；asTemplate=true 时清空编号并套用默认时间
    void showTicketLibraryDialog(const QString &initialCategory);  // 票库浏览窗口（历史票/典型票）
    
    // 注意：ui指针保留但不使用，因为已删除UI文件，完全使用程序化UI
    Ui::MainWindow *ui;
    OperationTicket *currentTicket;
    int currentPage;
    int m_lastSavedPageCount = 1;  // 最近一次保存/生成 Excel 实际用到的页数（供打印设置打印区域）

    int dragStartRow;  // 拖拽开始的行索引
    
    // UI Components - 使用ElaWidgetTools组件
    ElaText *mainTitleLabel;   // 主界面大标题（可设置，持久化）
    ElaLineEdit *ticketNumberEdit;
    ElaComboBox *issuingUnitEdit;
    ElaComboBox *issuerEdit;
    // 日期时间组件：使用 ElaCalendarPicker + QTimeEdit 组合
    QWidget *orderTimeWidget;  // 容器：包含日期和时间选择器
    ElaCalendarPicker *orderDatePicker;
    QTimeEdit *orderTimePicker;
    
    QWidget *operationStartTimeWidget;
    ElaCalendarPicker *operationStartDatePicker;
    QTimeEdit *operationStartTimePicker;
    
    QWidget *operationEndTimeWidget;
    ElaCalendarPicker *operationEndDatePicker;
    QTimeEdit *operationEndTimePicker;
    ElaComboBox *recipientEdit;
    ElaComboBox *taskCategoryCombo;   // 操作任务分类下拉框（一级）
    ElaComboBox *operationTaskCombo;  // 操作任务下拉框（二级）
    PersonnelManager *m_personnelManager;
    SettingsManager *m_settingsManager;
    QStringList deviceNameList;  // 设备名称列表
    QString m_currentTaskCategory;  // 当前选中的操作任务分类
    QStringList m_allTasks;         // 当前分类下的任务列表（用于过滤）
    QTableWidget *stepsTable;
    ElaPlainTextEdit *remarksEdit;
    ElaLineEdit *operatorEdit;
    ElaLineEdit *supervisorEdit;
    ElaLineEdit *dutyOfficerEdit;
    ElaToolButton *newTicketBtn;      // 新建操作票按钮
    ElaToolButton *addStepBtn;
    ElaToolButton *replaceStepBtn;   // 替换操作按钮
    ElaToolButton *prevPageBtn;
    ElaToolButton *nextPageBtn;
    ElaToolButton *restoreStepBtn;//恢复操作按钮
    QList<OperationStep> deletedSteps; // 存储删除的操作步骤
    QList<int> deletedStepIndices; // 存储删除的操作步骤的索引
    QList<int> deletedBatchSizes;  // 每次删除操作包含的步数（用于多选删除后一次性恢复）
    int deletedStepIndex; // 存储删除的操作步骤的索引
    ElaToolButton *deleteStepBtn;//删除操作按钮
    ElaText *pageLabel;
    ElaToolButton *printBtn;
    ElaToolButton *saveExcelBtn;  // 保存为Excel按钮
    ElaToolButton *saveToTicketLibraryBtn;  // 保存到票库按钮
    ElaToolButton *clearBtn;
    QWidget *buttonPanelWidget; // 操作按钮容器
    QWidget *contentWidgetPtr;  // 保存内容区域的引用（不含按钮）
    ElaScrollArea *scrollAreaPtr; // 保存scrollArea的引用
    ElaToolButton *themeSwitchBtn;  // 主题切换下拉按钮
    ElaToolButton *dataImportBtn;   // 数据录入下拉按钮
    ElaToolButton *writingToolBtn;  // 书写工具下拉按钮
    ElaToolButton *statisticsBtn;    // 统计按钮
    ElaToolButton *aboutAuthorBtn;   // 有关作者按钮
    ElaToolButton *clearOperationBtn; // 清空操作按钮
    ElaToolButton *ticketLibraryBtn;  // 票库下拉按钮
    ElaToolButton *checkBtn;         // 检查按钮
    ElaToolButton *equipmentRoomBtn; // 电厂设备室按钮
    ElaToolButton *btnUndo;  // 撤销按钮
    ElaToolButton *btnRedo;  // 重做按钮
    
    void updateEquipmentRoomTheme();
    
    // 时间写入标志：默认时间（当前/+5分钟/+30分钟）与用户修改过的时间都会写入 Excel；
    // 只有"从 Excel/票库导入且源文件该时间为空"时才保持 false，避免凭空写入时间
    bool orderTimeModifiedByUser;           // 受令时间是否已确定
    bool operationStartTimeModifiedByUser;  // 操作开始时间是否已确定
    bool operationEndTimeModifiedByUser;    // 操作结束时间是否已确定
};

#endif // MAINWINDOW_H
