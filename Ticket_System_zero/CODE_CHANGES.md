---
---
## 2026-11-04 20:57 修复"盖章处"仍不显示；取消"设置大标题"与票面标题的联动

### 改动内容
- **盖章处仍不显示的原因（日志里是"未能恢复"）**：
  1. 恢复动作写在 QXlsx `Document` 仍存活时，文件被占用，`QFile::remove()` 失败 → 重打包后的文件没能替换回去
  2. `restoreTemplateDrawing()` 里的 `ZipReader` 一直持有文件句柄，同样导致删除/重命名失败
- **修复**：
  1. 把恢复动作移到 `saveToExcelWithQXlsx()` 的 try/catch **之后**执行（此时 Document 已销毁、句柄已释放）
  2. `restoreTemplateDrawing()` 先把模板和生成文件的 zip 内容读入内存并立刻销毁 `ZipReader`，再写临时包、删除旧文件、重命名
- **取消标题联动**：
  - 不再把"设置"里的大标题（`mainTitle`）写入 Excel 的 A2；票面标题固定沿用模板 A2 的"广西水电集团桂茂公司倒闸操作票"
  - QXlsx 与 COM 两条保存路径都做了同样处理；模板原有的合并（A2:G2、H2:I2）保持不动
  - 现在"设置→大标题"只影响主窗口标题，不再影响打印票面
- **验证**：实际触发一次打印预览，生成的临时文件 `temp_print_ticket_xxxx.xlsx` 中 `xl/drawings/drawing1.xml` 已包含"盖章处"（1747 字节），A2 仍为模板标题、合并区仍为 A2:G2 + H2:I2；日志输出"已恢复模板中的"盖章处"文本框"；编译通过

### 相关文件
- `mainwindow_excel.cpp` — 调整恢复时机与 ZipReader 生命周期；删除 QXlsx/COM 两条路径里的标题写入

---
## 2026-11-04 20:35 恢复模板右上角"盖章处"文本框（QXlsx 保存会丢文本框）

### 改动内容
- **现象**：生成/打印的操作票右上角没有"盖章处"
- **原因**：模板里的"盖章处"不是单元格文字，而是一个 DrawingML **文本框**（`xl/drawings/drawing1.xml`）。QXlsx 保存时会保留 drawing 部件的外壳，但把文本框的文字、颜色、边框全部丢掉：
  - 模板 drawing1.xml = 1759 字节，含"盖章处"（绿色、加粗、带白色底和细边框）
  - QXlsx 生成的文件 drawing1.xml = 999 字节，`<xdr:sp>` 里的 `txBody`/样式全空
  - 因此不是有意屏蔽，而是 QXlsx 不支持写文本框
- **修复**：
  1. 新增 `restoreTemplateDrawing()`：QXlsx 保存完成后，用模板的 `xl/drawings/drawing1.xml` 覆盖生成文件里的同名部件（用 QXlsx 自带的 ZipReader/ZipWriter 重打包），恢复盖章处
  2. 标题合并区由 `A2:H2` 改为 `A2:G2`（与模板一致），把 `H2:I2` 留给盖章框；标题超过 15 字时自动缩小字号（最小 14），避免长标题钻到盖章框下面
- **验证**：对 QXlsx 生成的测试文件打补丁后，drawing 恢复为 1759 字节且包含"盖章处"，openpyxl 可正常打开；编译通过

### 相关文件
- `mainwindow_excel.cpp` — 新增 `restoreTemplateDrawing()`、保存后调用、标题区合并范围与自适应字号

---
## 2026-11-04 20:20 修复打印/预览输出整本模板（10 页）的问题

### 改动内容
- **现象**：一张只有 2 页内容的票，打印/打印预览却输出模板全部 10 页（空白页也一起打）
- **原因（已用 WPS COM 实测确认）**：
  1. 生成的临时表仍带着模板 10 页的边框/合并单元格，代码**没有设置打印区域**，WPS/Excel 把整表当作有效区域：实测整表 `A1:R260` = 30 页、`A1:I260` = 10 页
  2. 代码用 `PageSetup.PrintPages = "1-N"` 想限制页码，但 `PrintPages` 并不是 PageSetup 的属性，这句设置一直无效
  3. 页数是用"步骤数 ÷ 14/19"二次推算的，与保存时真实分页（含 >45 字步骤拆成两行）不一致；且在 52、71… 等恰好填满的边界会多算一页
- **修复**：
  1. `saveToExcelWithQXlsx()` 记录实际使用页数 `m_lastSavedPageCount`（末尾的组索引 + 1）
  2. `printWithExcel()` 按该页数计算打印区域 `$A$1:$I${26*页数+1}`（上限 260 行），并设置 `PageSetup.PrintArea`；预览与直接打印都只包含实际页
  3. 删除无效的 `PrintPages` 设置；`PrintOut` 的页码改用实际页数
  4. 打印区域列固定为 A..I：J 列之后只有空白的合并单元格，纳入打印区域会把一页宽撑成三页（实测 `A1:R27` = 3 页）
- **验证**：WPS COM 实测 `A1:I27`=1 页、`A1:I53`=2 页、`A1:I260`=10 页、`A1:R27`=3 页；编译通过
- **说明**：该修复作用于"打印/预览"流程；直接双击保存出来的 xlsx 用 Excel 打印时仍会带空白页（QXlsx 不支持写打印区域，需要后续把 PrintArea 写进文件才能彻底解决）

### 相关文件
- `mainwindow_excel.cpp` — 记录实际页数、设置打印区域、删除无效页码设置
- `mainwindow.h` — 新增 `m_lastSavedPageCount`

---
## 2026-11-04 20:07 主界面开发者署名改为 "Tom，for freedom and devotion！"

### 改动内容
- 主界面"编号"行右侧的开发者署名由 `开发者：[著作权人名称]` 改为 `开发者：Tom，for freedom and devotion！`（右对齐、不换行，随窗口宽度自适应）
- 其余版权信息（关于弹窗、资源文件 CompanyName/LegalCopyright）未改动

### 验证
- Debug 编译通过；运行截图确认文字正常显示在编号行右侧，未溢出、未换行

### 相关文件
- `mainwindow_ui.cpp` — 开发者署名文案

---
## 2026-11-04 19:56 日志路径改为"程序目录/logs"，保证打包后也能写日志

### 改动内容
- **问题**：`Logger::findLogFileLocation()` 把日志目录写死为 `D:\ZHUOMIAN\...\build\...\debug`，打包成发布版或换一台电脑后该路径不存在/不可写，日志直接失效，无法排查问题。
- **修改**：日志位置改为按优先级选择，并在每次启动时实际写临时文件探测可写性：
  1. `<exe 所在目录>/logs/ticket_system_log.txt`（便携版首选，用户可直接找到）
  2. 程序目录不可写（如装在 Program Files）时：`AppData/.../logs/ticket_system_log.txt`
  3. 兜底：系统临时目录 `Ticket_System_zero_logs/ticket_system_log.txt`
- **验证**：Debug 编译通过；运行后成功生成 `build/.../debug/logs/ticket_system_log.txt`，内容包含启动标记、程序启动、人员名单加载等记录（4 KB）

### 相关文件
- `logger/logger.cpp` — 重写 `findLogFileLocation()`；补充 `QCoreApplication` 头文件

---
## 2026-11-04 19:55 票库重做：列表窗口（搜索/收藏/管理）+ 典型票导入按新建处理

### 改动内容
- **需求（已确认）**：历史票与典型票并重；历史票仍按"值"分组；用列表窗口浏览（可搜索/排序）；列表以"操作任务"为搜索字段；保存自动命名、同名提示覆盖；需要删除、重命名、打开文件夹、批量删除、收藏/置顶、导出到桌面；从典型票导入时清空编号、时间用默认值（当作新建一张票）。
- **实现**：
  1. **新增票库窗口**（`mainwindow_ticketlibrarydialog.cpp`）：`showTicketLibraryDialog()` 提供"历史票 / 典型票"两个标签页 + "值"过滤 + 操作任务搜索 + 表格（收藏 / 操作任务 / 值 / 保存时间）+ 操作按钮；收藏项置顶，其余按保存时间倒序；双击行等同于"导入所选"
  2. **元数据读取**：扫描 `票库/历史票/<值>/*.xlsx` 与 `票库/典型票/*.xlsx`，操作任务优先读取 Excel 的 C8，读不到时退回文件名；保存时间优先取文件名末尾的时间戳，否则用文件修改时间
  3. **收藏持久化**：`票库/.ticket_library.json` 记录收藏票的相对路径，删除/重命名时同步维护
  4. **菜单入口**：`onTicketLibraryHistoryClicked()` / `onTicketLibraryStandardClicked()` 改为打开该窗口（分别定位到历史票/典型票），原来"弹窗套弹窗"的选择代码已删除
  5. **典型票导入**：`importTicketFromFile()` 新增 `asTemplate` 参数，从典型票导入后清空编号并调用 `applyDefaultTimes()`（受令=当前、开始+5、结束+30）；历史票导入保持原样
  6. **工程配置**：`.pro` 加入新源文件；`getTicketLibraryPath()` 由 static 改为全局函数（在 mainwindow.h 声明），供新窗口复用
- **验证**：编译通过；运行截图确认历史票列表正常显示（"1号发电机组检修转备用状态 / 三值 / 2026-01-31 20:54"，共 1 张票），标签页、过滤、搜索框、各按钮均正常显示

### 相关文件
- `mainwindow_ticketlibrarydialog.cpp` — 新增票库浏览窗口（扫描、搜索、收藏、删除、重命名、导出等）
- `mainwindow_ticketlibrary.cpp` — 两个菜单入口改为调用新窗口；`importTicketFromFile` 增加 `asTemplate`；`getTicketLibraryPath` 改为全局
- `mainwindow.h` — 新增 `showTicketLibraryDialog()`、`getTicketLibraryPath()` 声明；`importTicketFromFile` 签名调整
- `Ticket_System_zero.pro` — 加入新源文件

---
## 2026-11-04 19:35 时间默认值：受令=当前，开始+5分钟，结束+30分钟，并默认写入票面

### 改动内容
- **需求**：受令时间默认取电脑当前时间；操作开始时间与受令时间相隔 5 分钟；操作结束时间与操作开始时间相隔 30 分钟；这三个时间默认就要写入操作票（Excel），而不是留空。
- **实现**：
  1. 新增 `MainWindow::applyDefaultTimes()`：受令=当前时间（秒归零），开始=+5 分钟，结束=开始+30 分钟；同步到三个日期/时间选择器，并把三个"已确定"标志置为 true
  2. `loadTicketData()`（启动）、`onClearClicked()`（清空）、`onNewTicketClicked()`（新建）统一调用该函数，替换原来各自写的时间初始化代码（新建票不再显示 1900-01-01 占位）
  3. 保存逻辑不变（仍由标志控制），但因标志默认 true，三个时间会正常写入 G6/C7/G7；注释同步更新为"默认时间与用户修改过的时间都会写入，仅导入且源时间为空时留空"
- **验证**：编译通过；运行截图确认默认值为 受令 19:26 / 开始 19:31 / 结束 20:01（+5 / +30）

### 相关文件
- `mainwindow.h` — 新增 `applyDefaultTimes()` 声明；更新时间标志注释
- `mainwindow.cpp` — 新增 `applyDefaultTimes()`；启动/清空/新建三处改用它
- `mainwindow_excel.cpp` — 更新时间写入相关注释

---
## 2026-10-27 12:40 设备室修复（P0）：自动排列、缩放、撤销、删除去重、关闭提醒

### 改动内容
- **问题（已用无界面测试复现）**：
  1. 分类框内的设备拖好位置后，保存再打开又回到自动排列的位置（"自己会跑"）
  2. 缩放到极限后，右下角百分比显示 10%，实际却还在继续缩小（标签 0.1 / 实际 0.00068）
  3. 放置设备（点击/拖拽）不进撤销栈，也不刷新底部状态栏
  4. 分类框与其内部设备同时选中时，删除会递归删两次，存在悬空指针崩溃风险
  5. 关闭对话框不提示保存，`isModified` 形同虚设
  6. "添加"操作压入的是删除命令，撤销一次"添加"反而会多出一个项目（测试中复现）
- **修复**：
  1. **分类框自动排列（方案 B）**：分类框内的设备禁用 `ItemIsMovable`，创建/加载/粘贴后统一由 `layoutChildren()` 排列；子设备改尺寸后也会重新排列（不再保留"拖完又回弹"的错觉）
  2. **缩放**：新增 `EquipmentGraphicsView::setZoom()`，统一夹紧到 10%~500% 并用 `setTransform` 应用；`zoomIn/zoomOut/resetZoom` 都走它；恢复保存状态时不再用 `while` 反复缩放
  3. **放置进撤销栈**：点击放置与拖拽放置都会压入撤销命令并发出 `sceneContentChanged`，底部状态栏实时刷新
  4. **删除去重**：新增 `selectedTopLevelItems()`，过滤掉"父项也被选中"的子项；删除按钮、右键删除、Delete 键全部改用该函数
  5. **关闭提醒**：对话框安装 `CloseGuard` 事件过滤器，有未保存修改时提示"保存/放弃/取消"；保存逻辑抽成 `saveLayout()`，与"保存布局"按钮共用
  6. **添加命令语义**：新增 `AddSnapshotCommand`（undo=删除刚添加的项目，redo=按快照重建），替换所有"添加分区/分割线/标签/分类框/设备"处的 `DeleteItemCommand`
  7. **放置模式 Esc 取消**：视图接收键盘事件，放置模式下按 Esc 恢复光标
- **验证**：自建无界面测试（不弹窗、不动鼠标）7 项全部通过：分类框自动排列、子设备不可拖动、父子同选只返回顶层项、删除命令 undo/redo、缩放数值与实际一致、resetZoom 回 100%、放置设备可撤销

### 相关文件
- `equi/equipmentroom.h` — 新增 `setZoom()`、`sceneContentChanged` 信号、`keyPressEvent`、`selectedTopLevelItems()`
- `equi/equipmentroom.cpp` — 分类框内设备禁用拖动、改尺寸后重排、`selectedTopLevelItems()` 实现
- `equi/ui_equiequipmentroom.cpp` — 缩放重写、放置/拖拽入撤销栈、Esc 取消
- `equi/undocommand.h` — 新增 `AddSnapshotCommand`
- `mainwindow_equipmentroom.cpp` — 删除去重、放置后刷新状态、关闭保存提醒、缩放恢复、添加命令替换

---
## 2026-10-27 11:56 Excel 模板版式探测（阶段一：只读 + 日志）与注释修订

### 改动内容
- **背景**：写入 Excel 时，页起始行 `{10,31,57…}`、每页容量 `{14,19…}`、"转下页"行、备注/签名行全部硬编码在 `saveToExcelWithQXlsx()` 里，模板一改就会出现步骤错位、漏项；而且 COM 实现里还重复了一份相同逻辑。
- **本次（阶段一，不改变写入行为）**：
  1. **新增版式探测模块**（`excel/ticketlayout.h`、`excel/ticketlayout.cpp`）：`detectTicketTemplateLayout()` 以模板里的"顺序"（B 列）和"备注"（A 列）为锚点，自动推导每页的步骤区、容量、"转下页"行、备注行、签名行，以及 9 个基本信息字段的写入单元格；标签归一化会去掉空格与结尾标点（兼容"编 号""操作任务："这类写法）
  2. **启动时记录探测结果**（`mainwindow_excel.cpp` 新增 `logTemplateLayout()`）：把页块、字段锚点写进日志，并逐页与现有硬编码的起始行/容量/转下页行比对，输出"一致/不一致"
  3. **调用点**：`mainwindow.h` 声明、`mainwindow.cpp` 构造函数中 `loadTicketData()` 之后调用
  4. **工程配置**：`Ticket_System_zero.pro` 加入 `excel` 模块
  5. **注释修订**：`mainwindow_excel.cpp` 文件头（原注释里的行号早已失效）与区域 1~4 说明改写为与当前代码一致；`mainwindow_ui.cpp` 中"窗口初始大小（宽600，高800）"改为 840×810
- **探测结果**（`resource/空白操作票.xlsx`）：共 10 页；第 1 页 页首 9、步骤 10-23（容量 14）、转下页 24、备注 25、签名 26；第 2~10 页容量均为 19；序号列 B、操作项目列 C、合并区 C10:H10；9 个字段锚点与代码现有写入位置完全一致
- **顺带发现的模板/代码差异**：
  1. **第 10 页"转下页"行**：模板实际为 258（备注 259 - 1），代码硬编码为 257（257 其实是最后一条步骤行）——只有票面超过 257 条步骤、真正用到第 10 页时才会写错位置
  2. **标题合并区**：模板是 `A2:G2`（另有独立的 `H2:I2` 合并），代码却把 A2 合并到 H 列，会覆盖模板原有的 `H2:I2` 合并；阶段二应按探测到的 `A2:G2` 处理
  3. 模板 `A8` 原文为"操 作 任 务："（带全角冒号），已通过标签归一化兼容
- **验证**：编译通过；运行日志输出 10 个页块与 9 个字段锚点，除第 10 页"转下页"外其余均与硬编码一致

### 相关文件
- `excel/ticketlayout.h`、`excel/ticketlayout.cpp` — 新增版式探测（只读）
- `mainwindow_excel.cpp` — 新增 `logTemplateLayout()`；重写文件头与区域 1~4 注释
- `mainwindow.h`、`mainwindow.cpp` — 声明并在启动时调用探测
- `mainwindow_ui.cpp` — 修正窗口尺寸注释
- `Ticket_System_zero.pro` — 加入 excel 模块

---
## 2026-10-27 11:16 重构标示牌统计（只统计悬挂、共 5 类牌）

### 改动内容
- **问题**：原统计只识别 3 类牌、每条步骤最多计 1 个、只认全角逗号（实际数据里大量是半角 `"禁止合闸,有人工作"`）、`禁止操作` 与 `禁止操作，有人工作` 会被重复计数；且"收回/拆除"的步骤也被算进去，口径与"要带多少块牌去现场"不符。
- **需求**：只统计需要携带去现场**悬挂**的标示牌；收回/拆除不算；共 5 类（禁止合闸，有人工作 / 禁止合闸，线路有人工作 / 禁止操作，有人工作 / 禁止分闸 / 禁止操作）；"在此工作"不统计。
- **实现**：
  1. **新增统计模块**（`stats/placardstatistics.h`、`stats/placardstatistics.cpp`）：`countPlacardsForHanging()` 对步骤文本做归一化（去空格换行、去中英文引号/括号、全角半角逗号顿号冒号统一、换行按空白处理），按"长名优先"匹配并用占位符覆盖已匹配段，避免 `禁止操作` 重复计入 `禁止操作，有人工作`；每命中一次回看同句最近的动作词判断"悬挂/收回"（收回、拆除、取下、摘除、撤除、撤销、摘掉、收掉均不计），牌名写在动作之后时按同句后段兜底识别；按出现次数计数并记录涉及步骤号
  2. **统计弹窗**（`mainwindow.cpp`）：`onStatisticsClicked()` 改为调用上述模块；结果改为 5 行"名称 / 数量 / 涉及步骤（如 步骤 12、20）"+ 合计 + 统计口径说明；修正原布局中名称被挤成两行、行距过窄的问题（名称列不换行、最小宽度 200，行列间距 24/16，弹窗 720×460）
  3. **工程配置**（`Ticket_System_zero.pro`）：加入 `stats` 模块源文件/头文件，并添加项目根目录 INCLUDEPATH 以便子目录模块互相引用
- **验证**：独立自测 12 条用例全部通过（半角逗号、收回、拆除、一句两块牌、同牌两次、牌名换行、挂+收同句、牌名在动作之后等）；9 个真实任务文件统计结果与手工核对一致（"1号发电机组备用转检修"=2 个、"主变压器备用转检修"=1 个，其余为 0）

### 相关文件
- `stats/placardstatistics.h`、`stats/placardstatistics.cpp` — 新增标示牌统计模块
- `mainwindow.cpp` — `onStatisticsClicked()` 改用新统计模块、弹窗布局重排
- `Ticket_System_zero.pro` — 增加 stats 模块与 INCLUDEPATH

---
## 2026-10-27 10:34 修复启动时小窗口闪烁与窗口位置跳变

### 改动内容
- **问题**：每次启动 exe，主窗口出现前会先闪几次 258×87 的小窗口（看似"最小化的窗口"），随后主窗口才以正常大小出现；主窗口本身还会先在屏幕左上角出现一帧，再跳到屏幕中心。
- **原因**：
  1. ElaWidgetTools 的 `ElaLineEdit` 构造函数末尾调用了 `setVisible(true)`（`ElaWidgetTools/ElaLineEdit.cpp:40`）
  2. `setupUI()` 中 4 个输入框（`ticketNumberEdit`、`operatorEdit`、`supervisorEdit`、`dutyOfficerEdit`）以**无父对象**方式 `new` 出来，QWidget 无父对象即顶层窗口，被 `setVisible(true)` 后立刻以真实窗口（200×35 客户区 + 标题栏，115% DPI 下外框 258×87）显示在屏幕上，直到 `addWidget()` 将其 reparent 才消失 —— 4 个输入框闪 4 次
  3. 主窗口居中逻辑写在 `showEvent()` 里，窗口先以 Qt 默认位置 (-1,-30) 显示，之后才 `move()` 到屏幕中心
- **修复**：
  1. `mainwindow_ui.cpp`：`ticketNumberEdit` 构造时传父对象 `headerWidget`；`operatorEdit` / `supervisorEdit` / `dutyOfficerEdit` 传父对象 `footerGroup`（子控件在隐藏父窗口内 `setVisible(true)` 不会上屏）
  2. `mainwindow_steps.cpp`：替换操作对话框中的 `newSeqEdit` 传入 `dialog` 作为父对象，避免打开该对话框时同样闪现
  3. `main.cpp`：在 `show()` 之前按主屏 `availableGeometry()` 计算居中位置并 `move()`；`mainwindow_ui.cpp` 的 `showEvent()` 移除原来的首次 `move()`，避免"先出现在左上角再跳走"

### 验证
- 启动探测（15ms 轮询顶层窗口 4 秒，连续 2 次）：只出现 1 个窗口，位置 (448,25)、尺寸 1024×1015（115% DPI，逻辑 840×810），**不再出现 258×87 小窗**，也不再在 (-1,-30) 出现中间帧
- 截图确认主界面布局、编号输入框、步骤表格显示正常，`受令人.txt` 仍正常加载（1 个值、3 名人员）

### 相关文件
- `mainwindow_ui.cpp` — 4 个 ElaLineEdit 指定父对象；`showEvent()` 移除首次 move
- `mainwindow_steps.cpp` — 替换操作对话框 `newSeqEdit` 指定父对象
- `main.cpp` — `show()` 之前完成窗口居中（新增 `#include <QScreen>`）

---
## 2026-10-27 10:27 修复受令人.txt无法读取（全角冒号）与资源文件定位

### 改动内容
- **问题**：`resource/受令人.txt` 内容为 `五值：韦文强`（全角冒号 `：`），而 `PersonnelManager::loadFromFile()` 只识别半角 `:` / `=` / `发令单位:`，导致整行被跳过 —— 发令单位下拉为空，发令人/受令人无内容，"保存到票库→历史票"提示"未加载到值列表"。
- **修复**：
  1. **人员名单解析**（`personnel/personnelmanager.cpp`）：加载前统一全角标点（`：`→`:`、`＝`→`=`、`，`/`、`/`；`→`,`、全角空格→半角），支持 `发令单位:值:人员`、`值:人员`、`值=人员` 以及"值单独一行、人员写在后续行"的旧格式；同名"值"合并、人员去重并保持文件顺序；加载完成后写入日志（值的数量、人员总数）
  2. **人员名单保存**（`personnel/personnelmanager.cpp`）：`saveToFile()` 改为单行 `值:人员1,人员2` 格式并显式使用 UTF-8，保证保存后能被 `loadFromFile()` 原样读回（原格式为"发令单位:值" + 缩进人员分行，读取端无法还原）
  3. **资源路径定位**（`mainwindow.h` / `mainwindow.cpp`）：新增 `findResourceFilePath()`，依次在程序目录、当前工作目录及其上级目录（最多 8 级，兼容 `Ticket_System_zero/` 子目录）查找资源文件；`loadPersonnelData()`、`savePersonnelData()` 改用它，直接运行 `build/.../debug` 下的 exe 时也能找到 `resource/受令人.txt`
  4. **设置对话框**（`mainwindow_ui.cpp`）：受令人 / 设备双重名称 / 两票操作术语三处路径改为调用 `findResourceFilePath()`，避免在 build 目录下读写"假"路径

### 验证
- 编译通过（qmake + mingw32-make，Debug）
- 运行日志：`加载人员名单: D:/ZHUOMIAN/Ticket_System/Ticket_System_zero/resource/受令人.txt`、`人员名单加载完成：1 个值，1 名人员`
- 发令单位下拉 `count=1`（"五值"），选中后发令人/受令人自动填入"韦文强"（界面初始为空是 `loadTicketData()` 有意调用的"不预选"，下拉展开即可选择）

### 相关文件
- `personnel/personnelmanager.cpp` — 全角标点兼容、续行格式、去重、保存格式与编码
- `mainwindow.h` — 新增 `findResourceFilePath()` 声明
- `mainwindow.cpp` — 新增 `findResourceFilePath()` 实现；人员名单加载/保存改用新函数
- `mainwindow_ui.cpp` — 设置对话框三处资源路径改用新函数

---
## 2026-10-05 10:55 软著申请准备：版本信息、版权声明与文档

### 改动内容
- **目标**：为申请计算机软件著作权登记做准备，规范版本信息、版权声明与软件名称
- **修改**：
  1. **资源文件版本信息**（`Ticket_System_zero_resource.rc`）：`FILEVERSION`/`PRODUCTVERSION` 由 0.0.0.0 改为 1.0.0.0；`FILETYPE` 由 `VFT_DLL` 改为 `VFT_APP`；补充 `ProductName`、`FileDescription` 为“电力操作票管理系统”，`LegalCopyright` 为“版权所有 (C) 2025 [著作权人名称]”，`CompanyName` 为“[著作权人名称]”；添加 `#pragma code_page(65001)` 以正确编译中文字符串
  2. **工程配置**（`Ticket_System_zero.pro`）：将 `RC_ICONS` 改为 `RC_FILE = $$PWD/Ticket_System_zero_resource.rc`，确保源资源文件被正确同步编译（图标已在 .rc 中定义）
  3. **软件名称/标题统一**：`mainwindow_ui.cpp`、`mainwindow.cpp` 的默认标题由“汤姆同学公司倒闸操作票”统一为“电力操作票管理系统 V1.0”；图标注 tooltip 统一为“电力操作票管理系统”；开发者署名改为占位符“[著作权人名称]”
  4. **关于弹窗规范化**（`mainwindow.cpp`）：将口语化的“有关作者”内容改为规范的软件名称、版本、版权、免责声明及开源致谢
  5. **版权声明头**：为 24 个自研源文件添加统一版权声明头（`版权所有 (C) 2025 [著作权人名称]`）
  6. **软件说明书框架**：新增 `软件说明书.md`，作为软著登记的“软件说明书/用户手册”材料框架
- **说明**：著作权人名称待确认，暂以“[著作权人名称]”占位，后续全局替换即可

### 相关文件
- `Ticket_System_zero_resource.rc` — 版本、产品、版权信息及代码页
- `Ticket_System_zero.pro` — RC_FILE 配置
- `mainwindow.cpp` — 关于弹窗、默认标题、版权头
- `mainwindow_ui.cpp` — 默认标题、tooltip、开发者署名、版权头
- `main.cpp`、`mainwindow.h`、`mainwindow_steps.cpp`、`mainwindow_excel.cpp`、`mainwindow_ticketlibrary.cpp`、`mainwindow_equipmentroom.cpp` — 版权头
- `operationticket/`、`logger/`、`equi/`、`ticket/`、`personnel/`、`settings/` 下自研源文件 — 版权头
- `软件说明书.md` — 新增用户手册/软件说明书框架

---
## 2026-05-08 16:43 操作任务两级下拉框重构

### 改动内容
- **问题**：操作任务只有单一扁平下拉框，从 tasks.txt 读取任务列表，所有设备的任务混在一起，不便于按设备类型分类查找
- **原因**：原有架构为 tasks/ 目录下扁平存放所有 txt 文件，通过 tasks.txt 索引
- **修复**：
  1. **tasks 目录重构**：创建按设备分类的子目录（1号发电机组/、2号发电机组/、主变压器/、其他/），将对应 txt 文件移入子目录，删除 tasks.txt
  2. **OperationTaskConfig 扩展**：新增 `getTaskCategories()` 读取子目录名、`getTasksForCategory()` 读取指定分类下的任务列表、`parseFullTaskName()` 解析完整任务名
  3. **UI 改为两级下拉框**：一级下拉框 `taskCategoryCombo` 显示设备分类（文件夹名），二级下拉框 `operationTaskCombo` 显示该分类下的任务（文件名），左右排列
  4. **删除搜索按钮**：搜索按钮及相关功能移除，过滤功能保留在二级下拉框的 textChanged 信号中
  5. **方案C 存储格式**：`operationTask` 仍存储完整任务名（如 "1号发电机组备用转检修状态"），与已有票库数据完全兼容
  6. **清空操作**：`onClearClicked`、`onNewTicketClicked`、`onClearOperationClicked` 均同步清空分类下拉框和 `m_currentTaskCategory`

### 相关文件
- tasks/ — 目录结构重构：创建子目录，移入文件，删除 tasks.txt
- operationticket/operationticket.h — 新增 getTaskCategories、getTasksForCategory、parseFullTaskName 声明
- operationticket/operationticket.cpp — 实现新方法，重构 getTasksDirectory、getAvailableTasks、getStepsForTask
- mainwindow.h — 添加 taskCategoryCombo 成员、m_currentTaskCategory、m_allTasks、onTaskCategoryChanged 声明
- mainwindow_ui.cpp — 重构操作任务区域布局为两级下拉框，删除搜索按钮
- mainwindow.cpp — 实现 onTaskCategoryChanged，更新 onTaskChanged/onClearClicked/onNewTicketClicked/onClearOperationClicked 等函数
- mainwindow_ticketlibrary.cpp — 更新票库加载时任务恢复逻辑，适配两级下拉框
- mainwindow_steps.cpp — 更新 saveStepsToFile 路径逻辑，适配子目录结构

---
## 2026-03-07 07:14 按钮Hover动画效果

### 改动内容
- **问题**：按钮在鼠标悬停时没有视觉反馈，用户体验不够现代化
- **原因**：ElaToolButton 没有启用 hover 动画效果
- **修复**：
  1. 添加 `setupButtonHoverAnimations()` 函数，为所有 ElaToolButton 添加 QGraphicsDropShadowEffect 阴影效果
  2. 使用 QPropertyAnimation 动态调整阴影模糊半径（0px → 15px），实现平滑的 hover 动画
  3. 在 eventFilter 中处理 QEvent::Enter 和 QEvent::Leave 事件，触发动画
  4. 动画时长 200ms，使用 QEasingCurve::OutCubic 缓动曲线
  5. 覆盖所有主要按钮：新建、插入、替换、翻页、恢复、删除、保存、打印等

### 相关文件
- mainwindow.h — 添加 setupButtonHoverAnimations 函数声明
- mainwindow.cpp — 在构造函数中调用 setupButtonHoverAnimations
- mainwindow_ui.cpp — 实现 setupButtonHoverAnimations 和 eventFilter 中的 hover 动画逻辑

---

### 改动内容
- **问题**：在分类框中添加设备时，设备图标显示问号而不是机旁柜图标
- **原因**：`addChildEquipment` 函数传入了类型 `0`，但 `drawEquipmentIcon` 的 switch 语句中没有 `case 0`，导致落入 `default` 分支显示问号
- **修复**：在 switch 语句中添加 `case 0`，使其与 `case 19`（机旁柜）共用相同的图标绘制逻辑

### 相关文件
- equi/equipmentroom.cpp — 为类型 0 添加机旁柜图标

---

## 2026-03-06 为所有设备类型添加专属图标

### 改动内容
- **问题**：之前只有部分设备类型（水轮发电机、风力发电机、火力发电机、断路器、隔离开关、阀门、母线）有专属图标，其他设备类型（变压器、调速器、刹车设备、接地刀、电压互感器、电流互感器、水泵、电动机、熔断器、避雷器、电容器、机旁柜）都使用默认的通用机旁柜图标
- **原因**：代码中 switch 语句只有少数几个 case，其他都落入 default 分支
- **修复**：为所有 19 种设备类型添加专属的图形图标绘制逻辑

### 新增专属图标
- 变压器 (type 4)：两个圆圈代表线圈
- 调速器 (type 5)：垂直轴 + 水平桨叶 + 上下箭头
- 刹车设备 (type 6)：双叉符号
- 断路器 (type 7)：保留原有图标
- 隔离开关 (type 8)：保留原有图标
- 接地刀 (type 9)：单刀开关 + 接地符号
- 电压互感器 (type 10)：双圆圈 + V 标志
- 电流互感器 (type 11)：圆圈 + A 标志
- 阀门 (type 12)：菱形 + 阀门手柄
- 水泵 (type 13)：圆形泵体 + 三角形 + 箭头
- 电动机 (type 14)：圆形 + M 标志
- 熔断器 (type 15)：矩形 + 中间断线
- 避雷器 (type 16)：向下的箭头符号
- 母线 (type 17)：保留原有图标
- 电容器 (type 18)：两条平行线
- 机旁柜 (type 19)：保留原有图标

### 相关文件
- equi/equipmentroom.cpp — 为所有设备类型添加专属图标绘制

---

## 2026-03-06 实现电厂设备室缩放标签实时更新

### 改动内容
- **问题**：底部状态栏的缩放比例标签不会随着滚轮缩放实时更新，只在打开界面时更新
- **原因**：滚轮事件在 `view` 中被处理，事件过滤器安装在 `dlg` 上无法捕获；键盘和滚轮手动更新标签的代码分散在事件过滤器中
- **修复**：
  1. 在 `EquipmentGraphicsView` 类中添加 `zoomChanged(qreal)` 信号
  2. 在 `zoomIn()`, `zoomOut()`, `resetZoom()` 函数中发射信号
  3. 连接信号到 `zoomLabel`，实现统一的缩放更新机制
  4. 移除事件过滤器中分散的标签更新代码
  5. 将事件处理函数从 `signals:` 区块移到 `protected:` 区块
  6. 加载视图状态后立即更新缩放标签

### 相关文件
- equi/equipmentroom.h — 添加 zoomChanged 信号，移动事件函数到 protected
- equi/ui_equiequipmentroom.cpp — 在缩放函数中发射信号
- mainwindow_equipmentroom.cpp — 连接信号到标签，移除事件过滤器代码，加载时更新标签

---

## 2026-03-06 修复电厂设备室缩放标签不更新问题

### 改动内容
- **问题**：加载保存的视图状态时，底部状态栏的缩放比例永远显示100%，不会更新为实际缩放值
- **原因**：在恢复保存的缩放比例时，代码通过循环调用 `zoomIn()` 和 `zoomOut()` 来匹配保存的值，但遗漏了更新 `zoomLabel` 文本的步骤
- **修复**：在 `mainwindow_equipmentroom.cpp:483` 添加一行代码，恢复视图状态后立即更新缩放标签显示

### 相关文件
- mainwindow_equipmentroom.cpp — 添加 zoomLabel 更新逻辑

---

## 2026-03-06 00:57 重构电厂设备室撤销/重做功能

### 改动内容
- **问题**：撤销按钮状态不正确，删除设备后撤销按钮不可用；缺少前进(Redo)功能
- **原因**：CommandManager 在每个lambda中临时创建，导致不是同一个实例；撤销/重做按钮在lambda定义时还未创建，无法捕获
- **修复**：
  1. 在 EquipmentRoomManager 中添加 cmdManager 成员变量，确保所有地方使用同一个 CommandManager 实例
  2. 在 MainWindow 中添加 btnUndo 和 btnRedo 成员变量
  3. 从 lambda 中移除 cmdManager 捕获，改用全局 g_equipmentRoomManager.cmdManager 访问
  4. 在 KF 事件过滤器中连接 CommandManager 的 commandPushed 和 commandExecuted 信号，自动更新按钮状态
  5. Ctrl+Y 已在 KF 事件过滤器中实现前进功能
  6. 移除手动设置按钮状态的代码，完全使用 KF 自动管理

### 相关文件
- equi/equipmentroom.h — 添加 cmdManager 成员变量
- equi/equipmentroom.cpp — 初始化和清理 cmdManager
- mainwindow.h — 添加 btnUndo 和 btnRedo 成员变量
- mainwindow_equipmentroom.cpp — 重构撤销/重做功能

---

## 2026-03-06 00:57 重构电厂设备室撤销/重做功能

### 改动内容
- **问题**：撤销按钮状态不正确，删除设备后撤销按钮不可用；缺少前进(Redo)功能
- **原因**：CommandManager 在每个lambda中临时创建，导致不是同一个实例；撤销/重做按钮在lambda定义时还未创建，无法捕获
- **修复**：
  1. 在 EquipmentRoomManager 中添加 cmdManager 成员变量，确保所有地方使用同一个 CommandManager 实例
  2. 在 MainWindow 中添加 btnUndo 和 btnRedo 成员变量
  3. 从 lambda 中移除 cmdManager 捕获，改用全局 g_equipmentRoomManager.cmdManager 访问
  4. 在 KF 事件过滤器中连接 CommandManager 的 commandPushed 和 commandExecuted 信号，自动更新按钮状态
  5. Ctrl+Y 已在 KF 事件过滤器中实现前进功能
  6. 移除手动设置按钮状态的代码，完全使用 KF 自动管理

### 相关文件
-  — 添加 cmdManager 成员变量
-  — 初始化和清理 cmdManager
-  — 添加 btnUndo 和 btnRedo 成员变量
-  — 重构撤销/重做功能

---

## 2026-03-06 00:56 重构电厂设备室撤销/重做功能

### 改动内容
- **问题**：撤销按钮状态不正确，删除设备后撤销按钮不可用；缺少前进(Redo)功能
- **原因**：CommandManager 在每个lambda中临时创建，导致不是同一个实例；撤销/重做按钮在lambda定义时还未创建，无法捕获
- **修复**：
  1. 在 EquipmentRoomManager 中添加 cmdManager 成员变量，确保所有地方使用同一个 CommandManager 实例
  2. 在 MainWindow 中添加 btnUndo 和 btnRedo 成员变量
  3. 从 lambda 中移除 cmdManager 捕获，改用全局 g_equipmentRoomManager.cmdManager 访问
  4. 在 KF 事件过滤器中连接 CommandManager 的 commandPushed 和 commandExecuted 信号，自动更新按钮状态
  5. Ctrl+Y 已在 KF 事件过滤器中实现前进功能
  6. 移除手动设置按钮状态的代码，完全使用 KF 自动管理

### 相关文件
-  — 添加 cmdManager 成员变量
-  — 初始化和清理 cmdManager
-  — 添加 btnUndo 和 btnRedo 成员变量
-  — 重构撤销/重做功能

---

## 2026-03-06 11:00 修复电厂设备室撤销按钮无响应问题

### 改动内容
- **问题**：点击撤销按钮 nothing happens，无法撤销操作；而 Ctrl+Z 可以正常撤销
- **原因**：撤销按钮创建时没有连接 clicked 事件到 cmdManager->undo()，导致点击按钮无任何动作
- **修复**：添加(btnUndo, &ElaToolButton::clicked)连接，调用 cmdManager->undo(scene) 并更新按钮状态

### 相关文件
- `mainwindow_equipmentroom.cpp` — 添加撤销按钮点击事件连接

---

## 2026-03-06 10:30 修复电厂设备室放置模式光标问题

### 改动内容
- **问题**：点击设备侧边栏选择设备后，光标没有立即变为十字光标；放置设备后光标也不是恢复正常状态
- **原因**：使用 `setCursor()` 设置视图光标时，当鼠标在侧边栏按钮上时视图没有获得鼠标事件，光标不会立即更新
- **修复**：改用 `QApplication::setOverrideCursor(Qt::CrossCursor)` 全局设置光标，放置完成后使用 `QApplication::restoreOverrideCursor()` 恢复

### 相关文件
- `equi/ui_equiequipmentroom.cpp` — EquipmentGraphicsView::enterPlacingMode() / finishPlacing()

---

## 2026-03-06 10:00 修复电厂设备室放置设备后的光标问题

### 改动内容
- **问题**：点击设备侧边栏选择设备后，进入场景中鼠标光标变成十字光标（放置模式），放置设备后应恢复为正常光标
- **原因**：`finishPlacing()` 使用 `unsetCursor()` 但可能会被场景中的图形项覆盖
- **修复**：改为 `viewport()->unsetCursor()` 确保光标正确恢复到视图默认状态

### 相关文件
- `equi/ui_equiequipmentroom.cpp` — EquipmentGraphicsView::finishPlacing()

---

## 2026-03-05 14:35 修复设备室键盘删除功能

### 改动内容
- **问题**：设备室对话框的事件过滤器 `KF` 中只处理了 `Ctrl+C`、`Ctrl+V`、`Ctrl+S`、`Ctrl+Z` 和缩放键（`+`、`-`、`0`），缺少 `Delete` 和 `Backspace` 键的处理
- **修复**：在 `mainwindow_equipmentroom.cpp:334-343` 添加 `Delete` 和 `Backspace` 键的删除逻辑
  - 按下删除键时，遍历所有选中项，推入 `DeleteItemCommand` 到撤销栈
  - 调用 `safeDeleteItem` 删除选中项
  - 更新撤销按钮状态

### 相关文件
- mainwindow_equipmentroom.cpp — 事件过滤器 KF 类添加 Delete/Backspace 处理

---

## 2026-02-27 21:05 电厂设备室视图自动适应窗口

### 改动内容
- 场景保持固定逻辑尺寸（1200x1000），设备位置不变
- 视图自动适应窗口大小（内容缩放）
- 窗口变化时自动重新适应
- 保留滚动条，窗口小于内容时可滚动查看

### 相关文件
- `mainwindow_equipmentroom.cpp` — 初始化时调用 fitInView
- `equi/ui_equiequipmentroom.cpp` — resizeEvent 中调用 fitInView

---

## 2026-02-27 10:45 优化设备室工具栏及侧边栏样式一致性

### 改动内容
- **样式隔离与修正**：
  - 为 `toolbarContainer` 和 `sidebarWidget` 设置了唯一的 `objectName`，并更新其 `setStyleSheet` 使用 ID 选择器。这防止了背景色和边框样式被子部件（如 `ElaToolButton`）错误继承，解决了下拉按钮在悬停时字体变白的问题。
- **UI 交互规范化**：
  - 移除了“分割线”和“水墨模式”下拉按钮的 `QToolButton::InstantPopup` 模式，使其行为与主界面下拉按钮保持一致（默认弹出模式）。
- **父子关系调整**：
  - 重构了 `addBtn` 工具函数及侧边栏设备按钮的创建逻辑，确保所有按钮都正确 parent 到其所属的容器（`toolbarContainer` 或 `sidebarWidget`），而非顶级对话框 `dlg`。这有助于 Qt 样式表和主题颜色的正确传播。

### 相关文件
- `mainwindow_equipmentroom.cpp` — 调整工具栏/侧边栏布局、样式及按钮初始化逻辑

---

## 2026-02-26 09:25 深度进化水墨模式：书法艺术化

### 改动内容
- **极致留白**：水墨模式背景升级为高洁的乳白色 (#FDFDFD)，呈现更加素雅的书法纸张感。
- **书法字魂**：开启水墨模式后，所有设备名称、分类框标题自动切换为**“楷体” (KaiTi)**，并自动调整布局以适应中文字体美感。
- **朱砂印章效果**：
  - 选中状态不再使用蓝色，而是采用深沉的**朱砂红 (#B0313F)**，使选中项如同宣纸上的落款印章。
  - 优化了各组件的 `paint` 函数，确保在不同模式下选中色彩及样式的即时切换。
- **状态同步系统**：重构了 `updateInkStyle` 逻辑，切换时会遍历场景内所有图形项，强制触发其字体和渲染状态的更新，实现了真正的“一键换肤”。

### 相关文件
- `equi/equipmentroom.cpp` — 实现字体动态切换及朱砂红选中渲染
- `mainwindow_equipmentroom.cpp` — 升级背景色调及全局状态更新逻辑

---


### 改动内容
- **模式化渲染**：引入了 `isInkMode` 状态控制。
  - **水墨模式**：开启后，背景变为宣纸质感，所有线条启用“手绘笔触”抖动算法，呈现写意画风格。
  - **工业模式**：关闭后，背景恢复为标准暖灰色，所有线条恢复为精确的几何直线，保持严谨感。
- **UI 交互**：在工具栏新增“水墨布局”按钮。通过下拉菜单可在“开启水墨风格”和“恢复工业风格”之间自由切换。
- **即时生效**：切换模式时，系统会自动更新背景并强制触发场景全场重绘，无需重启对话框。

### 相关文件
- `equi/equipmentroom.h` — 增加模式标志位
- `equi/equipmentroom.cpp` — 适配动态线条渲染逻辑
- `mainwindow_equipmentroom.cpp` — 添加切换按钮及背景变换逻辑

---


### 改动内容
- **多模式分割线**：为 `SegmentationLineItem` 增加了模式支持（水平、垂直、自由）。
  - **水平分割线**：端点调整时自动锁定 Y 坐标，始终保持水平。
  - **垂直分割线**：端点调整时自动锁定 X 坐标，始终保持垂直。
  - **自由分割线**：保持原有逻辑，可任意调整。
- **UI 交互优化**：将工具栏“分割线”按钮升级为**下拉菜单**模式，提供“水平分割线”、“垂直分割线”和“自由分割线”三种选项。
- **持久化与撤销系统适配**：
  - 更新了 JSON 保存与加载逻辑，确保线条模式能够正确持久化。
  - 适配了 `DeleteItemCommand`，确保撤销恢复后的线条保持其原有的锁定模式。

### 相关文件
- `equi/equipmentroom.h` — 增加 `LineMode` 枚举及成员
- `equi/equipmentroom.cpp` — 实现模式约束逻辑、保存/加载及粘贴逻辑
- `equi/undocommand.h` — 适配撤销恢复逻辑
- `mainwindow_equipmentroom.cpp` — 升级工具栏按钮为下拉菜单并连接逻辑

---


### 改动内容
- **分类框 UI 升级**：
  - **标题对齐**：分类框标题现在会自动在容器宽度内**水平居中**。
  - **按钮易用性**：将分类框内的图标按钮（+ / -）替换为明确的文字按钮（**增加** / **删除**）。
  - **点击优化**：增大了按钮的物理尺寸（36x20px），极大提升了高分辨率或快速操作下的点击准确度。
- **设备尺寸标准化**：
  - 将所有新生成设备（分类框内添加、独立添加、拖拽添加）的默认尺寸统一调整为 **80x60px**。
  - 调整了 `EquipmentBlockItem` 的内部渲染策略，确保图标在 80x60 尺寸下依然保持完美比例且不与底部文字重叠。

### 相关文件
- `equi/equipmentroom.cpp` — 修改 `CategoryBoxItem` 绘图、按钮逻辑及标题位置
- `equi/ui_equiequipmentroom.cpp` — 同步更新默认设备尺寸
- `mainwindow_equipmentroom.cpp` — 同步更新默认设备尺寸

---


### 改动内容
- **布局重构**：调整了 `EquipmentBlockItem` 的内部布局。现在设备图标固定显示在上方（占 65% 高度），设备名称文字显示在下方（占 35% 高度），模拟侧边栏工具图标的经典布局。
- **文字对齐优化**：通过 `QTextOption` 实现了文字的自动水平居中对齐，并自动计算垂直居中偏移。
- **默认尺寸调整**：将所有途径（按钮添加、分类框添加、拖拽添加）生成的设备默认高度统一提升至 70px，确保图标和文字有充足的显示空间。
- **渲染加固**：更新了 `paint` 函数，将绘图区域严格限制在项的上半部分，彻底解决了文字与图标重叠的问题。

### 相关文件
- `equi/equipmentroom.cpp` — 修改 `updateLabelPosition` 和 `paint` 逻辑
- `equi/ui_equiequipmentroom.cpp` — 调整默认生成尺寸
- `mainwindow_equipmentroom.cpp` — 调整默认生成尺寸

---


### 改动内容
- **通用图标化**：修改了设备绘制逻辑，现在所有默认类型设备及分类框内新增设备均统一显示为“机旁柜”矢量图标，增强了界面的规范感。
- **分类框视觉重塑**：
  - **配色同步**：分类框的边框、标题背景统一采用与机旁柜图标一致的深灰色（#546E7A）。
  - **文字优化**：标题文字改为白色加粗并垂直居中，提升了深色背景下的可读性。
  - **按钮精简化**：重新设计了分类框内的 "+" 和 "-" 按钮样式。
- **线条力量感增强**：将**分区线**（Partition Line）和**自由分割线**（Segmentation Line）的线宽从 2px 增加到 **4px**，使布局骨架更加醒目。
- **代码清理**：重构并精简了 `CategoryBoxItem::paint` 函数，移除了冗余和错误的绘图逻辑，解决了潜在的显示 Bug。

### 相关文件
- `equi/equipmentroom.cpp` — 修改图标绘制、分类框外观及线条宽度逻辑

---

## 2026-02-26 08:35 丰富设备室设备图标

### 改动内容
- **丰富设备室图标绘制**：
  - 为电厂设备室的所有 18 种设备类型实现了专用的矢量图标绘制逻辑。
  - 移除了原有的通用圆形占位符，现在每种设备（如发电机、变压器、断路器、隔离开关、阀门、水泵等）都拥有符合工业标准或语义化的图形展示。
  - 优化了 `drawEquipmentIcon` 函数，使用 `QPainter` 的几何绘图能力确保图标在不同缩放比例下均保持清晰。

### 相关文件
- `equi/equipmentroom.cpp` — 完善 `drawEquipmentIcon` 绘制逻辑

---


## 2026-02-26 08:27 修复主界面布局重构导致的编译错误

### 改动内容
- **修复错误**：解决了在移除全局滚动条后，由于 `mainCentralWidget` 变量定义被注释但后续引用未清理导致的编译失败。
- **清理代码**：移除了 setupUI 末尾针对已删除 `ElaScrollArea` 的冗余更新代码。

### 相关文件
- `mainwindow_ui.cpp` — 清理冗余引用并修复作用域错误

---

## 2026-02-26 08:14 优化主界面布局：移除全局滚动条

### 改动内容
- **布局重构**：按照 UI 优化建议，移除了主界面的全局 `ElaScrollArea`。
- **动态拉伸**：将 `stepsTable`（操作步骤表格）的尺寸策略改为 `Expanding`，并移除固定高度限制，使其能够随窗口高度动态拉伸，充分利用屏幕空间。
- **滚动策略**：为表格设置了 `Qt::ScrollBarAsNeeded`，确保在极端小窗口情况下依然可用。
- **层级简化**：直接将 `centralWidget` 设置为主窗口的中央部件，减少了嵌套层级。

### 相关文件
- `mainwindow_ui.cpp` — 修改 `setupUI` 中的布局逻辑

---

## 2026-02-26 07:41 更新编译安全规则

### 改动内容
- **规范化**：在 `AGENTS.md` 中增加了编译前的进程检查要求。规定在执行编译命令前，必须确认程序进程是否正在运行。如果进程被占用，必须先终止该进程，以防止由于文件锁定导致的编译失败。

### 相关文件
- `AGENTS.md` — 更新构建章节的编译注意事项

---

## 2026-02-26 07:38 更新代码改动记录规则

### 改动内容
- **规范化**：更新 `AGENTS.md` 中的要求，规定在 `CODE_CHANGES.md` 中记录改动时，时间必须精确到分钟（小时:分钟）。
- **同步更新**：同步修改了 `AGENTS.md` 的“代码改动记录”章节和“AI回复要求”章节。

### 相关文件
- `AGENTS.md` — 更新记录规则和 AI 回复要求

---

## 2026-02-26 优化设备室关闭保存提醒逻辑

### 改动内容
- **优化**：废除基于 JSON 序列化字符串比较的“变动检测”逻辑。原逻辑不仅性能较低，且由于图形项顺序或浮点精度问题，容易在未修改时也触发保存提醒。
- **实现**：在 `EquipmentRoomManager` 中引入 `isModified` 状态位。
  - 在图形项发生移动、缩放、属性修改、添加或删除等逻辑操作时，显式将 `isModified` 设为 `true`。
  - 在加载布局数据和保存布局数据成功后，将 `isModified` 重置为 `false`。
  - `CloseEventFilter` 现在直接根据 `isModified` 状态判断是否弹出保存确认框。
- **效果**：实现了类似 Word 的体验，仅在真正有未保存改动时才会询问用户，且响应速度更快更可靠。

### 相关文件
- `equi/equipmentroom.h` — `EquipmentRoomManager` 增加 `isModified` 成员
- `equi/equipmentroom.cpp` — 初始化、重置标志位，并在 `itemChange` 及双击编辑事件中设置标志
- `equi/ui_equiequipmentroom.cpp` — 在拖拽添加设备时设置标志
- `mainwindow_equipmentroom.cpp` — 在按钮操作、撤销/重做、粘贴等逻辑中设置标志；重构 `CloseEventFilter` 逻辑
- **修复键盘删除撤销逻辑**：
  - 更新 `EquipmentRoomKeyFilter`，使其在按 `Delete` 键时推入 `DeleteItemCommand`，并自动更新撤销/重做按钮的使能状态。
  - 移除 `CategoryBoxItem` 冗余的键盘删除逻辑，统一交由全局过滤器处理。
- **增强设备室交互体验**：
  - 在对话框底部新增操作信息栏（`infoLabel`），实时显示“添加设备”、“已保存”、“已撤销”等操作反馈。
  - 为设备室添加 `Ctrl+S` 保存快捷键，方便用户快速持久化布局。
  - 更新所有图形编辑动作，使其在执行时向信息栏输出具体的反馈信息。
- **修复复制粘贴崩溃问题**：
  - 将 `onEquipmentRoomClicked` 中的局部缓存变量 `copiedItems` 和 `copiedChildren` 移入全局管理器 `EquipmentRoomManager`。
  - 解决了由于局部变量生命周期结束导致的键盘事件过滤器持有悬空指针而引发的内存访问崩溃。

---

## 2026-02-25 修复设备室关闭时重复询问保存的问题（二次修复）

### 改动内容
- **问题**：上次修复将 `CloseEventFilter::m_initialState` 改为指针，但 `initialLayoutState` 本身仍是栈变量。`onEquipmentRoomClicked()` 执行到 `dlg->show()` 后函数立即返回，栈帧销毁，`CloseEventFilter` 和 `saveBtn` lambda 持有的指针均变为**悬空指针**，导致读写已释放内存，关闭时状态比较结果为随机值，始终触发询问弹框
- **修复**：将 `initialLayoutState` 改为**堆分配**（`new QString(...)`），生命周期与 `dlg` 绑定，通过 `connect(dlg, &QDialog::finished, ...)` 在对话框关闭后 delete；`saveBtn` lambda 由 `&initialLayoutState` 引用捕获改为直接值捕获指针，保存后通过 `*initialLayoutState = captureLayoutState()` 更新堆上的状态；`CloseEventFilter` 构造时直接传入指针（不再取地址）

### 相关文件
- `mainwindow_equipmentroom.cpp` 第268~276行 — `initialLayoutState` 改为堆分配并绑定生命周期
- `mainwindow_equipmentroom.cpp` 第676行 — `saveBtn` lambda 捕获方式修改
- `mainwindow_equipmentroom.cpp` 第976行 — `CloseEventFilter` 构造调用修正

---

## 2026-02-25 直接打印模式增加页数限制

### 改动内容
- 直接打印分支（`printWithExcel(false)`）原先调用 `PrintOut()` 不带任何参数，会打印模板的全部页数
- 现在在 `PrintOut()` 前增加与预览模式完全相同的分页逻辑，计算出用户实际写入内容的最后一页页码（`lastPageNumber`），并通过 `PrintOut(From, To)` 参数限制打印范围为第1页到最后一页
- 分页规则：步骤数 ≤14 → 1页；≤33 → 2页；>33 → 2 + (步骤数-33)/19 取整 + 1 页

### 相关文件
- `mainwindow_excel.cpp` 第331~351行 — 直接打印分支

## 格式说明

每次改动请按以下格式记录：

```
## [日期] 改动标题

### 改动内容
- 改动的简要描述

### 相关文件
- 改动的文件路径
```

---

## 2026-02-25 清理打印废案（QPainter自绘方案）

### 改动内容
- 删除 `print/printmanager.h` 和 `print/printmanager.cpp`（整个 print/ 目录）
  - 该模块是早期用 QPainter 自绘表格实现打印的废案，从未被主流程调用
  - 实际打印功能由 `mainwindow_excel.cpp` 中的 `printWithExcel()` 通过 WPS COM 接口实现
- 从 `Ticket_System_zero.pro` 中移除：
  - `SOURCES` 中的 `print/printmanager.cpp`
  - `HEADERS` 中的 `print/printmanager.h`
  - `INCLUDEPATH` 中的 `$$PWD/print`，并修正后续注释编号
- 从 `mainwindow_excel.cpp` 中移除废案残留的 `#include <QPainter>`（该头文件在此文件中无实际使用）

### 相关文件
- `print/printmanager.h` — 已删除
- `print/printmanager.cpp` — 已删除
- `Ticket_System_zero.pro` — 移除PrintManager相关条目
- `mainwindow_excel.cpp` — 移除无用 #include <QPainter>

---

## 2026-02-25 电厂设备室右键菜单和关闭保存提醒

### 改动内容
- 添加右键菜单功能：复制、粘贴、删除操作
- 添加布局变动检测：记录初始布局状态
- 关闭对话框时提醒用户保存：如果布局有变动，弹出保存确认对话框

### 相关文件
- mainwindow_equipmentroom.cpp - 集成右键菜单和关闭提醒功能

---

## 2026-02-25 电厂设备室撤销/重做功能

### 改动内容
- 新增撤销/重做命令系统（基于命令模式）
- 支持添加设备、添加分区线、添加分割线、添加标签、添加分类框、删除项目等操作的撤销/重做
- 添加工具栏撤销/重做按钮
- 添加键盘快捷键支持（Ctrl+Z 撤销，Ctrl+Y 重做）
- 命令栈限制为50条记录

### 相关文件
- equi/undocommand.h - 新建撤销/重做命令系统头文件
- equi/undocommand.cpp - （注：内联在头文件中）
- mainwindow_equipmentroom.cpp - 集成撤销/重做功能到设备室对话框
- Ticket_System_zero.pro - 添加 undocommand.h 到 HEADERS
- AGENTS.md - 添加AI回复要求（使用中文分析回答）

---

## 2026-02-24 项目初始化

### 改动内容
- 项目创建：电力操作票管理系统
- 使用 Qt 5.15.2 + ElaWidgetTools + QXlsx
- 实现操作票的创建、编辑、打印、导出功能
- 实现票库管理（历史票/标准票）
- 实现电厂设备室功能

### 相关文件
- mainwindow.cpp/h - 主窗口
- operationticket/ - 操作票数据模型
- equi/ - 设备管理模块
- logger/ - 日志模块

---

## 2026-02-24 设备信息对话框优化

### 改动内容
- 将内联的设备信息编辑对话框代码抽取为独立的 `EquipmentInfoDialog` 类
- 添加缺失的头文件引用（QMessageBox）
- 修复编译错误：析构函数添加 virtual 关键字、删除重复代码
- 修复链接错误：在 .pro 文件中添加 equipmentinfodialog.h 到 HEADERS

### 相关文件
- equi/equipmentinfodialog.h - 新建对话框头文件
- equi/equipmentinfodialog.cpp - 新建对话框实现文件
- equi/equipmentroom.cpp - 删除内联的对话框代码
- Ticket_System_zero.pro - 添加新头文件到 HEADERS

---

## 2026-02-25 架构优化 - 模块化重构

### 改动内容
- 创建 PersonnelManager 人员管理器 - 封装人员数据加载/保存
- 创建 SettingsManager 设置管理器 - 封装主题和配置管理
- 创建 TicketManager 票务管理器 - 封装票面数据操作
- 创建 PrintManager 打印管理器 - 封装打印/预览功能
- 集成 PersonnelManager 到 MainWindow - 替换原有人员数据管理
- 为 mainwindow_excel.cpp 添加分区域注释 - 改善代码可读性

### 相关文件
- personnel/personnelmanager.h/cpp - 新建
- settings/settingsmanager.h/cpp - 新建
- ticket/ticketmanager.h/cpp - 新建
- print/printmanager.h/cpp - 新建
- mainwindow.h/cpp - 添加管理器成员和集成代码
- mainwindow_ui.cpp - 更新使用 PersonnelManager
- mainwindow_ticketlibrary.cpp - 更新使用 PersonnelManager
- mainwindow_excel.cpp - 添加分区注释
- Ticket_System_zero.pro - 添加新模块路径

---

## 2026-02-25 修复 - 人员数据加载问题

### 改动内容
- 修复 PersonnelManager::loadFromFile() 解析格式不匹配问题
- 原代码只支持 "发令单位:" 格式，设置保存格式为 "一值:" 导致无法加载
- 更新解析逻辑支持多种格式：简单格式、发令单位格式、等号格式

### 相关文件
- personnel/personnelmanager.cpp - 修复 loadFromFile 解析逻辑
