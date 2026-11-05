# 电力操作票管理系统（Ticket System）

基于 **Qt 5.15.2 + C++17** 的 Windows 桌面端电力操作票（倒闸操作票）辅助开票软件。支持操作任务分类、步骤编辑与分页、Excel 导入导出、打印预览、票库管理（历史票 / 典型票）、标示牌统计，以及电厂设备室的图形化布局。

> 适用于水电站/变电站运行值班人员编制、打印、归档倒闸操作票。

## 功能

- **操作票编辑**：票面信息、两级操作任务（设备分类 → 任务）、操作步骤增删改、分页（每页 14 行）、拖拽换行、批量插入、删除与恢复
- **检查**：步骤句号、设备双重名称、书写规范检查
- **标示牌统计**：按"需要携带去现场悬挂"的口径统计 5 类标示牌，自动排除"收回/拆除"步骤
- **票库**：历史票（按"值"分组）/ 典型票，列表浏览、搜索、收藏置顶、删除、重命名、导出到桌面
- **Excel**：基于模板导出 `.xlsx`、从 Excel / 文本导入、打印与打印预览（调用 WPS / Excel COM，只打印实际用到的页）
- **电厂设备室**：设备方块、文字标签、分区线、自由分割线、分类框（子设备自动排列）、缩放、撤销/重做、JSON 持久化
- **其他**：亮/暗主题、人员名单（按值）、设备双重名称、操作术语查询

## 截图

| 主界面 | 票库 |
|---|---|
| ![主界面](docs/images/main-window.png) | ![票库](docs/images/ticket-library.png) |

| 标示牌统计 | 电厂设备室 |
|---|---|
| ![统计](docs/images/statistics.png) | ![设备室](docs/images/equipment-room.png) |

## 运行环境

| 项目 | 要求 |
|---|---|
| 系统 | Windows 10 及以上（64 位） |
| 编译 | Qt 5.15.2 MinGW 8.1 64-bit + C++17 |
| 打印 | Microsoft Excel 或 WPS Office（仅打印/预览时需要） |

## 编译

```bat
:: 在 Ticket_System_zero 目录下
qmake Ticket_System_zero.pro -spec win32-g++ CONFIG+=release
mingw32-make -f Makefile.Release
```

- Qt 默认路径为 `D:/qt/5.15.2/mingw81_64`，可用环境变量 `QTDIR` 覆盖：
  ```bat
  set QTDIR=D:\Qt\5.15.2\mingw81_64
  ```
- 第三方库已内嵌在 `third_party/`（ElaWidgetTools、QXlsx），无需另外下载。

## 打包发布

```bat
windeployqt --release --compiler-runtime --dir dist\Ticket_System_zero dist\Ticket_System_zero\Ticket_System_zero.exe
```

然后把以下目录复制到 `dist\Ticket_System_zero\`：

```
resource\      # 空白操作票模板、受令人、设备双重名称、操作术语
tasks\         # 操作任务步骤（分类子目录）
票库\          # 历史票 / 典型票
image\         # 图标
```

> 注意：`tasks\` 与 `票库\` 在运行时会写入文件，**请放在可写目录**（不要放 `C:\Program Files`）。

## 日志

程序启动后在 **exe 同目录的 `logs\ticket_system_log.txt`** 写入日志（UTF-8）。若程序目录不可写（如装在 Program Files），会自动改写到 `%APPDATA%\...\logs\`。

## 目录结构

```
Ticket_System/
├─ Ticket_System_zero/        # 主工程
│  ├─ mainwindow*.cpp/.h      # 主窗口（按功能拆分：UI/步骤/Excel/票库/设备室）
│  ├─ equi/                   # 电厂设备室（图形项、命令、持久化）
│  ├─ operationticket/        # 操作票数据模型、任务步骤读取
│  ├─ ticket/                 # 票务管理封装
│  ├─ personnel/              # 人员名单
│  ├─ settings/               # 设置
│  ├─ stats/                  # 标示牌统计
│  ├─ excel/                  # Excel 模板版式探测
│  ├─ logger/                 # 日志
│  ├─ resource/               # 模板与数据文件（示例）
│  ├─ tasks/                  # 操作任务步骤
│  └─ 票库/                   # 历史票 / 典型票
├─ third_party/               # 内嵌第三方库（MIT）
│  ├─ ElaWidgetTools/
│  └─ QXlsx/
├─ docs/images/               # 截图
├─ AGENTS.md                  # 开发说明（模块、构建、代码规范）
└─ LICENSE
```

## 第三方组件

| 组件 | 用途 | 许可证 |
|---|---|---|
| [ElaWidgetTools](https://github.com/Liniyous/ElaWidgetTools) | 现代化 Qt UI 组件与主题 | MIT |
| [QXlsx](https://github.com/j2doll/QXlsx) | 读写 `.xlsx`（不依赖 Office） | MIT |
| Qt 5.15.2 | GUI 框架 | LGPLv3 / 商业许可 |

## 已知限制

- 打印区域只在程序内的"打印/打印预览"中生效；直接双击导出的 `.xlsx` 用 Excel 打印时，模板里未使用的页仍会输出（QXlsx 不支持写打印区域）。
- 分类框内的设备为自动排列，不支持单独拖动位置。
- Excel 模板版式（页首行、每页行数）目前仍有一部分常量写在代码里，模板大改时需要同步调整。

## 许可证

本项目代码采用 [MIT License](LICENSE)。第三方组件遵循各自许可证（见 `third_party/*/LICENSE`）。

---

作者：**Tom** — *for freedom and devotion!*
