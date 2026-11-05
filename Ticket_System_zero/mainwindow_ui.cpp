/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
#include "mainwindow.h"
// UI相关函数实现

// ElaWidgetTools组件头文件已在mainwindow.h中包含
#include "ElaTheme.h"
#define eTheme ElaTheme::getInstance()
#include "ElaIcon.h"
#define eIcon ElaIcon::getInstance()

#include "equi/equipmentroom.h"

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
#include <QGraphicsView>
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
#include <QGraphicsDropShadowEffect>
#include <QPropertyAnimation>
#include <QEasingCurve>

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
#include <QTabWidget>
#include <QPushButton>
#include <QTimeEdit>
#include <QTime>
#include <QCheckBox>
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
#include <QThread>
#include <QToolButton>
#include <QStringListModel>
#include <QScreen>
#include <QPixmap>
#include <QDataStream>
#include <memory>
#include <algorithm>

// 操作任务配置
#include "operationticket/operationticket.h"

// 前向声明
class MainWindow;

// 自定义ItemDelegate，支持多行编辑和Enter键自动添加句号并跳转到下一行
class MultiLineItemDelegate : public QStyledItemDelegate
{
public:
    explicit MultiLineItemDelegate(QTableWidget *table, MainWindow *mainWindow, QObject *parent = nullptr) 
        : QStyledItemDelegate(parent), tableWidget(table), mainWindowPtr(mainWindow) {}
    
    QWidget* createEditor(QWidget *parent, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        Q_UNUSED(option);
        QPlainTextEdit *editor = new QPlainTextEdit(parent);
        // 设置字体
        QFont font("SimSun", 12);
        font.setBold(true);
        editor->setFont(font);
        
        // 保存当前行号和列号，以便Enter键跳转
        int currentRow = index.row();
        
        // 安装自定义事件过滤器（在createEditor中创建，由editor管理生命周期）
        EnterKeyFilter *filter = new EnterKeyFilter(editor, tableWidget, currentRow, mainWindowPtr, editor);
        editor->installEventFilter(filter);
        
        return editor;
    }
    
private:
    QTableWidget *tableWidget;
    MainWindow *mainWindowPtr;
    
    void setEditorData(QWidget *editor, const QModelIndex &index) const override
    {
        QPlainTextEdit *textEdit = qobject_cast<QPlainTextEdit*>(editor);
        if (textEdit) {
            QString text = index.data(Qt::EditRole).toString();
            textEdit->setPlainText(text);
            // 不设置光标位置，让Qt默认将光标放在文本开头
            // 用户可以通过鼠标点击或方向键移动光标到任意位置
        }
    }
    
    void setModelData(QWidget *editor, QAbstractItemModel *model, const QModelIndex &index) const override
    {
        QPlainTextEdit *textEdit = qobject_cast<QPlainTextEdit*>(editor);
        if (textEdit) {
            model->setData(index, textEdit->toPlainText(), Qt::EditRole);
        }
    }
    
    void updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option, const QModelIndex &index) const override
    {
        Q_UNUSED(index);
        // 设置编辑器大小，使用表格行的实际高度
        QRect rect = option.rect;
        // 编辑器高度与表格行高一致，不额外增加高度
        editor->setGeometry(rect);
    }
    
private:
    // 事件过滤器类，用于处理Enter键
    class EnterKeyFilter : public QObject
    {
    public:
        explicit EnterKeyFilter(QPlainTextEdit *editor, QTableWidget *table, int row, MainWindow *mainWindow, QObject *parent = nullptr)
            : QObject(parent), textEditor(editor), tableWidget(table), currentRow(row), mainWindowPtr(mainWindow) {}
        
        bool eventFilter(QObject *obj, QEvent *event) override
        {
            if (obj == textEditor && event->type() == QEvent::KeyPress) {
                QKeyEvent *keyEvent = static_cast<QKeyEvent*>(event);
                
                if (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter) {
                    // 检查指针有效性
                    if (!textEditor || !tableWidget) {
                        return false;
                    }
                    
                    // 获取当前光标位置和文本
                    QTextCursor cursor = textEditor->textCursor();
                    QString allText = textEditor->toPlainText();
                    
                    // 获取当前光标所在行的文本（从行首到光标位置）
                    QTextBlock block = cursor.block();
                    int blockStart = block.position();
                    int pos = cursor.position();
                    int relativePos = pos - blockStart;
                    QString lineText = block.text().left(relativePos);
                    
                    // 检查当前行末尾是否有句号（中文句号"。"或英文句号"."）
                    QString trimmedLine = lineText.trimmed();
                    if (!trimmedLine.isEmpty() && !trimmedLine.endsWith("。") && !trimmedLine.endsWith(".")) {
                        // 没有句号，添加中文句号到当前光标位置
                        cursor.insertText("。");
                        allText = textEditor->toPlainText();  // 重新获取添加句号后的文本
                    }
                    
                    // 检查currentRow是否有效
                    if (currentRow < 0 || currentRow >= tableWidget->rowCount()) {
                        return false;
                    }
                    
                    // 提交当前编辑数据
                    QModelIndex index = tableWidget->model()->index(currentRow, 1);
                    if (!index.isValid()) {
                        return false;
                    }
                    
                    tableWidget->model()->setData(index, allText, Qt::EditRole);
                    
                    // 关闭当前编辑器并跳转到下一行或翻页
                    // 使用QTimer延迟执行，确保数据已提交、cellChanged信号处理完成、编辑器已关闭
                    // 保存当前值到局部变量，避免在lambda中访问可能被销毁的对象
                    QTableWidget *table = tableWidget;
                    int row = currentRow;
                    QPlainTextEdit *editor = textEditor;
                    MainWindow *mainWin = mainWindowPtr;
                    
                    // 关键修复：增加延迟时间，确保cellChanged信号处理完成（可能调用updateStepsTable）
                    // 延迟200ms，确保表格状态完全稳定
                    QTimer::singleShot(10, [table, row, editor, mainWin]() {
                        if (!table || !mainWin) {
                            return;
                        }
                        
                        // 重新检查表格状态，因为updateStepsTable可能已经重新创建了表格
                        if (row < 0 || row >= table->rowCount()) {
                            return;
                        }
                        
                        // 移动到下一行（操作项目列，索引1）
                        int nextRow = row + 1;
                        
                        // 如果下一行超出当前页（14行），则翻页
                        if (nextRow >= 14) {
                            // 翻到下一页
                            mainWin->navigateToNextPageAndEditFirstRow(table);
                        } else if (nextRow < table->rowCount()) {
                            // 选中并开始编辑下一行的操作项目列
                            // 关键修复：重新获取index，因为表格可能已经被重新创建
                            QModelIndex nextIndex = table->model()->index(nextRow, 1);
                            if (nextIndex.isValid()) {
                                // 确保item存在且可编辑
                                QTableWidgetItem *item = table->item(nextRow, 1);
                                if (!item) {
                                    // 如果item不存在，创建一个
                                    item = new QTableWidgetItem();
                                    item->setTextAlignment(Qt::AlignVCenter | Qt::AlignLeft);
                                    item->setFlags(item->flags() | Qt::ItemIsEditable);
                                    QFont descFont("SimSun", 12);
                                    descFont.setBold(true);
                                    item->setFont(descFont);
                                    item->setForeground(QBrush(QColor("#2c3e50")));
                                    table->setItem(nextRow, 1, item);
                                }
                                // 确保item可编辑
                                if (item->flags() & Qt::ItemIsEditable) {
                                    table->selectRow(nextRow);
                                    table->setCurrentIndex(nextIndex);
                                    // 再次延迟调用edit，确保表格状态完全稳定
                                    QTimer::singleShot(100, [table, nextRow]() {
                                        if (table && nextRow >= 0 && nextRow < table->rowCount()) {
                                            // 再次重新获取index和item，确保有效性
                                            QModelIndex idx = table->model()->index(nextRow, 1);
                                            if (idx.isValid()) {
                                                QTableWidgetItem *itm = table->item(nextRow, 1);
                                                if (itm && (itm->flags() & Qt::ItemIsEditable)) {
                                                    table->edit(idx);
                                                }
                                            }
                                        }
                                    });
                                }
                            }
                        }
                    });
                    
                    // 让编辑器失去焦点，这会自动触发编辑提交和关闭
                    if (editor) {
                        editor->clearFocus();
                    }
                    
                    return true;  // 事件已处理，阻止默认行为
                }
            }
            return QObject::eventFilter(obj, event);
        }
        
    private:
        QPlainTextEdit *textEditor;
        QTableWidget *tableWidget;
        int currentRow;
        MainWindow *mainWindowPtr;
    };
};

void MainWindow::setupUI()
{
    // 标题从设置中读取并持久化（未设置时使用默认）
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, "TicketSystem", "TicketSystem");
    const QString defaultTitle = QString::fromUtf8("电力操作票管理系统 V1.0");
    QString mainTitle = settings.value("mainTitle", defaultTitle).toString();
    QString windowTitle = settings.value("windowTitle", defaultTitle).toString();
    if (mainTitle.isEmpty()) mainTitle = defaultTitle;
    if (windowTitle.isEmpty()) windowTitle = defaultTitle;
    setWindowTitle(windowTitle);
    
    // 设置窗口的初始大小（840×810，与 main.cpp 中的尺寸保持一致）
    int windowHeight = 810;
    int windowWidth = 840;
    
    
    resize(windowWidth, windowHeight);
    
    // 设置一个合理的最小大小，允许用户调整窗口大小
    // 最小宽度和高度设置得较小，让用户可以自由调整
    setMinimumSize(600, 500);
    
    // 设置主窗口背景色为WindowBase主题色，确保间距区域在暗色主题下显示为黑色
    QColor mainWindowBaseColor = ElaThemeColor(eTheme->getThemeMode(), WindowBase);
    QString mainWindowStyle = QString("QMainWindow { background-color: %1 !important; }").arg(mainWindowBaseColor.name());
    setStyleSheet(mainWindowStyle);
    setAutoFillBackground(true);
    QPalette mainPalette = palette();
    mainPalette.setColor(QPalette::Window, mainWindowBaseColor);
    mainPalette.setColor(QPalette::Base, mainWindowBaseColor);
    setPalette(mainPalette);

    // 设置窗口图标：使用 image/icon.png，按相对路径向上查找（打包后 exe 可能在子目录）
    QStringList iconPaths;
    const QString appDir = QApplication::applicationDirPath();
    const QString curPath = QDir::currentPath();
    for (int up = 0; up <= 6; up++) {
        QString base = appDir;
        for (int i = 0; i < up; i++) base = QDir(base).filePath("..");
        iconPaths << QDir::cleanPath(QDir(base).filePath("image/icon.png"));
    }
    for (int up = 0; up <= 3; up++) {
        QString base = curPath;
        for (int i = 0; i < up; i++) base = QDir(base).filePath("..");
        iconPaths << QDir::cleanPath(QDir(base).filePath("image/icon.png"));
    }
    for (const QString &path : iconPaths) {
        if (QFile::exists(path)) {
            QIcon icon(path);
            if (!icon.isNull()) {
                setWindowIcon(icon);
                break;
            }
        }
    }

    // 创建中央滚动区域
    scrollAreaPtr = new ElaScrollArea(this);
    scrollAreaPtr->setWidgetResizable(true);
    scrollAreaPtr->setFrameShape(QFrame::NoFrame);
    // 设置 ElaScrollArea 的背景色为 WindowBase 主题色，使用 !important 确保优先级
    QColor scrollAreaBgColor = ElaThemeColor(eTheme->getThemeMode(), WindowBase);
    scrollAreaPtr->setStyleSheet(QString("#ElaScrollArea{background-color:%1 !important;border:0px;}").arg(scrollAreaBgColor.name()));
    ElaScrollArea *scrollArea = scrollAreaPtr;

    QWidget *centralWidget = new QWidget();
    centralWidget->setObjectName("centralwidget");
    // 使用 ElaWidgetTools 主题色设置背景
    QColor windowBaseColor = ElaThemeColor(eTheme->getThemeMode(), WindowBase);
    // QWidget 默认透明，需要使用样式表强制显示背景，使用 !important 确保优先级
    QString centralWidgetStyle = QString("QWidget#centralwidget { background-color: %1 !important; }").arg(windowBaseColor.name());
    centralWidget->setStyleSheet(centralWidgetStyle);
    centralWidget->setAutoFillBackground(true);
    QPalette palette = centralWidget->palette();
    palette.setColor(QPalette::Window, windowBaseColor);
    palette.setColor(QPalette::Base, windowBaseColor);
    centralWidget->setPalette(palette);
    // 移除强制更新，避免窗口在构建时显示
    // centralWidget->update();
    // centralWidget->repaint();
    QVBoxLayout *mainLayout = new QVBoxLayout(centralWidget);
    mainLayout->setSpacing(1);
    mainLayout->setContentsMargins(10, 10, 10, 10);

    contentWidgetPtr = new QWidget();
    contentWidgetPtr->setObjectName("contentWidget");
    // 使用 ElaWidgetTools 主题色设置背景
    QColor contentWindowColor = ElaThemeColor(eTheme->getThemeMode(), WindowBase);
    // QWidget 默认透明，需要使用样式表强制显示背景，使用 !important 确保优先级
    QString contentWidgetStyle = QString("QWidget#contentWidget { background-color: %1 !important; }").arg(contentWindowColor.name());
    contentWidgetPtr->setStyleSheet(contentWidgetStyle);
    contentWidgetPtr->setAutoFillBackground(true);
    QPalette contentPalette = contentWidgetPtr->palette();
    contentPalette.setColor(QPalette::Window, contentWindowColor);
    contentPalette.setColor(QPalette::Base, contentWindowColor);
    contentWidgetPtr->setPalette(contentPalette);
    // 移除强制更新，避免窗口在构建时显示
    // contentWidgetPtr->update();
    // contentWidgetPtr->repaint();
    QVBoxLayout *contentLayout = new QVBoxLayout(contentWidgetPtr);
    contentLayout->setSpacing(5);
    contentLayout->setContentsMargins(0, 0, 0, 0);

    // ============ 标题区域 ============
    QWidget *headerWidget = new QWidget();
    headerWidget->setObjectName("headerWidget");  // 设置objectName以便在主题切换时查找
    // 使用 ElaWidgetTools 主题色设置背景
    QColor headerWindowColor = ElaThemeColor(eTheme->getThemeMode(), WindowBase);
    // QWidget 默认透明，需要使用样式表强制显示背景，使用 !important 确保优先级
    QString headerWidgetStyle = QString("QWidget { background-color: %1 !important; }").arg(headerWindowColor.name());
    headerWidget->setStyleSheet(headerWidgetStyle);
    headerWidget->setAutoFillBackground(true);
    QPalette headerPalette = headerWidget->palette();
    headerPalette.setColor(QPalette::Window, headerWindowColor);
    headerPalette.setColor(QPalette::Base, headerWindowColor);
    headerWidget->setPalette(headerPalette);
    // 移除强制更新，避免窗口在构建时显示
    // headerWidget->update();
    // headerWidget->repaint();
    QVBoxLayout *headerLayout = new QVBoxLayout(headerWidget);
    headerLayout->setContentsMargins(0, 10, 0, 10);
    headerLayout->setSpacing(5);

    // 标题居中，添加电力图标（图标在两边，大小与文字一致）
    QHBoxLayout *titleLayout = new QHBoxLayout();
    titleLayout->setAlignment(Qt::AlignCenter);
    titleLayout->setSpacing(10);  // 图标和文字之间的间距
    
    // 添加电力图标（闪电）- 左侧，大小与文字一致（24px）
    ElaToolButton *powerIcon = new ElaToolButton(this);
    powerIcon->setElaIcon(ElaIconType::BoltLightning, 24);  // 24px大小，与文字一致
    powerIcon->setEnabled(false);  // 禁用点击
    powerIcon->setToolTip("电力操作票管理系统");
    powerIcon->setFixedSize(28, 28);  // 固定按钮大小，避免影响布局
    titleLayout->addStretch();  // 左侧弹性空间
    titleLayout->addWidget(powerIcon);
    
    mainTitleLabel = new ElaText(mainTitle, this);
    mainTitleLabel->setAlignment(Qt::AlignCenter);
    mainTitleLabel->setTextPixelSize(24);  // 减小字体大小以适应窗口宽度（从28px改为24px）
    QFont titleFont = mainTitleLabel->font();
    titleFont.setBold(true);
    mainTitleLabel->setFont(titleFont);
    mainTitleLabel->setWordWrap(false);
    mainTitleLabel->setIsWrapAnywhere(false);
    mainTitleLabel->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    titleLayout->addWidget(mainTitleLabel);
    
    // 添加操作票图标（剪贴板）- 右侧，大小与文字一致（24px）
    ElaToolButton *ticketIcon = new ElaToolButton(this);
    ticketIcon->setElaIcon(ElaIconType::ClipboardListCheck, 24);  // 24px大小，与文字一致
    ticketIcon->setEnabled(false);  // 禁用点击
    ticketIcon->setToolTip("操作票");
    ticketIcon->setFixedSize(28, 28);  // 固定按钮大小，避免影响布局
    titleLayout->addWidget(ticketIcon);
    titleLayout->addStretch();  // 右侧弹性空间

    // 编号行（删除盖章处）
    QHBoxLayout *numberLayout = new QHBoxLayout();
    ElaText *numberLabel = new ElaText("编号:", this);
    numberLabel->setTextPixelSize(14);
    // 注意：ElaLineEdit 构造函数内部会调用 setVisible(true)，
    // 若不指定父对象，它会在被加入布局前以顶层小窗口的形式短暂闪现（启动闪烁）。
    ticketNumberEdit = new ElaLineEdit(headerWidget);
    ticketNumberEdit->setPlaceholderText("请输入编号");
    ticketNumberEdit->setMinimumWidth(200);
    ticketNumberEdit->setMaximumWidth(200);  // 限制输入框宽度，为右侧文字留出空间
    numberLayout->addWidget(numberLabel);
    numberLayout->addWidget(ticketNumberEdit);
    
    // 在编号输入框右边显示开发者署名
    ElaText *dedicationText = new ElaText(QString::fromUtf8("开发者：Tom，for freedom and devotion！"), this);
    dedicationText->setTextPixelSize(12);
    dedicationText->setAlignment(Qt::AlignRight | Qt::AlignVCenter);  // 右对齐
    QFont dedicationFont = dedicationText->font();
    // dedicationFont.setItalic(true);  // 设置为斜体，更美观
    dedicationText->setFont(dedicationFont);
    dedicationText->setWordWrap(false);  // 禁用换行
    dedicationText->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);  // 允许水平方向扩展
    numberLayout->addWidget(dedicationText, 1);  // 使用拉伸因子，让文字区域占据剩余空间
    numberLayout->addStretch(0);  // 移除最后的stretch，因为dedicationText已经会拉伸

    // 编号与基本信息之间：设置按钮（靠左）
    QHBoxLayout *settingsRowLayout = new QHBoxLayout();
    ElaToolButton *settingsBtn = new ElaToolButton(this);
    settingsBtn->setText(QString::fromUtf8("设置"));
    settingsBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);  // 图标在左、文字在右，与检查按钮一致
    settingsBtn->setElaIcon(ElaIconType::Gear, 18);
    settingsBtn->setToolTip(QString::fromUtf8("标题与发令单位/发令人/受令人设置"));
    settingsBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    connect(settingsBtn, &ElaToolButton::clicked, this, &MainWindow::onSettingsClicked);
    settingsRowLayout->addWidget(settingsBtn);

    // 电厂设备室按钮（紧挨设置按钮右边）
    equipmentRoomBtn = new ElaToolButton(this);
    equipmentRoomBtn->setText(QString::fromUtf8("电厂设备室"));
    equipmentRoomBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    equipmentRoomBtn->setElaIcon(ElaIconType::Industry, 18);
    equipmentRoomBtn->setToolTip(QString::fromUtf8("查看和管理电厂设备室布局"));
    equipmentRoomBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    connect(equipmentRoomBtn, &ElaToolButton::clicked, this, &MainWindow::onEquipmentRoomClicked);
    settingsRowLayout->addWidget(equipmentRoomBtn);

    settingsRowLayout->addStretch();  // 右侧弹性空间，使按钮靠左

    headerLayout->addLayout(titleLayout);
    headerLayout->addLayout(numberLayout);
    headerLayout->addLayout(settingsRowLayout);  // 编号与基本信息之间：设置按钮

    // 标题区域占 1/5 的空间（拉伸因子1）
    contentLayout->addWidget(headerWidget, 1);

    // ============ 基本信息区域 ============
    QGroupBox *infoGroup = new QGroupBox("基本信息");
    // 使用 ElaWidgetTools 主题色设置背景
    QColor infoBaseColor = ElaThemeColor(eTheme->getThemeMode(), BasicBase);
    QColor infoTextColor = ElaThemeColor(eTheme->getThemeMode(), BasicText);
    // QGroupBox 需要使用样式表来设置背景和文本颜色，使用 !important 确保优先级
    QColor infoBorderColor = ElaThemeColor(eTheme->getThemeMode(), BasicBorder);
    QString infoGroupStyle = QString(
        "QGroupBox { background-color: %1 !important; color: %2 !important; border: 1px solid %3 !important; border-radius: 4px; margin-top: 10px; padding-top: 10px; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 5px; }"
    ).arg(infoBaseColor.name()).arg(infoTextColor.name()).arg(infoBorderColor.name());
    infoGroup->setStyleSheet(infoGroupStyle);
    infoGroup->setAutoFillBackground(true);
    QPalette infoPalette = infoGroup->palette();
    infoPalette.setColor(QPalette::Window, infoBaseColor);
    infoPalette.setColor(QPalette::Base, infoBaseColor);
    infoPalette.setColor(QPalette::Text, infoTextColor);
    infoGroup->setPalette(infoPalette);
    // 强制更新
    infoGroup->update();
    infoGroup->repaint();
    QGridLayout *infoLayout = new QGridLayout(infoGroup);
    infoLayout->setSpacing(10);
    infoLayout->setContentsMargins(15, 15, 15, 15);

    // 发令单位（改为下拉框，选项由 受令人.txt 动态加载，有多少个值就显示多少个）
    ElaText *issuingUnitLabel = new ElaText("发令单位:", this);
    issuingUnitLabel->setTextPixelSize(12);  // 设置合适的字体大小
    infoLayout->addWidget(issuingUnitLabel, 0, 0);
    issuingUnitEdit = new ElaComboBox();
    // 不在此处写死选项，由 loadPersonnelData() 后根据 personnelKeyOrder 填充
    issuingUnitEdit->setEditable(false);
    issuingUnitEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    issuingUnitEdit->setCurrentIndex(-1);  // 默认不选中任何项，显示为空
    infoLayout->addWidget(issuingUnitEdit, 0, 1);

    // 发令人
    ElaText *issuerLabel = new ElaText("发令人:", this);
    issuerLabel->setTextPixelSize(12);  // 设置合适的字体大小
    infoLayout->addWidget(issuerLabel, 0, 2);
    issuerEdit = new ElaComboBox();
    issuerEdit->setEditable(false);
    issuerEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    issuerEdit->setCurrentIndex(-1);  // 默认不选中任何项，显示为空
    infoLayout->addWidget(issuerEdit, 0, 3);

    // 受令人
    ElaText *recipientLabel = new ElaText("受令人:", this);
    recipientLabel->setTextPixelSize(12);  // 设置合适的字体大小
    infoLayout->addWidget(recipientLabel, 1, 0);
    recipientEdit = new ElaComboBox();
    recipientEdit->setEditable(false);
    recipientEdit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    recipientEdit->setCurrentIndex(-1);  // 默认不选中任何项，显示为空
    infoLayout->addWidget(recipientEdit, 1, 1);

    // 受令时间 - 使用 ElaCalendarPicker + QTimeEdit 组合
    ElaText *orderTimeLabel = new ElaText("受令时间:", this);
    orderTimeLabel->setTextPixelSize(12);  // 设置合适的字体大小
    infoLayout->addWidget(orderTimeLabel, 1, 2);
    orderTimeWidget = new QWidget(this);
    QHBoxLayout *orderTimeLayout = new QHBoxLayout(orderTimeWidget);
    orderTimeLayout->setContentsMargins(0, 0, 0, 0);
    orderTimeLayout->setSpacing(5);
    
    orderDatePicker = new ElaCalendarPicker(orderTimeWidget);
    // 默认时间设置为当前时间（方便用户使用），但标志变量为 false，表示用户未修改过
    QDateTime currentDateTime = QDateTime::currentDateTime();
    // 在信号连接之前设置默认时间，所以不需要 blockSignals，但为了保险起见还是加上
    orderDatePicker->blockSignals(true);
    orderDatePicker->setSelectedDate(currentDateTime.date());
    orderDatePicker->blockSignals(false);
    
    orderTimePicker = new QTimeEdit(orderTimeWidget);
    orderTimePicker->setDisplayFormat("hh时mm分");
    orderTimePicker->blockSignals(true);
    orderTimePicker->setTime(currentDateTime.time());
    orderTimePicker->blockSignals(false);
    orderTimePicker->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    
    orderTimeLayout->addWidget(orderDatePicker);
    orderTimeLayout->addWidget(orderTimePicker);
    infoLayout->addWidget(orderTimeWidget, 1, 3);

    // 操作开始时间 - 使用 ElaCalendarPicker + QTimeEdit 组合
    ElaText *operationStartTimeLabel = new ElaText("操作开始时间:", this);
    operationStartTimeLabel->setTextPixelSize(12);  // 设置合适的字体大小
    infoLayout->addWidget(operationStartTimeLabel, 2, 0);
    operationStartTimeWidget = new QWidget(this);
    QHBoxLayout *operationStartTimeLayout = new QHBoxLayout(operationStartTimeWidget);
    operationStartTimeLayout->setContentsMargins(0, 0, 0, 0);
    operationStartTimeLayout->setSpacing(5);
    
    operationStartDatePicker = new ElaCalendarPicker(operationStartTimeWidget);
    // 默认时间设置为当前时间（方便用户使用），但标志变量为 false，表示用户未修改过
    operationStartDatePicker->blockSignals(true);
    operationStartDatePicker->setSelectedDate(currentDateTime.date());
    operationStartDatePicker->blockSignals(false);
    
    operationStartTimePicker = new QTimeEdit(operationStartTimeWidget);
    operationStartTimePicker->setDisplayFormat("hh时mm分");
    operationStartTimePicker->blockSignals(true);
    operationStartTimePicker->setTime(currentDateTime.time());
    operationStartTimePicker->blockSignals(false);
    operationStartTimePicker->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    
    operationStartTimeLayout->addWidget(operationStartDatePicker);
    operationStartTimeLayout->addWidget(operationStartTimePicker);
    infoLayout->addWidget(operationStartTimeWidget, 2, 1);

    // 操作结束时间 - 使用 ElaCalendarPicker + QTimeEdit 组合
    ElaText *operationEndTimeLabel = new ElaText("操作结束时间:", this);
    operationEndTimeLabel->setTextPixelSize(12);  // 设置合适的字体大小
    infoLayout->addWidget(operationEndTimeLabel, 2, 2);
    operationEndTimeWidget = new QWidget(this);
    QHBoxLayout *operationEndTimeLayout = new QHBoxLayout(operationEndTimeWidget);
    operationEndTimeLayout->setContentsMargins(0, 0, 0, 0);
    operationEndTimeLayout->setSpacing(5);
    
    operationEndDatePicker = new ElaCalendarPicker(operationEndTimeWidget);
    // 默认时间设置为当前时间（方便用户使用），但标志变量为 false，表示用户未修改过
    operationEndDatePicker->blockSignals(true);
    operationEndDatePicker->setSelectedDate(currentDateTime.date());
    operationEndDatePicker->blockSignals(false);
    
    operationEndTimePicker = new QTimeEdit(operationEndTimeWidget);
    operationEndTimePicker->setDisplayFormat("hh时mm分");
    operationEndTimePicker->blockSignals(true);
    operationEndTimePicker->setTime(currentDateTime.time());
    operationEndTimePicker->blockSignals(false);
    operationEndTimePicker->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    
    operationEndTimeLayout->addWidget(operationEndDatePicker);
    operationEndTimeLayout->addWidget(operationEndTimePicker);
    infoLayout->addWidget(operationEndTimeWidget, 2, 3);

    // 连接时间控件的信号，跟踪用户是否修改过时间
    // 注意：默认时间现在是当前时间，但标志变量初始化为 false
    // 只要用户修改了日期或时间（无论改成什么值），就设置标志为 true
    if (orderDatePicker) {
        connect(orderDatePicker, &ElaCalendarPicker::selectedDateChanged, this, [this](const QDate &date) {
            // 用户修改了日期，设置标志为 true
            orderTimeModifiedByUser = true;
        });
    }
    if (orderTimePicker) {
        connect(orderTimePicker, &QTimeEdit::timeChanged, this, [this](const QTime &time) {
            // 用户修改了时间，设置标志为 true
            orderTimeModifiedByUser = true;
        });
    }
    
    // 操作开始时间
    if (operationStartDatePicker) {
        connect(operationStartDatePicker, &ElaCalendarPicker::selectedDateChanged, this, [this](const QDate &date) {
            operationStartTimeModifiedByUser = true;
        });
    }
    if (operationStartTimePicker) {
        connect(operationStartTimePicker, &QTimeEdit::timeChanged, this, [this](const QTime &time) {
            operationStartTimeModifiedByUser = true;
        });
    }
    
    // 操作结束时间
    if (operationEndDatePicker) {
        connect(operationEndDatePicker, &ElaCalendarPicker::selectedDateChanged, this, [this](const QDate &date) {
            operationEndTimeModifiedByUser = true;
        });
    }
    if (operationEndTimePicker) {
        connect(operationEndTimePicker, &QTimeEdit::timeChanged, this, [this](const QTime &time) {
            operationEndTimeModifiedByUser = true;
        });
    }

    // 操作任务（两级下拉框：分类 + 任务）
    ElaText *operationTaskLabel = new ElaText("操作任务:", this);
    operationTaskLabel->setTextPixelSize(12);
    infoLayout->addWidget(operationTaskLabel, 3, 0);
    
    // 创建容器，包含两个下拉框（分类 + 任务）
    QWidget *taskContainer = new QWidget();
    QHBoxLayout *taskLayout = new QHBoxLayout(taskContainer);
    taskLayout->setContentsMargins(0, 0, 0, 0);
    taskLayout->setSpacing(5);
    
    // 一级下拉框：操作任务分类
    taskCategoryCombo = new ElaComboBox();
    taskCategoryCombo->setObjectName("taskCategoryCombo");
    taskCategoryCombo->setMinimumHeight(38);
    taskCategoryCombo->setMinimumWidth(120);
    taskCategoryCombo->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    
    // 加载分类列表
    QStringList categories = OperationTaskConfig::getTaskCategories();
    taskCategoryCombo->addItems(categories);
    taskCategoryCombo->setCurrentIndex(-1);
    
    // 连接分类切换信号
    connect(taskCategoryCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int index) {
        if (index >= 0) {
            QString category = taskCategoryCombo->itemText(index);
            onTaskCategoryChanged(category);
        } else {
            operationTaskCombo->clear();
            QLineEdit *lineEdit = operationTaskCombo->lineEdit();
            if (lineEdit) lineEdit->clear();
            currentTicket->operationTask = "";
            currentTicket->steps.clear();
            currentPage = 1;
            updateStepsTable();
        }
    });
    
    // 二级下拉框：操作任务（带搜索功能）
    operationTaskCombo = new ElaComboBox();
    operationTaskCombo->setObjectName("operationTaskCombo");
    operationTaskCombo->setEditable(true);
    operationTaskCombo->setInsertPolicy(QComboBox::NoInsert);
    operationTaskCombo->setMinimumHeight(38);
    
    // 初始状态为空，等待用户选择分类
    operationTaskCombo->setCurrentIndex(-1);
    operationTaskCombo->setCompleter(nullptr);
    
    // 连接文本变化信号，实现实时过滤
    QLineEdit *taskLineEdit = operationTaskCombo->lineEdit();
    if (taskLineEdit) {
        taskLineEdit->clear();
        connect(taskLineEdit, &QLineEdit::textChanged, this, [this](const QString &text) {
            filterOperationTasksSimple(text, m_allTasks);
        });
    }
    
    // 用户从下拉列表选择任务时触发
    connect(operationTaskCombo, QOverload<int>::of(&QComboBox::activated),
            this, [this](int index) {
        if (index >= 0) {
            QString taskName = operationTaskCombo->itemText(index);
            QLineEdit *lineEdit = operationTaskCombo->lineEdit();
            if (lineEdit) {
                disconnect(lineEdit, &QLineEdit::textChanged, this, nullptr);
                lineEdit->setText(taskName);
                connect(lineEdit, &QLineEdit::textChanged, this, [this](const QString &text) {
                    filterOperationTasksSimple(text, m_allTasks);
                });
            }
            onTaskChanged(taskName);
        }
    });
    
    // currentIndexChanged 作为备用
    connect(operationTaskCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int index) {
        if (index >= 0) {
            QString taskName = operationTaskCombo->itemText(index);
            QLineEdit *lineEdit = operationTaskCombo->lineEdit();
            if (lineEdit && lineEdit->text() != taskName) {
                disconnect(lineEdit, &QLineEdit::textChanged, this, nullptr);
                lineEdit->setText(taskName);
                connect(lineEdit, &QLineEdit::textChanged, this, [this](const QString &text) {
                    filterOperationTasksSimple(text, m_allTasks);
                });
            }
            onTaskChanged(taskName);
        }
    });
    
    // 回车键触发任务加载
    if (taskLineEdit) {
        connect(taskLineEdit, &QLineEdit::returnPressed, this, [this]() {
            QString taskName = operationTaskCombo->currentText().trimmed();
            if (!taskName.isEmpty()) {
                bool taskExists = m_allTasks.contains(taskName, Qt::CaseInsensitive);
                if (taskExists) {
                    onTaskChanged(taskName);
                } else {
                    QMessageBox::warning(this, "操作任务未找到", 
                        QString("操作任务 \"%1\" 未找到，请检查 tasks 目录").arg(taskName));
                }
            }
        });
    }
    
    taskLayout->addWidget(taskCategoryCombo, 1);
    taskLayout->addWidget(operationTaskCombo, 2);
    
    infoLayout->addWidget(taskContainer, 3, 1, 1, 3);

    // 调整列拉伸，避免中间留大空白
    infoLayout->setColumnStretch(0, 1);
    infoLayout->setColumnStretch(1, 2);
    infoLayout->setColumnStretch(2, 1);
    infoLayout->setColumnStretch(3, 2);

    // 基本信息区域占 1/5 的空间（拉伸因子1）
    contentLayout->addWidget(infoGroup, 1);

    // ============ 工具栏区域（主题切换和数据录入）============
    QWidget *toolbarWidget = new QWidget(this);
    toolbarWidget->setFixedHeight(50);  // 固定高度
    QHBoxLayout *toolbarLayout = new QHBoxLayout(toolbarWidget);
    toolbarLayout->setContentsMargins(15, 5, 15, 5);
    toolbarLayout->setSpacing(10);
    
    // 主题切换下拉按钮
    themeSwitchBtn = new ElaToolButton(toolbarWidget);
    themeSwitchBtn->setText("主题");
    themeSwitchBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    themeSwitchBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);  // 固定大小，不随窗口缩放
    themeSwitchBtn->setElaIcon(ElaIconType::Palette);  // 使用调色板图标
    ElaMenu *themeMenu = new ElaMenu(themeSwitchBtn);
    QAction *lightAction = themeMenu->addElaIconAction(ElaIconType::Sun, "亮色主题");  // 使用太阳图标
    QAction *darkAction = themeMenu->addElaIconAction(ElaIconType::Moon, "暗色主题");  // 使用月亮图标
    connect(lightAction, &QAction::triggered, this, &MainWindow::onThemeLightClicked);
    connect(darkAction, &QAction::triggered, this, &MainWindow::onThemeDarkClicked);
    themeSwitchBtn->setMenu(themeMenu);
    toolbarLayout->addWidget(themeSwitchBtn);
    
    // 数据录入下拉按钮
    dataImportBtn = new ElaToolButton(toolbarWidget);
    dataImportBtn->setText("数据录入");
    dataImportBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    dataImportBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);  // 固定大小，不随窗口缩放
    dataImportBtn->setElaIcon(ElaIconType::Download);
    ElaMenu *importMenu = new ElaMenu(dataImportBtn);
    QAction *excelAction = importMenu->addElaIconAction(ElaIconType::FileExcel, "从Excel录入");
    QAction *textAction = importMenu->addElaIconAction(ElaIconType::FileLines, "从文本录入");  // 使用文件行图标
    connect(excelAction, &QAction::triggered, this, &MainWindow::onImportFromExcelClicked);
    connect(textAction, &QAction::triggered, this, &MainWindow::onImportFromTextClicked);
    dataImportBtn->setMenu(importMenu);
    toolbarLayout->addWidget(dataImportBtn);
    
    // 书写工具下拉按钮
    writingToolBtn = new ElaToolButton(toolbarWidget);
    writingToolBtn->setText("书写工具");
    writingToolBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    writingToolBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);  // 固定大小，不随窗口缩放
    writingToolBtn->setElaIcon(ElaIconType::Pen);  // 使用笔图标
    ElaMenu *writingMenu = new ElaMenu(writingToolBtn);
    QAction *wiringAction = writingMenu->addElaIconAction(ElaIconType::FilePdf, "一次主接线图");
    QAction *deviceAction = writingMenu->addElaIconAction(ElaIconType::FileExcel, "设备双重名称");
    QAction *standardAction = writingMenu->addElaIconAction(ElaIconType::FileLines, "书写规范");
    connect(wiringAction, &QAction::triggered, this, &MainWindow::onOpenWiringDiagramClicked);
    connect(deviceAction, &QAction::triggered, this, &MainWindow::onShowDeviceNamesClicked);
    connect(standardAction, &QAction::triggered, this, &MainWindow::onShowWritingStandardsClicked);
    writingToolBtn->setMenu(writingMenu);
    toolbarLayout->addWidget(writingToolBtn);
    
    // 统计按钮
    statisticsBtn = new ElaToolButton(toolbarWidget);
    statisticsBtn->setText("统计");
    statisticsBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    statisticsBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);  // 固定大小，不随窗口缩放
    statisticsBtn->setElaIcon(ElaIconType::ChartBar, 18);  // 使用柱状图图标
    connect(statisticsBtn, &ElaToolButton::clicked, this, &MainWindow::onStatisticsClicked);
    toolbarLayout->addWidget(statisticsBtn);
    
    // 有关作者按钮
    aboutAuthorBtn = new ElaToolButton(toolbarWidget);
    aboutAuthorBtn->setText("有关作者");
    aboutAuthorBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    aboutAuthorBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);  // 固定大小，不随窗口缩放
    aboutAuthorBtn->setElaIcon(ElaIconType::CircleInfo, 18);  // 使用信息图标
    connect(aboutAuthorBtn, &ElaToolButton::clicked, this, &MainWindow::onAboutAuthorClicked);
    toolbarLayout->addWidget(aboutAuthorBtn);
    
    // 清空操作按钮
    clearOperationBtn = new ElaToolButton(toolbarWidget);
    clearOperationBtn->setText("清空操作");
    clearOperationBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    clearOperationBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);  // 固定大小，不随窗口缩放
    clearOperationBtn->setElaIcon(ElaIconType::Trash, 18);  // 使用垃圾桶图标
    connect(clearOperationBtn, &ElaToolButton::clicked, this, &MainWindow::onClearOperationClicked);
    toolbarLayout->addWidget(clearOperationBtn);
    
    // 票库下拉按钮
    ticketLibraryBtn = new ElaToolButton(toolbarWidget);
    ticketLibraryBtn->setText("票库");
    ticketLibraryBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    ticketLibraryBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);  // 固定大小，不随窗口缩放
    ticketLibraryBtn->setElaIcon(ElaIconType::Folder, 18);  // 使用文件夹图标
    ElaMenu *ticketLibraryMenu = new ElaMenu(ticketLibraryBtn);
    QAction *historyAction = ticketLibraryMenu->addElaIconAction(ElaIconType::Clock, "历史票");
    QAction *standardTicketAction = ticketLibraryMenu->addElaIconAction(ElaIconType::FileExcel, "标准票");
    connect(historyAction, &QAction::triggered, this, &MainWindow::onTicketLibraryHistoryClicked);
    connect(standardTicketAction, &QAction::triggered, this, &MainWindow::onTicketLibraryStandardClicked);
    ticketLibraryBtn->setMenu(ticketLibraryMenu);
    toolbarLayout->addWidget(ticketLibraryBtn);
    
    // 检查按钮（移到最右端）
    checkBtn = new ElaToolButton(toolbarWidget);
    checkBtn->setText("检查");
    checkBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    checkBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);  // 固定大小，不随窗口缩放
    checkBtn->setElaIcon(ElaIconType::CircleCheck, 18);  // 使用圆形勾选图标
    connect(checkBtn, &ElaToolButton::clicked, this, &MainWindow::onCheckClicked);
    toolbarLayout->addWidget(checkBtn);
    
    contentLayout->addWidget(toolbarWidget);

    // 加载值班人员名单（从 受令人.txt，有多少个值就读取多少个），并根据值班更新发令/受令人列表
    loadPersonnelData();
    // 发令单位下拉框按文件中的"值"顺序动态填充
    issuingUnitEdit->clear();
    issuingUnitEdit->addItems(m_personnelManager->getIssuingUnits());
    updatePersonnelCombos();
    connect(issuingUnitEdit, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::updatePersonnelCombos);

    // ============ 操作步骤表格区域 ============
    QGroupBox *stepsGroup = new QGroupBox("⚡ 操作步骤");  // 使用文本图标（如果需要可以后续改为真正的图标）
    // 使用 ElaWidgetTools 主题色设置背景
    QColor stepsBaseColor = ElaThemeColor(eTheme->getThemeMode(), BasicBase);
    QColor stepsTextColor = ElaThemeColor(eTheme->getThemeMode(), BasicText);
    // QGroupBox 需要使用样式表来设置背景和文本颜色，使用 !important 确保优先级
    QColor stepsBorderColor = ElaThemeColor(eTheme->getThemeMode(), BasicBorder);
    QString stepsGroupStyle = QString(
        "QGroupBox { background-color: %1 !important; color: %2 !important; border: 1px solid %3 !important; border-radius: 4px; margin-top: 10px; padding-top: 10px; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 5px; }"
    ).arg(stepsBaseColor.name()).arg(stepsTextColor.name()).arg(stepsBorderColor.name());
    stepsGroup->setStyleSheet(stepsGroupStyle);
    stepsGroup->setAutoFillBackground(true);
    QPalette stepsPalette = stepsGroup->palette();
    stepsPalette.setColor(QPalette::Window, stepsBaseColor);
    stepsPalette.setColor(QPalette::Base, stepsBaseColor);
    stepsPalette.setColor(QPalette::Text, stepsTextColor);
    stepsGroup->setPalette(stepsPalette);
    // 强制更新
    stepsGroup->update();
    stepsGroup->repaint();
    QVBoxLayout *stepsLayout = new QVBoxLayout(stepsGroup);
    stepsLayout->setSpacing(2);  // 减小表格和按钮之间的间距

    stepsTable = new QTableWidget();
    stepsTable->setObjectName("stepsTable");  // 设置objectName以便在主题切换时查找
    stepsTable->setColumnCount(2);  // 改为2列：顺序和操作项目
    stepsTable->setHorizontalHeaderLabels(QStringList() << "顺序" << "操作项目");
    // 设置列宽策略：
    // - 顺序列（索引0）：固定宽度80px
    // - 操作项目列（索引1）：自动拉伸，占据剩余空间
    stepsTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);  // 顺序列固定
    stepsTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);  // 操作项目列自动拉伸
    //表头行宽
    stepsTable->setColumnWidth(0, 80);  // 顺序列固定宽度80px
    stepsTable->verticalHeader()->setVisible(false);
    stepsTable->setAlternatingRowColors(true);
    stepsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    stepsTable->setSelectionMode(QAbstractItemView::ExtendedSelection);  // Ctrl+点击可多选行，按 Delete 批量删除
    // 允许双击、选中后按键都可以编辑（只对操作项目列有效）
    stepsTable->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::AnyKeyPressed);
    
    // 启用拖拽功能：允许行拖拽移动
    // 使用InternalMove模式，但我们会阻止默认处理，自己处理数据对调
    stepsTable->setDragDropMode(QAbstractItemView::InternalMove);
    stepsTable->setDefaultDropAction(Qt::MoveAction);
    stepsTable->setDragDropOverwriteMode(false);
    stepsTable->setDropIndicatorShown(true);
    
    // 为操作项目列设置自定义委托（支持Enter键自动添加句号并跳转到下一行或翻页）
    MultiLineItemDelegate *delegate = new MultiLineItemDelegate(stepsTable, this, this);
    stepsTable->setItemDelegateForColumn(1, delegate);
    
    // 添加键盘事件处理，支持Ctrl+V粘贴
    stepsTable->installEventFilter(this);

    // 连接单元格编辑完成事件，用于保存编辑后的内容
    connect(stepsTable, &QTableWidget::cellChanged, this, [this](int row, int column) {
        // 只处理操作项目列（第2列，索引1）的编辑
        if (column != 1) {
            return;
        }
        
        QTableWidgetItem *item = stepsTable->item(row, column);
        if (!item) {
            return;
        }
        
        // 获取文本（支持多行）
        QString newText = item->data(Qt::EditRole).toString().trimmed();
        
        // 获取当前页的步骤
        QList<OperationStep> pageSteps = currentTicket->getStepsForPage(currentPage);
        
        if (row < pageSteps.size()) {
            // 编辑现有步骤
            int globalStepIndex = (currentPage - 1) * 14 + row;
            if (globalStepIndex < currentTicket->steps.size()) {
                QString oldText = currentTicket->steps[globalStepIndex].description;
                
                // 如果新文本为空，删除该步骤
                if (newText.isEmpty()) {
                    // 保存要删除的步骤到恢复操作相关的变量中
                    OperationStep stepToDelete = currentTicket->steps[globalStepIndex];
                    deletedSteps.append(stepToDelete);  // 存储删除的操作步骤
                    deletedStepIndices.append(globalStepIndex);  // 保存原始位置索引
                    
                    // 删除该步骤
                    currentTicket->steps.removeAt(globalStepIndex);
                    
                    // 重新编号所有步骤
                    for (int i = 0; i < currentTicket->steps.size(); i++) {
                        currentTicket->steps[i].sequence = i + 1;
                    }
                    
                    // 更新表格显示
                    updateStepsTable();
                    
                    // 保存到文件（如果有操作任务）
                    if (!currentTicket->operationTask.isEmpty()) {
                        saveStepsToFile();
                    }
                    return;  // 已处理，直接返回
                }
                
                // 如果文本有变化且不为空，更新步骤
                if (newText != oldText) {
                    currentTicket->steps[globalStepIndex].description = newText;
                    // 保存到文件（如果有操作任务）
                    if (!currentTicket->operationTask.isEmpty()) {
                        saveStepsToFile();
                    }
                }
            }
        } else {
            // 在空行编辑（新建操作票的情况），创建新步骤
            if (!newText.isEmpty()) {
                int globalStepIndex = (currentPage - 1) * 14 + row;
                
                // 确保步骤列表有足够的空间
                while (currentTicket->steps.size() <= globalStepIndex) {
                    OperationStep emptyStep;
                    emptyStep.sequence = currentTicket->steps.size() + 1;
                    emptyStep.description = "";
                    emptyStep.rehearsed = false;
                    emptyStep.completed = false;
                    currentTicket->steps.append(emptyStep);
                }
                
                // 更新或创建步骤
                currentTicket->steps[globalStepIndex].description = newText;
                currentTicket->steps[globalStepIndex].sequence = globalStepIndex + 1;
                
                // 重新编号所有步骤，确保序号连续
                for (int i = 0; i < currentTicket->steps.size(); i++) {
                    if (!currentTicket->steps[i].description.isEmpty()) {
                        currentTicket->steps[i].sequence = i + 1;
                    }
                }
                
                // 关键修复：只更新序号列，不重新创建整个表格，避免在Enter键处理过程中崩溃
                // 只更新当前页的序号列，不影响正在编辑的行
                QList<OperationStep> pageSteps = currentTicket->getStepsForPage(currentPage);
                for (int i = 0; i < 14 && i < pageSteps.size(); i++) {
                    QTableWidgetItem *seqItem = stepsTable->item(i, 0);
                    if (seqItem) {
                        int seqNumber = (currentPage - 1) * 14 + i + 1;
                        seqItem->setText(QString::number(seqNumber));
                    } else {
                        // 如果序号列的item不存在，创建一个
                        seqItem = new QTableWidgetItem();
                        int seqNumber = (currentPage - 1) * 14 + i + 1;
                        seqItem->setText(QString::number(seqNumber));
                        seqItem->setTextAlignment(Qt::AlignCenter);
                        seqItem->setFlags(seqItem->flags() & ~Qt::ItemIsEditable);
                        stepsTable->setItem(i, 0, seqItem);
                    }
                }
                
                // 确保下一行的item存在（如果下一行在当前页内）
                int nextRow = row + 1;
                if (nextRow < 14) {
                    QTableWidgetItem *nextDescItem = stepsTable->item(nextRow, 1);
                    if (!nextDescItem) {
                        // 如果下一行的item不存在，创建一个，以便Enter键跳转时使用
                        nextDescItem = new QTableWidgetItem();
                        nextDescItem->setTextAlignment(Qt::AlignVCenter | Qt::AlignLeft);
                        nextDescItem->setFlags(nextDescItem->flags() | Qt::ItemIsEditable);
                        QFont descFont("SimSun", 12);
                        descFont.setBold(true);
                        nextDescItem->setFont(descFont);
                        nextDescItem->setForeground(QBrush(QColor("#2c3e50")));
                        stepsTable->setItem(nextRow, 1, nextDescItem);
                    }
                }
            }
        }
    });
    
    // 单击事件：只选中整行，不自动进入编辑模式
    connect(stepsTable, &QTableWidget::cellClicked, this, [this](int row, int){
        stepsTable->selectRow(row);
    });
    // 设置表格高度，确保14行完整显示，无需滚动
    // 表头高度：约35px
    // 14行 × 40px = 560px
    // 总高度：35 + 560 = 595px
    stepsTable->horizontalHeader()->setFixedHeight(35);  // 固定表头高度
    stepsTable->verticalHeader()->setDefaultSectionSize(40); // 行高40px，确保14行完整显示
    stepsTable->setFixedHeight(595);  // 固定表格高度：表头35px + 14行×40px = 595px
    stepsTable->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);  // 禁用垂直滚动条
    // 设置表格的尺寸策略（水平方向可以拉伸，垂直方向固定）
    stepsTable->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    // 分页控制容器（用于截图时整体隐藏）
    buttonPanelWidget = new QWidget();
    buttonPanelWidget->setObjectName("buttonPanelWidget");  // 设置objectName以便在主题切换时查找
    QHBoxLayout *pageLayout = new QHBoxLayout(buttonPanelWidget);
    //第三个参数为上边距，第四个参数为下边距
    pageLayout->setContentsMargins(0, 1, 0, 2);  // 减小上下边距，从10改为2


    





    //新建操作票按钮
    newTicketBtn = new ElaToolButton(buttonPanelWidget);
    newTicketBtn->setText("新建操作票");
    newTicketBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    newTicketBtn->setFixedHeight(40);
    newTicketBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);  // 固定大小，不随窗口缩放
    newTicketBtn->setElaIcon(ElaIconType::FilePlus, 18);  // 使用文件加号图标
    connect(newTicketBtn, &ElaToolButton::clicked, this, &MainWindow::onNewTicketClicked);

    // 增加操作按钮（下拉菜单：单行插入/多行插入）
    addStepBtn = new ElaToolButton(buttonPanelWidget);
    addStepBtn->setText("插入操作");
    addStepBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    addStepBtn->setFixedHeight(40);
    addStepBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    addStepBtn->setElaIcon(ElaIconType::Plus, 18);
    ElaMenu *addStepMenu = new ElaMenu(addStepBtn);
    QAction *addStepSingleAction = addStepMenu->addElaIconAction(ElaIconType::Plus, "单行插入");
    QAction *addStepMultiAction = addStepMenu->addElaIconAction(ElaIconType::List, "多行插入");
    connect(addStepSingleAction, &QAction::triggered, this, &MainWindow::onAddStepSingleClicked);
    connect(addStepMultiAction, &QAction::triggered, this, &MainWindow::onAddStepMultiClicked);
    addStepBtn->setMenu(addStepMenu);

    // 替换操作按钮
    replaceStepBtn = new ElaToolButton(buttonPanelWidget);
    replaceStepBtn->setText("替换操作");
    replaceStepBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    replaceStepBtn->setFixedHeight(40);  // 调高按钮高度
    replaceStepBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);  // 固定大小，不随窗口缩放
    replaceStepBtn->setElaIcon(ElaIconType::ArrowRotateRight, 18);  // 使用右旋转箭头图标（替换/交换）
    connect(replaceStepBtn, &ElaToolButton::clicked, this, &MainWindow::onReplaceStepClicked);

    prevPageBtn = new ElaToolButton(buttonPanelWidget);
    prevPageBtn->setText("上一页");
    prevPageBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    prevPageBtn->setFixedHeight(40);  // 调高按钮高度
    prevPageBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);  // 固定大小，不随窗口缩放
    prevPageBtn->setElaIcon(ElaIconType::AngleLeft, 18);  // 使用左箭头图标
    connect(prevPageBtn, &ElaToolButton::clicked, this, &MainWindow::onPrevPageClicked);
    
    nextPageBtn = new ElaToolButton(buttonPanelWidget);
    nextPageBtn->setText("下一页");
    nextPageBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    nextPageBtn->setFixedHeight(40);  // 调高按钮高度
    nextPageBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);  // 固定大小，不随窗口缩放
    nextPageBtn->setElaIcon(ElaIconType::AngleRight, 18);  // 使用右箭头图标
    connect(nextPageBtn, &ElaToolButton::clicked, this, &MainWindow::onNextPageClicked);

    //恢复操作按钮
    restoreStepBtn=new ElaToolButton(buttonPanelWidget);
    restoreStepBtn->setText("恢复操作");
    restoreStepBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    restoreStepBtn->setFixedHeight(40);  // 调高按钮高度
    restoreStepBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);  // 固定大小，不随窗口缩放
    restoreStepBtn->setElaIcon(ElaIconType::ArrowRotateLeft, 18);  // 使用左旋转箭头图标（恢复/撤销）
    connect(restoreStepBtn, &ElaToolButton::clicked, this, &MainWindow::onRestoreStepClicked);

    // 删除操作按钮
    deleteStepBtn = new ElaToolButton(buttonPanelWidget);
    deleteStepBtn->setText("删除操作");
    deleteStepBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    deleteStepBtn->setFixedHeight(40);  // 调高按钮高度
    deleteStepBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);  // 固定大小，不随窗口缩放
    // 使用红色删除图标
    QIcon trashIcon = eIcon->getElaIcon(ElaIconType::Trash, 18, QColor("#E81123"));
    deleteStepBtn->setIcon(trashIcon);  // ElaToolButton也支持setIcon，可以设置自定义颜色的图标
    connect(deleteStepBtn, &ElaToolButton::clicked, this, &MainWindow::onDeleteStepClicked);

    pageLabel = new ElaText("第1页 / 共1页", this);
    pageLabel->setTextPixelSize(12);  // 调小字体大小

    pageLayout->addStretch();
    //按钮布局
    pageLayout->addWidget(newTicketBtn);
    pageLayout->addWidget(addStepBtn);
    pageLayout->addWidget(replaceStepBtn);
    pageLayout->addWidget(prevPageBtn);
    pageLayout->addWidget(pageLabel);
    pageLayout->addWidget(nextPageBtn);
    pageLayout->addWidget(restoreStepBtn);
    pageLayout->addWidget(deleteStepBtn);
    pageLayout->addStretch();

    // 存储拖拽前的行索引，用于检测拖拽后的变化
    // 同时确保拖拽时保持选中状态，使高亮样式与点击选中一致
    connect(stepsTable, &QTableWidget::itemPressed, this, [this](QTableWidgetItem *item) {
        if (item) {
            dragStartRow = item->row();
            // 选中整行，确保拖拽时高亮显示
            stepsTable->selectRow(dragStartRow);
        }
    });
    
    // 使用事件过滤器来处理拖拽事件
    // 监听viewport用于处理表格内的拖拽
    stepsTable->viewport()->installEventFilter(this);
    
    stepsLayout->addWidget(stepsTable);
    stepsLayout->addWidget(buttonPanelWidget);

    // 操作步骤区域占更大比例（拉伸因子5，让表格更长）
    contentLayout->addWidget(stepsGroup, 5);

    // ============ 备注和签名区域 ============
    QGroupBox *footerGroup = new QGroupBox("备注与签名");
    // 使用 ElaWidgetTools 主题色设置背景
    QColor footerBaseColor = ElaThemeColor(eTheme->getThemeMode(), BasicBase);
    QColor footerTextColor = ElaThemeColor(eTheme->getThemeMode(), BasicText);
    // QGroupBox 需要使用样式表来设置背景和文本颜色，使用 !important 确保优先级
    QColor footerBorderColor = ElaThemeColor(eTheme->getThemeMode(), BasicBorder);
    QString footerGroupStyle = QString(
        "QGroupBox { background-color: %1 !important; color: %2 !important; border: 1px solid %3 !important; border-radius: 4px; margin-top: 10px; padding-top: 10px; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 5px; }"
    ).arg(footerBaseColor.name()).arg(footerTextColor.name()).arg(footerBorderColor.name());
    footerGroup->setStyleSheet(footerGroupStyle);
    footerGroup->setAutoFillBackground(true);
    QPalette footerPalette = footerGroup->palette();
    footerPalette.setColor(QPalette::Window, footerBaseColor);
    footerPalette.setColor(QPalette::Base, footerBaseColor);
    footerPalette.setColor(QPalette::Text, footerTextColor);
    footerGroup->setPalette(footerPalette);
    // 强制更新
    footerGroup->update();
    footerGroup->repaint();
    QGridLayout *footerLayout = new QGridLayout(footerGroup);
    footerLayout->setSpacing(5);
    footerLayout->setContentsMargins(15, 15, 15, 15);

    ElaText *remarksLabel = new ElaText("备注:", this);
    remarksLabel->setTextPixelSize(12);  // 设置合适的字体大小
    footerLayout->addWidget(remarksLabel, 0, 0);
    remarksEdit = new ElaPlainTextEdit();
    remarksEdit->setPlaceholderText("请输入备注信息");
    remarksEdit->setMaximumHeight(70);  // 减小备注框高度
    footerLayout->addWidget(remarksEdit, 0, 1, 1, 5);  // 跨5列以匹配签名行的布局

    // 操作人、监护人、值班负责人放在同一行
    ElaText *operatorLabel = new ElaText("操作人:", this);
    operatorLabel->setTextPixelSize(12);  // 设置合适的字体大小
    footerLayout->addWidget(operatorLabel, 1, 0);
    // 同样指定父对象，避免 ElaLineEdit 构造时的 setVisible(true) 造成顶层小窗闪现
    operatorEdit = new ElaLineEdit(footerGroup);
    operatorEdit->setPlaceholderText("请输入操作人姓名");
    footerLayout->addWidget(operatorEdit, 1, 1);

    ElaText *supervisorLabel = new ElaText("监护人:", this);
    supervisorLabel->setTextPixelSize(12);  // 设置合适的字体大小
    footerLayout->addWidget(supervisorLabel, 1, 2);
    supervisorEdit = new ElaLineEdit(footerGroup);
    supervisorEdit->setPlaceholderText("请输入监护人姓名");
    footerLayout->addWidget(supervisorEdit, 1, 3);

    ElaText *dutyOfficerLabel = new ElaText("值班负责人:", this);
    dutyOfficerLabel->setTextPixelSize(12);  // 设置合适的字体大小
    footerLayout->addWidget(dutyOfficerLabel, 1, 4);
    dutyOfficerEdit = new ElaLineEdit(footerGroup);
    dutyOfficerEdit->setPlaceholderText("请输入值班负责人姓名");
    footerLayout->addWidget(dutyOfficerEdit, 1, 5);

    // 备注和签名区域占 1/5 的空间（拉伸因子1）
    footerGroup->setMaximumHeight(180);  // 限制最大高度
    contentLayout->addWidget(footerGroup, 1);

    mainLayout->addWidget(contentWidgetPtr, 1);

    // ============ 按钮区域 ============
    QWidget *buttonAreaWidget = new QWidget();
    buttonAreaWidget->setObjectName("buttonAreaWidget");  // 设置objectName以便在主题切换时查找
    QHBoxLayout *buttonLayout = new QHBoxLayout(buttonAreaWidget);
    buttonLayout->addStretch();  // 左侧拉伸

    saveExcelBtn = new ElaToolButton(buttonAreaWidget);
    saveExcelBtn->setText("保存为Excel");
    saveExcelBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    saveExcelBtn->setFixedHeight(40);
    saveExcelBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);  // 固定大小，不随窗口缩放
    saveExcelBtn->setMinimumWidth(120);  // 设置最小宽度，确保图标和文字有足够空间
    saveExcelBtn->setElaIcon(ElaIconType::FileExcel, 16);  // 使用ElaIcon设置图标
    
    saveToTicketLibraryBtn = new ElaToolButton(buttonAreaWidget);
    saveToTicketLibraryBtn->setText(QString::fromUtf8("保存到票库"));
    saveToTicketLibraryBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    saveToTicketLibraryBtn->setFixedHeight(40);
    saveToTicketLibraryBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    saveToTicketLibraryBtn->setMinimumWidth(120);
    saveToTicketLibraryBtn->setElaIcon(ElaIconType::Folder, 16);
    
    clearBtn = new ElaToolButton(buttonAreaWidget);
    clearBtn->setText("清空");
    clearBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    clearBtn->setFixedHeight(40);
    clearBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);  // 固定大小，不随窗口缩放
    clearBtn->setMinimumWidth(100);  // 设置最小宽度，确保图标和文字有足够空间
    clearBtn->setElaIcon(ElaIconType::Broom, 16);  // 使用ElaIcon设置图标
    
    // 打印下拉按钮
    printBtn = new ElaToolButton(buttonAreaWidget);
    printBtn->setText("打印");
    printBtn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    printBtn->setFixedHeight(40);
    printBtn->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);  // 固定大小，不随窗口缩放
    printBtn->setMinimumWidth(100);  // 设置最小宽度，确保图标和文字有足够空间
    printBtn->setElaIcon(ElaIconType::Print, 16);  // 使用ElaIcon设置图标
    ElaMenu *printMenu = new ElaMenu(printBtn);
    QAction *printAction = printMenu->addElaIconAction(ElaIconType::Print, "直接打印");
    QAction *previewAction = printMenu->addElaIconAction(ElaIconType::Eye, "预览");
    connect(printAction, &QAction::triggered, this, &MainWindow::onPrintClicked);
    connect(previewAction, &QAction::triggered, this, &MainWindow::onPrintPreviewClicked);
    printBtn->setMenu(printMenu);
    
    connect(saveExcelBtn, &ElaToolButton::clicked, this, &MainWindow::onSaveExcelClicked);
    connect(saveToTicketLibraryBtn, &ElaToolButton::clicked, this, &MainWindow::onSaveToTicketLibraryClicked);
    connect(clearBtn, &ElaToolButton::clicked, this, &MainWindow::onClearClicked);

    buttonLayout->addWidget(saveExcelBtn);
    buttonLayout->addWidget(saveToTicketLibraryBtn);
    buttonLayout->addWidget(clearBtn);
    buttonLayout->addWidget(printBtn);
    buttonLayout->addStretch();  // 右侧拉伸，实现居中

    // 设置按钮区域背景色为WindowBase主题色
    QColor buttonAreaBgColor = ElaThemeColor(eTheme->getThemeMode(), WindowBase);
    QString buttonAreaStyle = QString("QWidget#buttonAreaWidget { background-color: %1 !important; }").arg(buttonAreaBgColor.name());
    buttonAreaWidget->setStyleSheet(buttonAreaStyle);
    buttonAreaWidget->setAutoFillBackground(true);
    QPalette buttonAreaPalette = buttonAreaWidget->palette();
    buttonAreaPalette.setColor(QPalette::Window, buttonAreaBgColor);
    buttonAreaPalette.setColor(QPalette::Base, buttonAreaBgColor);
    buttonAreaWidget->setPalette(buttonAreaPalette);

    mainLayout->addWidget(buttonAreaWidget);

    scrollArea->setWidget(centralWidget);
    scrollArea->setWidgetResizable(true);
    setCentralWidget(scrollArea);
    
    // 检查并设置 viewport 的背景色（QScrollArea 的 viewport 是实际显示内容的区域）
    QWidget* mainCentralWidget = this->centralWidget();
    if (mainCentralWidget) {
        if (ElaScrollArea* elaScrollArea = qobject_cast<ElaScrollArea*>(mainCentralWidget)) {
            QWidget* viewport = elaScrollArea->viewport();
            if (viewport) {
                // 设置 viewport 的背景色，使用 !important 确保优先级
                // 使用更具体的选择器，避免影响下拉框的下拉视图
                QColor viewportBgColor = ElaThemeColor(eTheme->getThemeMode(), WindowBase);
                QString viewportStyle = QString(
                    "QWidget#%1 { background-color: %2 !important; }"
                ).arg(viewport->objectName().isEmpty() ? "viewport" : viewport->objectName(), viewportBgColor.name());
                // 如果viewport没有objectName，设置一个
                if (viewport->objectName().isEmpty()) {
                    viewport->setObjectName("scrollAreaViewport");
                    viewportStyle = QString("QWidget#scrollAreaViewport { background-color: %1 !important; }").arg(viewportBgColor.name());
                }
                viewport->setStyleSheet(viewportStyle);
                viewport->setAutoFillBackground(true);
                QPalette viewportPalette = viewport->palette();
                viewportPalette.setColor(QPalette::Window, viewportBgColor);
                viewportPalette.setColor(QPalette::Base, viewportBgColor);
                viewport->setPalette(viewportPalette);
            }
        }
    }
    
    // 强制更新所有组件
    centralWidget->update();
    centralWidget->repaint();
    contentWidgetPtr->update();
    contentWidgetPtr->repaint();
    headerWidget->update();
    headerWidget->repaint();
    infoGroup->update();
    infoGroup->repaint();
    stepsGroup->update();
    stepsGroup->repaint();
    footerGroup->update();
    footerGroup->repaint();
    scrollArea->update();
    scrollArea->repaint();
    if (mainCentralWidget) {
        mainCentralWidget->update();
        mainCentralWidget->repaint();
        if (ElaScrollArea* elaScrollArea = qobject_cast<ElaScrollArea*>(mainCentralWidget)) {
            QWidget* viewport = elaScrollArea->viewport();
            if (viewport) {
                viewport->update();
                viewport->repaint();
            }
        }
    }

    // 初始状态：操作任务下拉框为空，操作步骤表格也为空
    // 不自动加载任务，等待用户选择或输入
    updateStepsTable();
}

void MainWindow::setupAllComboBoxViewStyles()
{
    // ElaComboBox 已经通过 ElaComboBoxStyle 自动处理了所有样式
    // 包括下拉视图的背景色、文字颜色、选中状态等
    // 这里只需要确保 viewport 的全局样式不会影响下拉框的下拉视图
    
    // 确保下拉框容器不受 viewport 样式影响
    // ElaComboBox 的下拉容器对象名为 "ElaComboBoxContainer"
    // 它已经是 Popup 窗口，不受父窗口样式影响，所以不需要额外处理
    
    // 如果下拉视图仍然不可见，可能是 viewport 样式过于宽泛
    // 但 ElaComboBox 的下拉视图是独立的 Popup 窗口，理论上不受影响
    // 这个函数保留作为占位，如果将来需要特殊处理可以在这里添加
}

void MainWindow::setupOperationTaskComboStyle()
{
    // 设置操作任务分类下拉框样式
    if (taskCategoryCombo) {
        QFont comboFont = taskCategoryCombo->font();
        comboFont.setPointSize(12);
        taskCategoryCombo->setFont(comboFont);
        taskCategoryCombo->setMinimumHeight(38);
    }

    if (!operationTaskCombo) {
        return;
    }

    // 设置下拉框本身的字体
    QFont comboFont = operationTaskCombo->font();
    comboFont.setPointSize(16);
    operationTaskCombo->setFont(comboFont);

    // 设置下拉框的最小高度
    operationTaskCombo->setMinimumHeight(38);

    // ElaWidgetTools有自己的样式系统，不再需要QSS样式表
    // 如果需要自定义样式，可以通过ElaTheme或组件属性设置
    /*
    operationTaskCombo->setStyleSheet(
        "#operationTaskCombo {"
        "    font-size: 16px !important;"
        "}"
        "#operationTaskCombo::drop-down {"
        "    border: none;"
        "    width: 30px;"
        "    background-color: #4a90e2;"
        "    border-left: 2px solid #3a80d2;"
        "    border-top-right-radius: 6px;"
        "    border-bottom-right-radius: 6px;"
        "}"
        "#operationTaskCombo::drop-down:hover {"
        "    background-color: #5ba0f2;"
        "}"
        "#operationTaskCombo::drop-down:pressed {"
        "    background-color: #3a80d2;"
        "}"
        "#operationTaskCombo::down-arrow {"
        "    width: 0px;"
        "    height: 0px;"
        "    border-left: 5px solid transparent;"
        "    border-right: 5px solid transparent;"
        "    border-top: 6px solid white;"
        "    margin: 0px 8px;"
        "}"
        "#operationTaskCombo QAbstractItemView {"
        "    font-size: 16px !important;"
        "    outline: none;"
        "}"
        "#operationTaskCombo QAbstractItemView::item {"
        "    min-height: 35px !important;"
        "    padding: 6px 8px !important;"
        "    font-size: 16px !important;"
        "}"
        "#operationTaskCombo QAbstractItemView::item:selected {"
        "    background-color: #4a90e2;"
        "    color: white;"
        "}"
        "#operationTaskCombo QAbstractItemView::item:hover {"
        "    background-color: #5ba0f2;"
        "    color: white;"
        "}"
    );
    */
}

bool MainWindow::eventFilter(QObject* obj, QEvent* event)
{
    // 处理设备室viewport的resize事件，保持scene填满view
    if (event->type() == QEvent::Resize && g_equipmentRoomManager.scene && g_equipmentRoomManager.bgRect && g_equipmentRoomManager.dialog) {
        // 检查是否是设备室对话框中的viewport
        if (g_equipmentRoomManager.dialog) {
            QGraphicsView *gv = g_equipmentRoomManager.dialog->findChild<QGraphicsView*>();
            if (gv && (obj == gv->viewport() || gv == obj)) {
                QSize viewSize = gv->viewport()->size();
                g_equipmentRoomManager.scene->setSceneRect(0, 0, viewSize.width(), viewSize.height());
                g_equipmentRoomManager.bgRect->setRect(0, 0, viewSize.width(), viewSize.height());
            }
        }
    }

    // 处理按钮hover动画
    if (event->type() == QEvent::Enter || event->type() == QEvent::Leave) {
        if (ElaToolButton* btn = qobject_cast<ElaToolButton*>(obj)) {
            if (QGraphicsDropShadowEffect* effect = qobject_cast<QGraphicsDropShadowEffect*>(btn->graphicsEffect())) {
                QPropertyAnimation* anim = btn->property("hoverAnimation").value<QPropertyAnimation*>();
                if (anim) {
                    if (event->type() == QEvent::Enter) {
                        anim->stop();
                        anim->setStartValue(0);
                        anim->setEndValue(15);
                        anim->start();
                    } else {
                        anim->stop();
                        anim->setStartValue(15);
                        anim->setEndValue(0);
                        anim->start();
                    }
                }
            }
        }
    }

    // 处理操作项目表的键盘事件（Ctrl+V 粘贴、Delete 删除选中行）
    if (stepsTable && (obj == stepsTable || obj == stepsTable->viewport())) {
        if (event->type() == QEvent::KeyPress) {
            QKeyEvent *keyEvent = static_cast<QKeyEvent*>(event);
            if (keyEvent->key() == Qt::Key_Delete) {
                onDeleteStepClicked();
                return true;
            }
            if (keyEvent->modifiers() == Qt::ControlModifier && keyEvent->key() == Qt::Key_V) {
                // 处理Ctrl+V粘贴
                QClipboard *clipboard = QApplication::clipboard();
                QString clipboardText = clipboard->text();
                
                if (!clipboardText.isEmpty()) {
                    // 获取当前选中的单元格或行
                    int currentRow = stepsTable->currentRow();
                    int currentCol = stepsTable->currentColumn();
                    
                    // 如果没有选中单元格，使用第一列（操作项目列）
                    if (currentRow < 0) {
                        currentRow = 0;
                    }
                    if (currentCol != 1) {
                        currentCol = 1;  // 操作项目列
                    }
                    
                    // 解析剪贴板内容（可能是从表格复制的，包含制表符分隔的多列数据）
                    QStringList lines = clipboardText.split('\n', Qt::SkipEmptyParts);
                    QString pasteText = "";
                    
                    for (const QString &line : lines) {
                        QString trimmedLine = line.trimmed();
                        if (trimmedLine.isEmpty()) continue;
                        
                        // 如果包含制表符，说明是从表格复制的多列数据
                        if (trimmedLine.contains('\t')) {
                            QStringList columns = trimmedLine.split('\t');
                            // 设备双重名称表格有两列：编号和双重名称
                            // 我们只需要双重名称（第二列，索引1）
                            if (columns.size() >= 2) {
                                QString dualName = columns[1].trimmed();
                                if (!dualName.isEmpty()) {
                                    if (!pasteText.isEmpty()) {
                                        pasteText += "\n";
                                    }
                                    pasteText += dualName;
                                }
                            }
                        } else {
                            // 单行文本，直接添加
                            if (!pasteText.isEmpty()) {
                                pasteText += "\n";
                            }
                            pasteText += trimmedLine;
                        }
                    }
                    
                    // 如果有内容，粘贴到当前单元格
                    if (!pasteText.isEmpty()) {
                        QTableWidgetItem *item = stepsTable->item(currentRow, currentCol);
                        if (!item) {
                            item = new QTableWidgetItem();
                            item->setTextAlignment(Qt::AlignVCenter | Qt::AlignLeft);
                            item->setFlags(item->flags() | Qt::ItemIsEditable);
                            QFont descFont("SimSun", 12);
                            descFont.setBold(true);
                            item->setFont(descFont);
                            item->setForeground(QBrush(QColor("#2c3e50")));
                            stepsTable->setItem(currentRow, currentCol, item);
                        }
                        
                        item->setText(pasteText);
                        stepsTable->setCurrentItem(item);
                        
// 触发cellChanged信号，保存数据
                        QModelIndex index = stepsTable->model()->index(currentRow, currentCol);
                        emit stepsTable->model()->dataChanged(index, index);
                        
                        return true;  // 事件已处理
                    }
                }
            }
        }
    }

    // 处理表格viewport的拖拽事件（页内拖拽）
    if (stepsTable && stepsTable->viewport() && obj == stepsTable->viewport()) {
        if (event->type() == QEvent::DragMove && dragStartRow >= 0) {
            // 确保拖拽行保持选中状态
            QList<QTableWidgetItem*> selectedItems = stepsTable->selectedItems();
            bool dragRowSelected = false;
            for (QTableWidgetItem* item : selectedItems) {
                if (item && item->row() == dragStartRow) {
                    dragRowSelected = true;
                    break;
                }
            }
            if (!dragRowSelected) {
                stepsTable->selectRow(dragStartRow);
            }
        }
        
        if (event->type() == QEvent::Drop) {
            QDropEvent *dropEvent = static_cast<QDropEvent*>(event);
            QModelIndex dropIndex = stepsTable->indexAt(dropEvent->pos());
            
            if (dropIndex.isValid() && dragStartRow >= 0) {
                int fromRow = dragStartRow;
                int toRow = dropIndex.row();
                
                if (fromRow != toRow && fromRow >= 0 && toRow >= 0) {
                    // 阻止默认的拖拽处理
                    dropEvent->ignore();
                    
                    // 计算全局索引
                    int fromGlobalIndex = (currentPage - 1) * 14 + fromRow;
                    int toGlobalIndex = (currentPage - 1) * 14 + toRow;
                    
                    // 检查索引是否有效
                    if (fromGlobalIndex >= 0 && fromGlobalIndex < currentTicket->steps.size() &&
                        toGlobalIndex >= 0 && toGlobalIndex < currentTicket->steps.size()) {
                        // 直接对调两行的数据
                        OperationStep temp = currentTicket->steps[fromGlobalIndex];
                        currentTicket->steps[fromGlobalIndex] = currentTicket->steps[toGlobalIndex];
                        currentTicket->steps[toGlobalIndex] = temp;
                        
                        // 重新编号所有步骤
                        for (int i = 0; i < currentTicket->steps.size(); i++) {
                            currentTicket->steps[i].sequence = i + 1;
                        }
                        
                        // 刷新表格显示
                        updateStepsTable();
                        
                        // 选中移动后的行
                        if (toRow >= 0 && toRow < stepsTable->rowCount()) {
                            stepsTable->selectRow(toRow);
                        }
                        
                        // 保存到文件（如果有操作任务）
                        if (!currentTicket->operationTask.isEmpty()) {
                            saveStepsToFile();
                        }
                    }
                    
                    dragStartRow = -1;  // 重置
                    return true;  // 事件已处理
                }
                
                dragStartRow = -1;  // 重置
            } else {
                dragStartRow = -1;  // 重置
            }
        }
    }
    
    return QMainWindow::eventFilter(obj, event);
}

bool MainWindow::navigateToNextPageAndEditFirstRow(QTableWidget *table)
{
    // 对于新建操作票（没有操作任务），如果当前页填满了14行，允许翻到新页
    if (currentTicket->operationTask.isEmpty()) {
        // 计算当前页是否有14行数据
        QList<OperationStep> pageSteps = currentTicket->getStepsForPage(currentPage);
        int filledRows = 0;
        for (const OperationStep &step : pageSteps) {
            if (!step.description.isEmpty()) {
                filledRows++;
            }
        }
        
        // 如果当前页填满了14行，允许翻页
        if (filledRows >= 14) {
            currentPage++;
            updateStepsTable();
            
            // 翻页后，编辑第一行（索引0）
            QModelIndex firstIndex = table->model()->index(0, 1);
            if (firstIndex.isValid()) {
                // 确保item存在且可编辑
                QTableWidgetItem *item = table->item(0, 1);
                if (!item) {
                    // 如果item不存在，创建一个
                    item = new QTableWidgetItem();
                    item->setFlags(item->flags() | Qt::ItemIsEditable);
                    QFont descFont("SimSun", 12);
                    descFont.setBold(true);
                    item->setFont(descFont);
                    item->setForeground(QBrush(QColor("#2c3e50")));
                    table->setItem(0, 1, item);
                }
                // 确保item可编辑
                if (item->flags() & Qt::ItemIsEditable) {
                    table->selectRow(0);
                    table->setCurrentIndex(firstIndex);
                    // 使用QTimer延迟调用edit，确保表格状态稳定
                    QTimer::singleShot(100, [table, firstIndex]() {
                        if (table && firstIndex.isValid()) {
                            QTableWidgetItem *item = table->item(firstIndex.row(), firstIndex.column());
                            if (item && (item->flags() & Qt::ItemIsEditable)) {
                                table->edit(firstIndex);
                            }
                        }
                    });
                    return true;
                }
            }
        }
    }
    
    // 常规翻页逻辑
    int totalPages = currentTicket->getTotalPages();
    if (totalPages == 0) {
        totalPages = 1;
    }
    
    // 如果当前不是最后一页，翻到下一页
    if (currentPage < totalPages) {
        currentPage++;
        updateStepsTable();
        
        // 翻页后，编辑第一行（索引0）
        QModelIndex firstIndex = table->model()->index(0, 1);
        if (firstIndex.isValid()) {
            // 确保item存在且可编辑
            QTableWidgetItem *item = table->item(0, 1);
            if (!item) {
                // 如果item不存在，创建一个
                item = new QTableWidgetItem();
                item->setFlags(item->flags() | Qt::ItemIsEditable);
                QFont descFont("SimSun", 12);
                descFont.setBold(true);
                item->setFont(descFont);
                item->setForeground(QBrush(QColor("#2c3e50")));
                table->setItem(0, 1, item);
            }
            // 确保item可编辑
            if (item->flags() & Qt::ItemIsEditable) {
                table->selectRow(0);
                table->setCurrentIndex(firstIndex);
                // 使用QTimer延迟调用edit，确保表格状态稳定
                QTimer::singleShot(100, [table, firstIndex]() {
                    if (table && firstIndex.isValid()) {
                        QTableWidgetItem *item = table->item(firstIndex.row(), firstIndex.column());
                        if (item && (item->flags() & Qt::ItemIsEditable)) {
                            table->edit(firstIndex);
                        }
                    }
                });
                return true;
            }
        }
    }
    return false;
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    // 只在新建操作票时（没有操作任务）处理方向键
    if (currentTicket->operationTask.isEmpty() && stepsTable) {
        // 检查表格是否正在编辑，如果正在编辑则不处理方向键
        QWidget *editor = stepsTable->indexWidget(stepsTable->currentIndex());
        if (editor) {
            // 表格正在编辑，让编辑器处理按键
            QMainWindow::keyPressEvent(event);
            return;
        }
        
        int currentRow = stepsTable->currentRow();
        int totalPages = currentTicket->getTotalPages();
        if (totalPages == 0) {
            totalPages = 1;
        }
        
        switch (event->key()) {
        case Qt::Key_Up:
            // 向上移动一行
            if (currentRow > 0) {
                stepsTable->selectRow(currentRow - 1);
                stepsTable->setCurrentCell(currentRow - 1, 1);
            } else if (currentPage > 1) {
                // 如果已经在第一行，且不是第一页，翻到上一页并选中最后一行
                currentPage--;
                updateStepsTable();
                int lastRow = stepsTable->rowCount() - 1;
                if (lastRow >= 0) {
                    stepsTable->selectRow(lastRow);
                    stepsTable->setCurrentCell(lastRow, 1);
                }
            }
            event->accept();
            return;
            
        case Qt::Key_Down:
            // 向下移动一行
            if (currentRow < stepsTable->rowCount() - 1) {
                stepsTable->selectRow(currentRow + 1);
                stepsTable->setCurrentCell(currentRow + 1, 1);
            } else if (currentPage < totalPages) {
                // 如果已经在最后一行，且不是最后一页，翻到下一页并选中第一行
                currentPage++;
                updateStepsTable();
                stepsTable->selectRow(0);
                stepsTable->setCurrentCell(0, 1);
            }
            event->accept();
            return;
            
        case Qt::Key_Left:
            // 翻到上一页
            if (currentPage > 1) {
                currentPage--;
                updateStepsTable();
                // 保持当前行位置（如果上一页有足够的行）
                int targetRow = currentRow;
                if (targetRow >= stepsTable->rowCount()) {
                    targetRow = stepsTable->rowCount() - 1;
                }
                if (targetRow >= 0) {
                    stepsTable->selectRow(targetRow);
                    stepsTable->setCurrentCell(targetRow, 1);
                }
            }
            event->accept();
            return;
            
        case Qt::Key_Right:
            // 翻到下一页
            if (currentPage < totalPages) {
                currentPage++;
                updateStepsTable();
                // 保持当前行位置（如果下一页有足够的行）
                int targetRow = currentRow;
                if (targetRow >= stepsTable->rowCount()) {
                    targetRow = stepsTable->rowCount() - 1;
                }
                if (targetRow >= 0) {
                    stepsTable->selectRow(targetRow);
                    stepsTable->setCurrentCell(targetRow, 1);
                }
            }
            event->accept();
            return;
            
        default:
            break;
        }
    }
    
    // 其他按键交给基类处理
    QMainWindow::keyPressEvent(event);
}

void MainWindow::paintEvent(QPaintEvent *event)
{
    // 绘制窗口背景色（使用 ElaWidgetTools 主题色）
    QPainter painter(this);
    painter.save();
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    painter.setPen(Qt::NoPen);
    QColor windowBaseColor = ElaThemeColor(eTheme->getThemeMode(), WindowBase);
    painter.setBrush(windowBaseColor);
    painter.drawRect(rect());
    painter.restore();
    
    QMainWindow::paintEvent(event);
}

void MainWindow::showEvent(QShowEvent *event)
{
    // 窗口居中改到 show() 之前完成（见 main.cpp），
    // 避免窗口先在默认位置出现一帧、再跳到屏幕中心的闪烁。
    QMainWindow::showEvent(event);
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
}

void MainWindow::onThemeLightClicked()
{
    eTheme->setThemeMode(ElaThemeType::Light);
    // 刷新UI以应用新主题
    updateUITheme();
}

void MainWindow::onThemeDarkClicked()
{
    eTheme->setThemeMode(ElaThemeType::Dark);
    // 刷新UI以应用新主题
    updateUITheme();
}

void MainWindow::onSettingsClicked()
{
    QSettings settings(QSettings::IniFormat, QSettings::UserScope, "TicketSystem", "TicketSystem");
    const QString defaultTitle = QString::fromUtf8("电力操作票管理系统 V1.0");

    QDialog dlg(this);
    dlg.setWindowTitle(QString::fromUtf8("设置"));
    dlg.setMinimumWidth(680);
    dlg.setMinimumHeight(460);
    QVBoxLayout *dlgLayout = new QVBoxLayout(&dlg);

    QTabWidget *tabs = new QTabWidget(&dlg);
    // ---------- 标签页1：标题设置 ----------
    QWidget *titlePage = new QWidget(&dlg);
    QVBoxLayout *titlePageLayout = new QVBoxLayout(titlePage);
    QGridLayout *titleForm = new QGridLayout();
    QLabel *lblMain = new QLabel(QString::fromUtf8("系统标题（主界面大标题）:"), &dlg);
    QLineEdit *editMainTitle = new QLineEdit(&dlg);
    editMainTitle->setText(settings.value("mainTitle", defaultTitle).toString());
    editMainTitle->setPlaceholderText(defaultTitle);
    QLabel *lblWindow = new QLabel(QString::fromUtf8("小窗口标题（任务栏/标题栏）:"), &dlg);
    QLineEdit *editWindowTitle = new QLineEdit(&dlg);
    editWindowTitle->setText(settings.value("windowTitle", defaultTitle).toString());
    editWindowTitle->setPlaceholderText(defaultTitle);
    titleForm->addWidget(lblMain, 0, 0);
    titleForm->addWidget(editMainTitle, 0, 1);
    titleForm->addWidget(lblWindow, 1, 0);
    titleForm->addWidget(editWindowTitle, 1, 1);
    titlePageLayout->addLayout(titleForm);
    tabs->addTab(titlePage, QString::fromUtf8("标题设置"));

    // ---------- 标签页2：发令单位/发令人/受令人（受令人.txt） ----------
    QWidget *personnelPage = new QWidget(&dlg);
    QVBoxLayout *personnelPageLayout = new QVBoxLayout(personnelPage);
    QLabel *lblPersonnel = new QLabel(QString::fromUtf8("每行格式：发令单位:人员1,人员2,...（逗号、顿号或空格分隔）"), &dlg);
    personnelPageLayout->addWidget(lblPersonnel);
    QPlainTextEdit *editPersonnel = new QPlainTextEdit(&dlg);
    editPersonnel->setPlaceholderText(QString::fromUtf8("一值:张三,李四\n二值:王五,赵六"));
    QString personnelChosen = findResourceFilePath(QString::fromUtf8("resource/受令人.txt"));
    QFile personnelFile(personnelChosen);
    if (personnelFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&personnelFile);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        in.setCodec("UTF-8");
#endif
        editPersonnel->setPlainText(in.readAll());
        personnelFile.close();
    }
    personnelPageLayout->addWidget(editPersonnel);
    tabs->addTab(personnelPage, QString::fromUtf8("发令单位/发令人/受令人"));

    // ---------- 标签页3：一次主接线图（上传 PDF 或图片，保存到专用文件夹） ----------
    QWidget *wiringPage = new QWidget(&dlg);
    QVBoxLayout *wiringPageLayout = new QVBoxLayout(wiringPage);
    QLabel *lblWiringHint = new QLabel(QString::fromUtf8("选择 PDF 或图片文件，将保存到程序目录下的「一次主接线图」文件夹。"), &dlg);
    lblWiringHint->setWordWrap(true);
    wiringPageLayout->addWidget(lblWiringHint);
    QHBoxLayout *wiringRow = new QHBoxLayout();
    QLabel *lblWiringPath = new QLabel(&dlg);
    QString wiringPath = settings.value("wiringDiagramPath").toString();
    lblWiringPath->setText(wiringPath.isEmpty() ? QString::fromUtf8("（未设置）") : wiringPath);
    lblWiringPath->setWordWrap(true);
    lblWiringPath->setObjectName("lblWiringPath");
    wiringRow->addWidget(lblWiringPath, 1);
    QPushButton *btnWiringSelect = new QPushButton(QString::fromUtf8("选择文件"), &dlg);
    connect(btnWiringSelect, &QPushButton::clicked, &dlg, [this, lblWiringPath, &settings]() {
        QString path = QFileDialog::getOpenFileName(this, QString::fromUtf8("选择一次主接线图"),
            QString(), QString::fromUtf8("PDF 与图片 (*.pdf *.png *.jpg *.jpeg *.bmp *.gif)"));
        if (path.isEmpty()) return;
        QString appDir = QApplication::applicationDirPath();
        QString folder = QDir(appDir).filePath(QString::fromUtf8("一次主接线图"));
        QDir().mkpath(folder);
        QFileInfo fi(path);
        QString destName = QString::fromUtf8("主接线图") + "." + (fi.suffix().isEmpty() ? "pdf" : fi.suffix());
        QString destPath = QDir(folder).filePath(destName);
        if (QFile::exists(destPath)) QFile::remove(destPath);
        if (QFile::copy(path, destPath)) {
            settings.setValue("wiringDiagramPath", destPath);
            lblWiringPath->setText(destPath);
        } else {
            QMessageBox::warning(this, QString::fromUtf8("保存失败"), QString::fromUtf8("无法复制文件到：%1").arg(destPath));
        }
    });
    wiringRow->addWidget(btnWiringSelect);
    QPushButton *btnWiringDelete = new QPushButton(QString::fromUtf8("删除"), &dlg);
    connect(btnWiringDelete, &QPushButton::clicked, &dlg, [this, lblWiringPath, &settings]() {
        QString path = settings.value("wiringDiagramPath").toString();
        settings.remove("wiringDiagramPath");
        lblWiringPath->setText(QString::fromUtf8("（未设置）"));
        if (!path.isEmpty() && QFile::exists(path)) {
            QString appDir = QApplication::applicationDirPath();
            QString folder = QDir(appDir).filePath(QString::fromUtf8("一次主接线图"));
            if (QDir(QFileInfo(path).absolutePath()).absolutePath() == QDir(folder).absolutePath()) {
                if (QFile::remove(path))
                    QMessageBox::information(this, QString::fromUtf8("已删除"), QString::fromUtf8("已清除设置并删除该文件。"));
                else
                    QMessageBox::warning(this, QString::fromUtf8("删除失败"), QString::fromUtf8("已清除设置，但无法删除文件，请手动删除。"));
            } else {
                QMessageBox::information(this, QString::fromUtf8("已清除"), QString::fromUtf8("已清除一次主接线图设置。"));
            }
        }
    });
    wiringRow->addWidget(btnWiringDelete);
    wiringPageLayout->addLayout(wiringRow);
    tabs->addTab(wiringPage, QString::fromUtf8("一次主接线图"));

    // ---------- 标签页4：设备双重名称（设备双重名称.txt，每行：编号\t双重名称，编号由用户自定如 11tV） ----------
    QWidget *devicePage = new QWidget(&dlg);
    QVBoxLayout *devicePageLayout = new QVBoxLayout(devicePage);
    QLabel *lblDeviceHint = new QLabel(QString::fromUtf8("每行格式：编号 双重名称（制表符或空格分隔，不连续的两段即可）。编号由用户自定，如 11tV 表示电压互感器。"), &dlg);
    devicePageLayout->addWidget(lblDeviceHint);
    QPlainTextEdit *editDeviceNames = new QPlainTextEdit(&dlg);
    QString deviceChosen = findResourceFilePath(QString::fromUtf8("resource/设备双重名称.txt"));
    QFile deviceFile(deviceChosen);
    if (deviceFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&deviceFile);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        in.setCodec("UTF-8");
#endif
        editDeviceNames->setPlainText(in.readAll());
        deviceFile.close();
    }
    devicePageLayout->addWidget(editDeviceNames);
    tabs->addTab(devicePage, QString::fromUtf8("设备双重名称"));

    // ---------- 标签页5：书写规范（两票操作术语.txt，制表符分隔三列） ----------
    QWidget *standardsPage = new QWidget(&dlg);
    QVBoxLayout *standardsPageLayout = new QVBoxLayout(standardsPage);
    QLabel *lblStandardsHint = new QLabel(QString::fromUtf8("格式：三列用制表符(Tab)分隔——应用设备或对象、操作术语、规范描述。第一行可为表头。"), &dlg);
    lblStandardsHint->setWordWrap(true);
    standardsPageLayout->addWidget(lblStandardsHint);
    QPlainTextEdit *editStandards = new QPlainTextEdit(&dlg);
    QString standardsChosen = findResourceFilePath(QString::fromUtf8("resource/两票操作术语.txt"));
    QFile standardsFile(standardsChosen);
    if (standardsFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&standardsFile);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        in.setCodec("UTF-8");
#endif
        editStandards->setPlainText(in.readAll());
        standardsFile.close();
    }
    standardsPageLayout->addWidget(editStandards);
    tabs->addTab(standardsPage, QString::fromUtf8("书写规范"));

    dlgLayout->addWidget(tabs);

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, &dlg);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    dlgLayout->addWidget(buttons);

    if (dlg.exec() != QDialog::Accepted)
        return;

    // 保存标题设置
    QString mainTitle = editMainTitle->text().trimmed();
    QString windowTitle = editWindowTitle->text().trimmed();
    if (mainTitle.isEmpty()) mainTitle = defaultTitle;
    if (windowTitle.isEmpty()) windowTitle = defaultTitle;
    settings.setValue("mainTitle", mainTitle);
    settings.setValue("windowTitle", windowTitle);
    if (mainTitleLabel)
        mainTitleLabel->setText(mainTitle);
    setWindowTitle(windowTitle);

    // 保存 受令人.txt
    QString content = editPersonnel->toPlainText();
    QFile outFile(personnelChosen);
    if (outFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&outFile);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        out.setCodec("UTF-8");
#endif
        out << content;
        outFile.close();
    } else {
        QMessageBox::warning(this, QString::fromUtf8("保存失败"),
            QString::fromUtf8("无法写入 受令人.txt：\n%1\n请检查路径与权限。").arg(personnelChosen));
    }

    loadPersonnelData();
    if (issuingUnitEdit && m_personnelManager) {
        issuingUnitEdit->clear();
        issuingUnitEdit->addItems(m_personnelManager->getIssuingUnits());
    }
    updatePersonnelCombos();

    // 保存 设备双重名称.txt
    QFile outDevice(deviceChosen);
    if (outDevice.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&outDevice);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        out.setCodec("UTF-8");
#endif
        out << editDeviceNames->toPlainText();
        outDevice.close();
        loadDeviceNames();
    }

    // 保存 两票操作术语.txt
    QFile outStandards(standardsChosen);
    if (outStandards.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream out(&outStandards);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
        out.setCodec("UTF-8");
#endif
        out << editStandards->toPlainText();
        outStandards.close();
    }
}

void MainWindow::updateUITheme()
{
    // 更新主窗口背景色
    QColor mainWindowBaseColor = ElaThemeColor(eTheme->getThemeMode(), WindowBase);
    QString mainWindowStyle = QString("QMainWindow { background-color: %1 !important; }").arg(mainWindowBaseColor.name());
    setStyleSheet(mainWindowStyle);
    setAutoFillBackground(true);
    QPalette mainPalette = palette();
    mainPalette.setColor(QPalette::Window, mainWindowBaseColor);
    mainPalette.setColor(QPalette::Base, mainWindowBaseColor);
    setPalette(mainPalette);
    
    // 更新centralWidget背景色
    QWidget *centralWidget = this->centralWidget();
    if (centralWidget) {
        QColor windowBaseColor = ElaThemeColor(eTheme->getThemeMode(), WindowBase);
        QString centralWidgetStyle = QString("QWidget#centralwidget { background-color: %1 !important; }").arg(windowBaseColor.name());
        centralWidget->setStyleSheet(centralWidgetStyle);
        centralWidget->setAutoFillBackground(true);
        QPalette centralPalette = centralWidget->palette();
        centralPalette.setColor(QPalette::Window, windowBaseColor);
        centralPalette.setColor(QPalette::Base, windowBaseColor);
        centralWidget->setPalette(centralPalette);
    }
    
    // 更新contentWidget背景色
    if (contentWidgetPtr) {
        QColor contentWindowColor = ElaThemeColor(eTheme->getThemeMode(), WindowBase);
        QString contentWidgetStyle = QString("QWidget#contentWidget { background-color: %1 !important; }").arg(contentWindowColor.name());
        contentWidgetPtr->setStyleSheet(contentWidgetStyle);
        contentWidgetPtr->setAutoFillBackground(true);
        QPalette contentPalette = contentWidgetPtr->palette();
        contentPalette.setColor(QPalette::Window, contentWindowColor);
        contentPalette.setColor(QPalette::Base, contentWindowColor);
        contentWidgetPtr->setPalette(contentPalette);
    }
    
    // 更新headerWidget背景色（标题区域）- 通过objectName查找
    QWidget *headerWidget = findChild<QWidget*>("headerWidget");
    if (headerWidget) {
        QColor headerWindowColor = ElaThemeColor(eTheme->getThemeMode(), WindowBase);
        QString headerWidgetStyle = QString("QWidget#headerWidget { background-color: %1 !important; }").arg(headerWindowColor.name());
        headerWidget->setStyleSheet(headerWidgetStyle);
        headerWidget->setAutoFillBackground(true);
        QPalette headerPalette = headerWidget->palette();
        headerPalette.setColor(QPalette::Window, headerWindowColor);
        headerPalette.setColor(QPalette::Base, headerWindowColor);
        headerWidget->setPalette(headerPalette);
    }
    
    // 重新设置所有GroupBox的样式
    QList<QGroupBox*> groupBoxes = findChildren<QGroupBox*>();
    for (QGroupBox *groupBox : groupBoxes) {
        QString title = groupBox->title();
        if (title == "基本信息") {
            QColor baseColor = ElaThemeColor(eTheme->getThemeMode(), BasicBase);
            QColor textColor = ElaThemeColor(eTheme->getThemeMode(), BasicText);
            QColor borderColor = ElaThemeColor(eTheme->getThemeMode(), BasicBorder);
            QString style = QString(
                "QGroupBox { background-color: %1 !important; color: %2 !important; border: 1px solid %3 !important; border-radius: 4px; margin-top: 10px; padding-top: 10px; }"
                "QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 5px; }"
            ).arg(baseColor.name()).arg(textColor.name()).arg(borderColor.name());
            groupBox->setStyleSheet(style);
            QPalette palette = groupBox->palette();
            palette.setColor(QPalette::Window, baseColor);
            palette.setColor(QPalette::Base, baseColor);
            palette.setColor(QPalette::Text, textColor);
            groupBox->setPalette(palette);
        } else if (title == "⚡ 操作步骤") {
            QColor baseColor = ElaThemeColor(eTheme->getThemeMode(), BasicBase);
            QColor textColor = ElaThemeColor(eTheme->getThemeMode(), BasicText);
            QColor borderColor = ElaThemeColor(eTheme->getThemeMode(), BasicBorder);
            QString style = QString(
                "QGroupBox { background-color: %1 !important; color: %2 !important; border: 1px solid %3 !important; border-radius: 4px; margin-top: 10px; padding-top: 10px; }"
                "QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 5px; }"
            ).arg(baseColor.name()).arg(textColor.name()).arg(borderColor.name());
            groupBox->setStyleSheet(style);
            QPalette palette = groupBox->palette();
            palette.setColor(QPalette::Window, baseColor);
            palette.setColor(QPalette::Base, baseColor);
            palette.setColor(QPalette::Text, textColor);
            groupBox->setPalette(palette);
        } else if (title == "备注与签名") {
            QColor baseColor = ElaThemeColor(eTheme->getThemeMode(), BasicBase);
            QColor textColor = ElaThemeColor(eTheme->getThemeMode(), BasicText);
            QColor borderColor = ElaThemeColor(eTheme->getThemeMode(), BasicBorder);
            QString style = QString(
                "QGroupBox { background-color: %1 !important; color: %2 !important; border: 1px solid %3 !important; border-radius: 4px; margin-top: 10px; padding-top: 10px; }"
                "QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 5px; }"
            ).arg(baseColor.name()).arg(textColor.name()).arg(borderColor.name());
            groupBox->setStyleSheet(style);
            QPalette palette = groupBox->palette();
            palette.setColor(QPalette::Window, baseColor);
            palette.setColor(QPalette::Base, baseColor);
            palette.setColor(QPalette::Text, textColor);
            groupBox->setPalette(palette);
        }
    }
    
    // 更新滚动区域背景色
    if (scrollAreaPtr) {
        QColor scrollAreaBgColor = ElaThemeColor(eTheme->getThemeMode(), WindowBase);
        scrollAreaPtr->setStyleSheet(QString("#ElaScrollArea{background-color:%1 !important;border:0px;}").arg(scrollAreaBgColor.name()));
    }
    
    // 更新操作步骤表格背景色
    if (stepsTable) {
        QColor tableBaseColor = ElaThemeColor(eTheme->getThemeMode(), BasicBase);
        QColor tableTextColor = ElaThemeColor(eTheme->getThemeMode(), BasicText);
        QColor tableBorderColor = ElaThemeColor(eTheme->getThemeMode(), BasicBorder);
        // 表头使用与表格内容相同的主题色
        QString tableStyle = QString(
            "QTableWidget#stepsTable { background-color: %1 !important; color: %2 !important; border: 1px solid %3 !important; gridline-color: %3; }"
            "QTableWidget::item { background-color: %1; color: %2; }"
            "QTableWidget::item:selected { background-color: #4a90e2; color: #FFFFFF; }"
            "QHeaderView::section { background-color: %1; color: %2; padding: 8px; font-weight: bold; border: none; }"
        ).arg(tableBaseColor.name())
         .arg(tableTextColor.name())
         .arg(tableBorderColor.name());
        stepsTable->setStyleSheet(tableStyle);
    }
    
    // 更新按钮面板背景色
    if (buttonPanelWidget) {
        QColor buttonPanelBgColor = ElaThemeColor(eTheme->getThemeMode(), WindowBase);
        QString buttonPanelStyle = QString("QWidget#buttonPanelWidget { background-color: %1 !important; }").arg(buttonPanelBgColor.name());
        buttonPanelWidget->setStyleSheet(buttonPanelStyle);
        buttonPanelWidget->setAutoFillBackground(true);
        QPalette buttonPanelPalette = buttonPanelWidget->palette();
        buttonPanelPalette.setColor(QPalette::Window, buttonPanelBgColor);
        buttonPanelPalette.setColor(QPalette::Base, buttonPanelBgColor);
        buttonPanelWidget->setPalette(buttonPanelPalette);
    }
    
    // 更新底部按钮区域背景色
    QWidget *buttonAreaWidget = findChild<QWidget*>("buttonAreaWidget");
    if (buttonAreaWidget) {
        QColor buttonAreaBgColor = ElaThemeColor(eTheme->getThemeMode(), WindowBase);
        QString buttonAreaStyle = QString("QWidget#buttonAreaWidget { background-color: %1 !important; }").arg(buttonAreaBgColor.name());
        buttonAreaWidget->setStyleSheet(buttonAreaStyle);
        buttonAreaWidget->setAutoFillBackground(true);
        QPalette buttonAreaPalette = buttonAreaWidget->palette();
        buttonAreaPalette.setColor(QPalette::Window, buttonAreaBgColor);
        buttonAreaPalette.setColor(QPalette::Base, buttonAreaBgColor);
        buttonAreaWidget->setPalette(buttonAreaPalette);
    }
    
    // 更新设备室主题（如果对话框正在显示）
    updateEquipmentRoomTheme();
    
    // 强制刷新
    update();
    repaint();
}

void MainWindow::setupButtonHoverAnimations()
{
    QList<ElaToolButton*> buttons = {
        newTicketBtn, addStepBtn, replaceStepBtn, prevPageBtn, nextPageBtn,
        restoreStepBtn, deleteStepBtn, saveExcelBtn, saveToTicketLibraryBtn,
        clearBtn, printBtn, themeSwitchBtn, dataImportBtn, writingToolBtn,
        statisticsBtn, aboutAuthorBtn, clearOperationBtn, ticketLibraryBtn,
        checkBtn, equipmentRoomBtn
    };

    for (ElaToolButton* btn : buttons) {
        if (!btn) continue;

        QGraphicsDropShadowEffect* shadowEffect = new QGraphicsDropShadowEffect(btn);
        shadowEffect->setBlurRadius(0);
        shadowEffect->setColor(QColor(0, 0, 0, 80));
        shadowEffect->setOffset(0, 0);
        btn->setGraphicsEffect(shadowEffect);

        QPropertyAnimation* hoverAnimation = new QPropertyAnimation(shadowEffect, "blurRadius", btn);
        hoverAnimation->setDuration(200);
        hoverAnimation->setEasingCurve(QEasingCurve::OutCubic);
        hoverAnimation->setObjectName(QString("hoverAnim_%1").arg(quintptr(btn)));

        btn->setProperty("hoverAnimation", QVariant::fromValue(hoverAnimation));
    }
}
