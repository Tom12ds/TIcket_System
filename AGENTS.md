# AGENTS.md - 电力操作票管理系统 (Ticket_System) 开发指引

## 1. 项目概述

本项目是一个基于 **Qt 5.15.2 (MinGW 8.1 64-bit)** 的电力操作票管理系统桌面应用，使用 C++17 标准开发。主要功能包括：操作票的创建、编辑、打印、导出Excel、票库管理（历史票/典型票），以及电厂设备室图形化管理。

### 技术栈

| 组件 | 说明 |
|------|------|
| Qt 5.15.2 | GUI框架，路径 `D:\qt\5.15.2\mingw81_64` |
| ElaWidgetTools | 现代化UI组件库（按钮、输入框、下拉框、日历等） |
| QXlsx | Excel文件读写库（.xlsx格式，不依赖COM） |
| Qt axcontainer | Windows COM接口（用于Excel打印/预览，WPS兼容） |
| printsupport | Qt打印支持模块 |
| C++17 | 项目编译标准 |

### 文件和工程结构

```
Ticket_System/
├── agents.md                          # 本文件
├── Ticket_System_zero/                # 主项目目录
│   ├── Ticket_System_zero.pro         # qmake 工程文件
│   ├── Ticket_System_zero.pro.user    # Qt Creator 用户配置
│   ├── Ticket_System_zero_resource.rc # Windows 资源文件
│   ├── CODE_CHANGES.md                # 代码改动记录
│   ├── 自动化工作流说明.md              # 自动化编译调试说明
│   ├── build_and_test.py              # 自动化编译测试脚本
│   ├── ElaWidgetTools.pri             # ElaWidgetTools 库引入
│   │
│   ├── main.cpp                       # 程序入口
│   ├── mainwindow.h                   # 主窗口头文件（UI组件声明、方法声明）
│   ├── mainwindow.cpp                 # 主窗口核心逻辑（构造、数据加载、事件处理）
│   ├── mainwindow_ui.cpp              # UI布局（setupUI、主题、设置对话框）
│   ├── mainwindow_steps.cpp           # 操作步骤管理（增删改查、分页、拖拽、恢复）
│   ├── mainwindow_excel.cpp           # Excel导入/导出、打印/预览
│   ├── mainwindow_ticketlibrary.cpp   # 票库管理（历史票/典型票）
│   ├── mainwindow_equipmentroom.cpp   # 电厂设备室对话框
│   │
│   ├── operationticket/               # 操作票数据模型模块
│   │   ├── operationticket.h          #   OperationStep结构体, OperationTicket类, OperationTaskConfig类
│   │   └── operationticket.cpp        #   分页逻辑、任务分类/步骤加载
│   │
│   ├── logger/                        # 日志模块
│   │   ├── logger.h                   #   Logger类, LogStream类, LOG/LOGV宏
│   │   └── logger.cpp                 #   日志文件初始化、UTF-8 BOM处理、互斥写入
│   │
│   ├── equi/                          # 设备室图形模块
│   │   ├── equipmentroom.h            #   图形项类（EquipmentBlockItem, TextLabelItem, PartitionLineItem, SegmentationLineItem, CategoryBoxItem, EquipmentGraphicsView, EquipmentRoomManager）
│   │   ├── equipmentroom.cpp          #   图形项绘制、交互实现、JSON持久化
│   │   ├── ui_equiequipmentroom.cpp   #   视图缩放、放置模式、鼠标事件
│   │   ├── equipmentinfodialog.h      #   设备信息编辑对话框
│   │   ├── equipmentinfodialog.cpp    #   设备信息编辑对话框实现
│   │   └── undocommand.h              #   撤销/重做命令系统（Command模式）
│   │
│   ├── ticket/                        # 票务管理模块
│   │   ├── ticketmanager.h            #   TicketManager（CRUD、JSON持久化、信号）
│   │   └── ticketmanager.cpp          #   票务数据管理实现
│   │
│   ├── personnel/                     # 人员管理模块
│   │   ├── personnelmanager.h         #   PersonnelManager（文件加载/保存、单位/人员查询）
│   │   └── personnelmanager.cpp       #   人员数据解析实现
│   │
│   ├── settings/                      # 设置管理模块
│   │   ├── settingsmanager.h          #   SettingsManager（主题、标题、默认单位）
│   │   └── settingsmanager.cpp        #   QSettings持久化实现
│   │
│   ├── tasks/                         # 操作任务步骤定义（按设备分类存放）
│   │   ├── README.txt                 #   任务目录说明
│   │   ├── 1号发电机组/               #   示例分类目录
│   │   ├── 2号发电机组/
│   │   ├── 主变压器/
│   │   └── 其他/
│   │
│   ├── resource/                      # 资源文件
│   │   ├── 空白操作票.xlsx            #   Excel模板文件
│   │   ├── 设备双重名称.txt           #   设备编号与双重名称对照
│   │   ├── 两票操作术语.txt           #   操作术语规范（制表符分隔三列）
│   │   ├── 受令人.txt                 #   值班人员名单
│   │   └── operation_terms.txt        #   操作术语备用文件
│   │
│   ├── 票库/                          # 票库存储目录
│   │   ├── 历史票/                    #   按值分类存放历史票Excel
│   │   └── 典型票/                    #   存放典型票Excel
│   │
│   ├── icon/                          # 图标文件
│   ├── image/                         # 图片文件
│   ├── build/                         # 构建输出目录
│   └── release/                       # 发布目录
│
├── ElaWidgetTools/                    # ElaWidgetTools 库源码
├── QXlsx-master/                      # QXlsx 库源码
└── .vscode/                           # VS Code 配置
```

---

## 2. 核心模块架构

### 2.1 入口：main.cpp
- 创建 `QApplication`，初始化 `Logger` 日志系统
- 创建 `MainWindow` 实例并显示
- 程序退出时调用 `Logger::cleanup()`

### 2.2 主窗口：MainWindow (mainwindow.h / mainwindow.cpp)

**职责**：整个应用的核心控制器，持有所有UI组件和管理器实例。

**分散实现**（按功能拆分到多个源文件，共用同一个 `MainWindow` 类）：

| 源文件 | 功能区域 | 关键方法 |
|--------|---------|---------|
| mainwindow.cpp | 构造/析构、核心逻辑 | 构造、析构、loadTicketData、onTaskChanged、saveCurrentTicketData、onClearClicked、onNewTicketClicked、filterOperationTasksSimple、onTaskCategoryChanged、loadPersonnelData、updatePersonnelCombos、loadDeviceNames、getDeviceNameSuggestions、onCheckClicked、onStatisticsClicked、onAboutAuthorClicked、onOpenWiringDiagramClicked、onShowDeviceNamesClicked、onShowWritingStandardsClicked、onClearOperationClicked、performStepCheck |
| mainwindow_ui.cpp | UI布局 | setupUI、setupAllComboBoxViewStyles、setupOperationTaskComboStyle、eventFilter、navigateToNextPageAndEditFirstRow、keyPressEvent、paintEvent、showEvent、resizeEvent、onThemeLightClicked、onThemeDarkClicked、onSettingsClicked、setupButtonHoverAnimations |
| mainwindow_steps.cpp | 操作步骤管理 | updateStepsTable、saveStepsToFile、onAddStepClicked/Single/Multi、onReplaceStepClicked、onRestoreStepClicked、onDeleteStepClicked、onPrevPageClicked、onNextPageClicked |
| mainwindow_excel.cpp | Excel交互 | printWithExcel、findExcelTemplatePath、getExcelRange、saveToExcel、saveToExcelWithQXlsx、saveToExcelWithCOM、onImportFromExcelClicked、onImportFromTextClicked |
| mainwindow_ticketlibrary.cpp | 票库管理 | getTicketLibraryPath、initializeTicketLibraryFolders、onSaveToTicketLibraryClicked、onTicketLibraryHistoryClicked、onTicketLibraryStandardClicked、importTicketFromFile |
| mainwindow_equipmentroom.cpp | 设备室 | onEquipmentRoomClicked、updateEquipmentRoomTheme |

**核心成员变量**：

- `OperationTicket *currentTicket` — 当前操作票数据
- `int currentPage` — 当前页码（每页14行）
- `QTableWidget *stepsTable` — 操作步骤表格（2列：顺序 + 操作项目）
- `PersonnelManager *m_personnelManager` — 人员管理器
- `SettingsManager *m_settingsManager` — 设置管理器
- `ElaComboBox *taskCategoryCombo` — 操作任务分类（一级下拉框）
- `ElaComboBox *operationTaskCombo` — 操作任务名称（二级下拉框，带搜索过滤）
- `QStringList deviceNameList` — 设备双重名称缓存
- 时间修改标志：`orderTimeModifiedByUser`、`operationStartTimeModifiedByUser`、`operationEndTimeModifiedByUser` — 控制是否将时间写入Excel

### 2.3 操作票数据模型：operationticket/

**OperationStep 结构体** — 单个操作步骤：
```cpp
struct OperationStep {
    int sequence;        // 序号（从1开始）
    QString description; // 操作项目描述
    bool rehearsed;      // 是否预演（预留字段）
    bool completed;      // 是否完成（预留字段）
};
```

**OperationTicket 类** — 操作票完整数据：
- 基本信息：票编号、发令单位、发令人、受令人、受令时间、操作开始/结束时间、操作任务、票标题
- 操作步骤列表 `QList<OperationStep> steps`
- 备注、签名（操作人、监护人、值班负责人）
- 分页方法：`getStepsForPage(page)` 每页14行，`getTotalPages()`

**OperationTaskConfig 静态类** — 任务配置读取：
- 从 `tasks/` 目录按分类（子目录）读取任务列表
- `getTaskCategories()` — 获取所有分类名（子目录名）
- `getTasksForCategory(category)` — 获取指定分类下的所有任务
- `getStepsForTask(category, taskName)` — 读取任务步骤文件（格式：`序号:描述`，每行一个步骤）
- `parseFullTaskName(fullName)` — 将"分类+任务名"拆分为分类和任务名
- `getTasksDirectory()` — 查找 `tasks/` 目录位置（从多个候选路径搜索）

### 2.4 票务管理器：ticket/TicketManager

**职责**：封装 `OperationTicket` 的数据操作，提供 CRUD 接口和信号通知。

- 所有 setter 方法都 emit `dataChanged()` / `stepsChanged()` / `pageChanged()` 信号
- `loadFromFile()` / `saveToFile()` 使用 **JSON 格式**持久化
- 每页 14 步（常量 `STEPS_PER_PAGE = 14`）
- 步骤操作自动维护当前页码合法性

### 2.5 人员管理器：personnel/PersonnelManager

**职责**：从 `resource/受令人.txt` 加载值班人员名单。

- 文件格式支持：`发令单位:值:人员1,人员2` 或 `值:人员1,人员2` 或 `值=人员1,人员2`
- 分隔符支持：逗号、顿号、空格
- 数据结构：`QMap<QString, QStringList>`（单位 -> 人员列表），保持插入顺序 `m_keyOrder`
- `getIssuingUnits()` — 获取所有发令单位
- `getIssuersForUnit(unit)` — 获取指定单位的人员列表（同时作为发令人和受令人）

### 2.6 设置管理器：settings/SettingsManager

**职责**：管理应用设置，使用 `QSettings` 持久化。

- 主题模式：`LightTheme` / `DarkTheme`
- 应用标题、默认发令单位
- 操作术语列表、设备名称列表（预留扩展）
- 信号：`themeChanged()`、`settingsChanged()`

### 2.7 日志模块：logger/Logger

**职责**：提供文件日志系统。

- 单例静态类，线程安全（使用 `QMutex`）
- 日志文件路径：`build/Desktop_Qt_5_15_2_MinGW_64_bit-Debug/debug/ticket_system_log.txt`
- 自动处理 UTF-8 BOM
- 提供 `LOG(x)` 宏（流式输出，类似 `qDebug()`）
- `LOGV(x)` 宏仅在定义 `ENABLE_VERBOSE_LOG` 时编译

### 2.8 设备室模块：equi/

**职责**：电厂设备室图形化管理（独立的非模态对话框）。

**图形项类型**：
| 类名 | 说明 |
|------|------|
| `EquipmentBlockItem` | 设备方块（可拖拽、缩放、显示图标和名称），支持19种设备类型 |
| `TextLabelItem` | 可编辑文字标签（双击编辑，可拖拽移动） |
| `PartitionLineItem` | 分区线（横向/纵向，线宽4px） |
| `SegmentationLineItem` | 自由分割线（端点可拖拽，支持水平/垂直/自由三种模式） |
| `CategoryBoxItem` | 分类框（容器，支持添加/删除子设备，自动布局） |
| `EquipmentGraphicsView` | 图形视图（支持拖拽放置设备、缩放、橡胶带框选） |

**全局管理器**：`EquipmentRoomManager g_equipmentRoomManager`
- 持有 dialog、scene、bgRect、cmdManager（撤销/重做）、copiedItems（复制缓存）
- `isModified` 标志位：跟踪是否有未保存的修改
- `isInkMode` 标志位：水墨模式/工业模式切换
- `isSceneSizeLocked` 标志位：场景大小是否被手动锁定

**数据持久化**：JSON 格式，`saveEquipmentRoomData()` / `loadEquipmentRoomData()`，保存对话框尺寸、场景尺寸、视图缩放/中心位置、所有图形项属性。

**撤销/重做系统**：基于 Command 模式，`CommandManager` 维护命令栈（最多50条），`DeleteItemCommand` 支持单项/批量删除撤销。

---

## 3. 核心数据流

```
用户操作 → MainWindow UI事件处理
    ↓
操作步骤编辑 → currentTicket->steps (QList<OperationStep>)
    ↓
分页显示 → updateStepsTable() → QTableWidget (每页14行)
    ↓
保存：saveCurrentTicketData() → saveToExcelWithQXlsx() → .xlsx文件
导出：printWithExcel() → COM接口 → 临时Excel → 打印机/预览
票库：onSaveToTicketLibraryClicked() → 票库/历史票或典型票/
```

---

## 4. 构建与编译

### 环境要求
- Qt 5.15.2 MinGW 8.1 64-bit，路径 `D:\qt\5.15.2\mingw81_64`
- qmake 路径：`D:\qt\5.15.2\mingw81_64\bin\qmake.exe`
- 编译器：mingw32-make（MinGW 8.1.0）
- Python 3.x（用于自动化编译脚本）

### 关键编译配置（.pro文件）
- Qt模块：`core gui widgets printsupport`
- Windows：`axcontainer`（用于Excel COM操作）
- Windows SDK版本：`_WIN32_WINNT=0x0A00`（Windows 10 1607+，ElaWidgetTools需要）
- Qt私有头文件路径：需要添加 `QtWidgets/5.15.2/QtWidgets/private` 到 INCLUDEPATH
- QXlsx库：优先查找项目目录下的 `QXlsx`，否则从 `../QXlsx-master/QXlsx` 加载
- 模块INCLUDEPATH：logger、operationticket、ticket、personnel、settings

### 编译命令
```bash
# 方法1：使用自动化脚本
cd Ticket_System_zero
python build_and_test.py              # 编译
python build_and_test.py --run         # 编译并运行

# 方法2：手动编译
cd Ticket_System_zero
qmake Ticket_System_zero.pro -o build/Desktop_Qt_5_15_2_MinGW_64_bit-Debug/Makefile -spec win32-g++ CONFIG+=debug
cd build/Desktop_Qt_5_15_2_MinGW_64_bit-Debug
mingw32-make -f Makefile.Debug
```

### 编译注意事项
1. 编译前确认程序进程未运行（文件锁定会导致编译失败）
2. 资源文件（模板、图标、人员名单）需与可执行文件保持正确的相对路径
3. QXlsx库如果缺失，会输出 warning 但仍然可以编译（Excel功能不可用）
4. ElaWidgetTools库通过 `ElaWidgetTools.pri` 引入，不依赖外部库文件

---

## 5. 修改代码规范

### 5.1 代码风格
- 文件名使用小写+下划线：`mainwindow_ui.cpp`、`equipmentroom.cpp`
- 类名使用 PascalCase：`MainWindow`、`OperationTicket`、`PersonnelManager`
- 成员变量前缀 `m_`：`m_personnelManager`、`m_currentPage`
- 全局变量前缀 `g_`：`g_equipmentRoomManager`、`g_equipmentList`
- 常量前缀 `k` 或无前缀：`STEPS_PER_PAGE`、`EQUIPMENT_DRAG_MIME_TYPE`
- 头文件保护使用传统风格：`#ifndef FILENAME_H` / `#define FILENAME_H`
- 不使用 QSS 样式表，统一使用 **ElaWidgetTools 主题系统**（`ElaThemeColor`）

### 5.2 新增功能时
1. 对照已有模块的代码风格编写新代码
2. 新文件需在 `Ticket_System_zero.pro` 中添加 `SOURCES` / `HEADERS` / `INCLUDEPATH`
3. 添加日志使用 `LOG("消息")` 宏，详细日志用 `LOGV("消息")`
4. 包含模块路径的头文件使用相对路径：`#include "operationticket/operationticket.h"`

### 5.3 修改 mainwindow.cpp 子模块时
各功能分散在 `mainwindow_*.cpp` 文件中，修改时注意：
- `mainwindow_ui.cpp` — UI 布局和主题
- `mainwindow_steps.cpp` — 操作步骤 CRUD
- `mainwindow_excel.cpp` — Excel 导入/导出/打印
- `mainwindow_ticketlibrary.cpp` — 票库管理
- `mainwindow_equipmentroom.cpp` — 设备室
- 所有子文件都 `#include "mainwindow.h"`，共享同一个 `MainWindow` 类

### 5.4 代码改动记录
- 每次修改后必须在 `CODE_CHANGES.md` 中记录
- 记录格式：日期精确到分钟 `## YYYY-MM-DD HH:MM 改动标题`，后跟改动内容和相关文件列表

### 5.5 AI 回复要求
- 全部使用中文分析回复
- 编译成功/失败时使用中文报告
- 文件路径使用反引号标注：`` `file.cpp:123` ``

---

## 6. 关键业务规则

### 6.1 操作步骤分页
- 每页 14 行
- 第一页起始行 10，第二页起始行 31，之后每组间隔 26 行
- 第一组最大 14 项，之后每组最大 19 项
- 超过 45 字的步骤自动拆分为首行 + 延续行（17字）

### 6.2 操作任务分类
- 两级下拉框：一级为设备分类（从 `tasks/` 子目录读取），二级为任务名（从 `.txt` 文件名读取）
- 完整任务名格式：`分类名 + 任务名`（如 "1号发电机组备用转检修状态"）
- 与已有票库数据兼容

### 6.3 Excel 保存规则
- 使用 QXlsx 库操作 `.xlsx` 文件（跨平台）
- 基于模板 `resource/空白操作票.xlsx` 填充数据
- 只有用户修改过的时间才写入 Excel（通过 `*ModifiedByUser` 标志控制）
- 打印/预览通过 COM 接口调用 WPS Office

### 6.4 票库管理
- 票库路径：项目源码目录下的 `票库/`
- 目录结构：`历史票/值名/*.xlsx` 和 `典型票/*.xlsx`
- `.xls` 格式支持通过 COM 转换为 `.xlsx` 后读取

### 6.5 设备室设备类型
共 19 种设备类型，各有专属图标和颜色：
1-水轮发电机、2-风力发电机、3-火力发电机、4-变压器、5-调速器、6-刹车设备、7-断路器、8-隔离开关、9-接地刀、10-电压互感器、11-电流互感器、12-阀门、13-水泵、14-电动机、15-熔断器、16-避雷器、17-电容器、18-母线、19-机旁柜

---

## 7. 资源和数据文件

| 文件 | 格式 | 说明 |
|------|------|------|
| `resource/空白操作票.xlsx` | Excel模板 | 操作票打印模板，定义了单元格布局和格式 |
| `resource/受令人.txt` | UTF-8文本 | 值班人员名单，格式：`发令单位:人员1,人员2` |
| `resource/设备双重名称.txt` | UTF-8文本 | 设备编号与双重名称对照，制表符或空格分隔 |
| `resource/两票操作术语.txt` | UTF-8文本 | 操作术语规范，制表符分隔三列（设备、术语、描述） |
| `tasks/*/` | 目录+文本 | 操作任务步骤定义，按设备分类存放，每个 `.txt` 是一个任务 |
| `票库/` | 目录+Excel | 历史票和典型票存储 |

---

## 8. 常见问题和注意事项

1. **中文路径处理**：Windows下通过 `GetShortPathNameW` 获取短路径名
2. **UI组件**：统一使用 ElaWidgetTools 组件（`ElaPushButton` 替代 `QPushButton`，`ElaComboBox` 替代 `QComboBox` 等），不使用 QSS
3. **拖拽换行**：表格支持拖拽对调两行数据，通过 eventFilter 处理 Drop 事件
4. **Enter键编辑**：操作项目列使用自定义 `MultiLineItemDelegate`，按 Enter 自动补句号并跳转下一行/翻页
5. **Ctrl+V粘贴**：支持从设备双重名称表格复制粘贴到操作步骤
6. **主题切换**：亮色/暗色主题通过 `ElaTheme::setThemeMode()` 切换，需遍历更新设备室
7. **恢复操作**：支持撤销删除的操作步骤（可批量恢复），使用栈结构管理
8. **检查功能**：检查步骤句号、设备双重名称、书写规范
9. **统计功能**：统计"禁止操作，有人工作"、"禁止合闸，有人工作"、"禁止分闸"标示牌数量

---

## 9. 自动化工作流

`build_and_test.py` 脚本功能：
- 运行 `qmake` + `mingw32-make` 编译项目
- 解析编译错误并保存到 `build_errors.json`（供 AI 读取）
- 编译成功后可自动运行程序（`--run` 参数）
- 支持超时设置（`--timeout N`）

详细说明参见 `Ticket_System_zero/自动化工作流说明.md`。
