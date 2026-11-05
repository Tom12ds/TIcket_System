/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
/**
 * @file equipmentroom.h
 * @brief 设备房图形界面组件头文件
 * 
 * 本文件定义了电力设备房图形编辑系统的所有图形项类：
 * - EquipmentBlockItem: 设备方块（可拖拽、缩放）
 * - TextLabelItem: 文字标签
 * - PartitionLineItem: 分区线（横向/纵向）
 * - SegmentationLineItem: 自由分割线
 * - CategoryBoxItem: 分类框（用于分组设备）
 * - EquipmentGraphicsView: 图形视图组件
 */

#ifndef EQUI_EQUIPMENTROOM_H
#define EQUI_EQUIPMENTROOM_H

class CommandManager;

class EquipmentGraphicsView;
class EquipmentBlockItem;
class TextLabelItem;
class PartitionLineItem;
class SegmentationLineItem;
class CategoryBoxItem;

// Qt图形系统头文件
#include <QString>              // 字符串类
#include <QStringList>          // 字符串列表
#include <QColor>               // 颜色类
#include <QList>                // 列表容器
#include <QGraphicsScene>       // 图形场景
#include <QGraphicsItem>        // 图形项基类
#include <QGraphicsView>        // 图形视图
#include <QWidget>              // 窗口部件
#include <QMouseEvent>          // 鼠标事件
#include <QKeyEvent>            // 键盘事件（放置模式 Esc 取消）
#include <QGraphicsRectItem>    // 矩形图形项
#include <QGraphicsTextItem>    // 文本图形项
#include <QGraphicsSceneMouseEvent> // 图形场景鼠标事件
#include <QPainter>             // 画家（绘图）
#include <QPen>                 // 画笔
#include <QObject>             // 对象类

// 设备类型名称
struct DeletedEquipmentItem {
    int itemType;  // 0: EquipmentBlock, 1: PartitionLine, 2: CategoryBox, 3: TextLabel, 4: SegmentationLine
    int equipType; // 设备类型枚举 EquipmentType
    QString name;
    QString info;
    QStringList imagePaths;
    QString equipColor;
    qreal x, y, w, h;
    bool isHorizontal;
    qreal sceneW, sceneH;
    QString title;
    int fontSize;
    QString labelColor;
    QString parentTitle;  // 如果是分类框的子设备，记录父分类框标题
};

struct DeletedCategoryChild {
    QString name;
    qreal x, y;
    int equipType;
};
#include <QBrush>              // 画刷
#include <QFont>               // 字体
#include <QStringList>         // 字符串列表
#include <QRectF>              // 浮点矩形
#include <QPointF>             // 浮点坐标点
#include <QPainterPath>        // 画家路径
#include <QStyleOptionGraphicsItem> // 图形项样式选项
#include <QLineF>              // 浮点直线
#include <QInputDialog>        // 输入对话框
#include <QMessageBox>         // 消息对话框
#include <QtMath>              // 数学函数

/// 设备拖拽时使用的MIME类型标识
static const QString EQUIPMENT_DRAG_MIME_TYPE = "application/x-equipment-type";

/**
 * @brief 设备定义结构体
 * 用于定义系统中可用的设备类型
 */
struct EquipmentDef {
    int type;          //!< 设备类型编号 (1-18)
    QString name;      //!< 设备名称
    QString icon;      //!< 设备图标（文本形式）
    QColor color;      //!< 设备默认颜色
};

/**
 * @brief 全局设备列表
 * 包含系统中所有预定义的设备类型
 * 类型编号对应关系：
 * 1-水轮发电机 2-风力发电机 3-火力发电机 4-变压器 5-调速器 6-刹车设备
 * 7-断路器 8-隔离开关 9-接地刀 10-电压互感器 11-电流互感器
 * 12-阀门 13-水泵 14-电动机 15-熔断器 16-避雷器 17-电容器 18-母线 19-机旁柜
 */
static const QList<EquipmentDef> g_equipmentList = {
    { 1, QString::fromUtf8("水轮发电机"), QString("≋G"), QColor("#2196F3") },
    { 2, QString::fromUtf8("风力发电机"), QString("⍱"), QColor("#4CAF50") },
    { 3, QString::fromUtf8("火力发电机"), QString("🔥G"), QColor("#E74C3C") },
    { 4, QString::fromUtf8("变压器"), QString("⊃⊃"), QColor("#E67E22") },
    { 5, QString::fromUtf8("调速器"), QString("⚙↕"), QColor("#9B59B6") },
    { 6, QString::fromUtf8("刹车设备"), QString("◉║"), QColor("#E74C3C") },
    { 7, QString::fromUtf8("断路器"), QString("╲○"), QColor("#3498DB") },
    { 8, QString::fromUtf8("隔离开关"), QString("╱○"), QColor("#1ABC9C") },
    { 9, QString::fromUtf8("接地刀"), QString("╱⊥"), QColor("#F39C12") },
    { 10, QString::fromUtf8("电压互感器"), QString("(V)"), QColor("#8E44AD") },
    { 11, QString::fromUtf8("电流互感器"), QString("(A)"), QColor("#2980B9") },
    { 12, QString::fromUtf8("阀门"), QString("╳"), QColor("#16A085") },
    { 13, QString::fromUtf8("水泵"), QString("○▷"), QColor("#00BCD4") },
    { 14, QString::fromUtf8("电动机"), QString("(M)"), QColor("#FF5722") },
    { 15, QString::fromUtf8("熔断器"), QString("[~]"), QColor("#795548") },
    { 16, QString::fromUtf8("避雷器"), QString("⚡⊥"), QColor("#FFC107") },
    { 17, QString::fromUtf8("电容器"), QString("┤├"), QColor("#607D8B") },
    { 18, QString::fromUtf8("母线"), QString("═╪═"), QColor("#D32F2F") },
    { 19, QString::fromUtf8("机旁柜"), QString("▣◉■"), QColor("#546E7A") }
};

/**
 * @brief 安全删除图形项
 * @param scene 图形场景指针
 * @param item 要删除的图形项指针
 * 
 * 递归删除item及其所有子项，先从场景中移除再delete，
 * 避免内存泄漏和悬挂指针问题
 */
inline void safeDeleteItem(QGraphicsScene *scene, QGraphicsItem *item){
    if (!item || !scene) return;
    // 递归删除所有子项
    for (QGraphicsItem *child : item->childItems()) {
        safeDeleteItem(scene, child);
    }
    // 从场景中移除
    if (item->scene() == scene) {
        scene->removeItem(item);
    }
    item->setParentItem(nullptr);
    delete item;
}

/**
 * @brief 取“顶层”选中项
 * @param scene 图形场景
 * @return 去掉父项也被选中的子项后的选中列表
 *
 * safeDeleteItem 会递归删除子项，如果父项与子项同时被选中，
 * 直接遍历 selectedItems() 会把子项删除两次（悬空指针）。
 * 所有删除入口都应先经过本函数。
 */
QList<QGraphicsItem*> selectedTopLevelItems(QGraphicsScene *scene);

// ============================================================================
// 图形项类声明
// ============================================================================

/**
 * @class EquipmentBlockItem
 * @brief 设备方块图形项
 * 
 * 表示电力系统中的设备单元，具有以下特性：
 * - 可拖拽移动位置
 * - 可通过右下角按钮调整大小
 * - 支持显示设备类型对应的图标
 * - 支持拖拽到其他分类框中
 */
class EquipmentBlockItem : public QGraphicsRectItem
{
public:
    // 公共成员变量
    int equipType;                    //!< 设备类型编号 (0=普通方块, 1-18=设备类型)
    QString equipName;                //!< 设备名称
    QString equipInfo;                //!< 设备详细信息
    QStringList equipImagePaths;      //!< 设备图片路径列表
    QColor equipColor;                //!< 设备颜色
    QGraphicsTextItem *nameLabel;     //!< 设备名称标签
    QRectF plusBtnRect;               //!< 放大按钮区域
    QRectF minusBtnRect;              //!< 缩小按钮区域

    // 构造函数
    /**
     * @brief 构造设备方块
     * @param name 设备名称
     * @param x 初始X坐标
     * @param y 初始Y坐标
     * @param w 宽度
     * @param h 高度
     * @param parent 父图形项
     * @param type 设备类型 (0-18)
     */
    EquipmentBlockItem(const QString &name, qreal x, qreal y, qreal w, qreal h,
                       QGraphicsItem *parent = nullptr, int type = 0);
    
    // 公共方法
    void setEquipmentColor(const QColor &color);           //!< 设置设备颜色
    static QColor getDefaultColorForType(int type);         //!< 获取设备类型默认颜色
    static QString getNameForType(int type);                 //!< 获取设备类型名称
    void updateTheme(bool isDark);                          //!< 更新主题（明暗色）
    void updateLabelPosition();                             //!< 更新标签位置
    void setEquipmentName(const QString &name);            //!< 设置设备名称
    void updateSizeBtnRects();                              //!< 更新大小调整按钮区域

protected:
    // 重写Qt事件处理函数
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;
    QVariant itemChange(GraphicsItemChange change, const QVariant &value) override;
    QRectF boundingRect() const override;
    QPainterPath shape() const override;
    void hoverMoveEvent(QGraphicsSceneHoverEvent *event) override;
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event) override;

private:
    // 私有方法
    void drawEquipmentIcon(QPainter *painter, const QRectF &r);  //!< 绘制设备图标
    int detectEdges(const QPointF &p) const;                      //!< 检测鼠标所在边缘
    Qt::CursorShape cursorForEdges(int edges) const;               //!< 根据边缘返回光标形状
    
    // 私有成员变量
    int resizeEdges;           //!< 当前调整大小的边缘方向
    QPointF lastMousePos;      //!< 上次鼠标位置（用于计算拖拽增量）
};


/**
 * @class TextLabelItem
 * @brief 文字标签图形项
 * 
 * 用于在场景中显示可编辑的文字标签，
 * 支持拖拽移动位置，双击编辑文字内容
 */
class TextLabelItem : public QGraphicsRectItem
{
public:
    QString labelText;             //!< 标签文字内容
    QGraphicsTextItem *textItem;   //!< 实际显示的文本项
    int labelFontSize;             //!< 字体大小
    QColor labelColor;             //!< 文字颜色

    /**
     * @brief 构造文字标签
     * @param text 初始文字内容
     * @param x X坐标
     * @param y Y坐标
     * @param fontSize 字体大小
     * @param color 文字颜色
     * @param parent 父图形项
     */
    TextLabelItem(const QString &text, qreal x, qreal y, int fontSize = 14,
                  const QColor &color = QColor("#2c3e50"), QGraphicsItem *parent = nullptr);
    
    void updateRect();                //!< 更新边框大小以适应文字
    void setLabelText(const QString &text);     //!< 设置标签文字
    void setLabelFontSize(int size);             //!< 设置字体大小
    void setLabelColor(const QColor &color);     //!< 设置文字颜色
    void updateTheme(bool isDark);               //!< 更新主题

protected:
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event) override;
    QVariant itemChange(GraphicsItemChange change, const QVariant &value) override;
    QRectF boundingRect() const override;
    void hoverMoveEvent(QGraphicsSceneHoverEvent *event) override;
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;

private:
    QRectF resizeHandleRect() const;

    bool resizing;
    QPointF lastMousePos;
};


/**
 * @class PartitionLineItem
 * @brief 分区线图形项
 * 
 * 用于将设备房划分为不同区域，
 * 分为横向分区线和纵向分区线两种
 */
class PartitionLineItem : public QGraphicsLineItem
{
public:
    bool isHorizontal;      //!< 是否为横向分区线
    qreal sceneW;           //!< 场景宽度
    qreal sceneH;           //!< 场景高度

    /**
     * @brief 构造分区线
     * @param horizontal 是否为横向
     * @param position 线条位置（横向为Y坐标，纵向为X坐标）
     * @param sw 场景宽度
     * @param sh 场景高度
     * @param parent 父图形项
     */
    PartitionLineItem(bool horizontal, qreal position, qreal sw, qreal sh,
                      QGraphicsItem *parent = nullptr);
    
    void updateSceneBounds(qreal sw, qreal sh);   //!< 更新场景边界
    void updateTheme(bool isDark);                //!< 更新主题

protected:
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;
    QVariant itemChange(GraphicsItemChange change, const QVariant &value) override;
};


/**
 * @class SegmentationLineItem
 * @brief 自由分割线图形项
 * 
 * 端点可拖拽的任意角度分割线，
 * 用于创建不规则的分隔区域
 */
class SegmentationLineItem : public QGraphicsLineItem
{
public:
    /** 调整手柄类型 */
    enum { None, Start, End } resizeHandle;
    /** 线条模式 */
    enum LineMode { Free = 0, Horizontal = 1, Vertical = 2 };

    /**
     * @brief 构造自由分割线
     * @param x 起点X坐标
     * @param y 起点Y坐标
     * @param dx 终点相对X偏移
     * @param dy 终点相对Y偏移
     * @param mode 线条模式 (0:自由, 1:水平, 2:垂直)
     * @param parent 父图形项
     */
    SegmentationLineItem(qreal x, qreal y, qreal dx, qreal dy, int mode = 0, QGraphicsItem *parent = nullptr);
    
    void updateTheme(bool isDark);   //!< 更新主题
    int lineMode;                   //!< 线条模式

protected:
    QRectF boundingRect() const override;
    QPainterPath shape() const override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;
};


/**
 * @class CategoryBoxItem
 * @brief 分类框图形项
 * 
 * 用于将多个设备分组管理的容器框，
 * 支持添加/删除子设备，自动布局
 */
class CategoryBoxItem : public QGraphicsRectItem
{
public:
    /**
     * @brief 构造分类框
     * @param x X坐标
     * @param y Y坐标
     * @param w 宽度
     * @param h 高度
     * @param parent 父图形项
     */
    explicit CategoryBoxItem(qreal x, qreal y, qreal w, qreal h, QGraphicsItem *parent = nullptr);
    
    QString title() const;                    //!< 获取标题
    void setTitle(const QString &t);         //!< 设置标题
    void addChildEquipment(const QString &name);  //!< 添加子设备
    void layoutChildren();                   //!< 布局子设备
    void notifyChildrenChanged();            //!< 通知子设备已改变
    void updateTheme(bool isDark);           //!< 更新主题

protected:
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event) override;
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;
    void paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) override;
    QRectF boundingRect() const override;

private:
    void updateButtonRects();    //!< 更新按钮区域
    
    bool resizing;               //!< 是否正在调整大小
    QPointF lastMousePos;        //!< 上次鼠标位置
    QGraphicsTextItem *titleItem;    //!< 标题文本项
    QRectF addBtnRect;           //!< 添加按钮区域
    QRectF removeBtnRect;        //!< 删除按钮区域
};

// ============================================================================
// 数据持久化函数声明
// ============================================================================

/**
 * @brief 获取设备房数据文件路径
 * @return JSON数据文件的完整路径
 */
QString getEquipmentRoomDataPath();

/**
 * @brief 保存设备房数据到JSON文件
 * @param scene 图形场景指针
 * @param sceneWidth 场景宽度
 * @param sceneHeight 场景高度
 * @param dialogWidth 对话框宽度
 * @param dialogHeight 对话框高度
 */
void saveEquipmentRoomData(QGraphicsScene *scene, qreal sceneWidth, qreal sceneHeight, int dialogWidth = 0, int dialogHeight = 0);

/**
 * @brief 获取设备房数据的JSON字符串（不写入文件，用于比较）
 * @param scene 图形场景指针
 * @param sceneWidth 场景宽度
 * @param sceneHeight 场景高度
 * @param dialogWidth 对话框宽度
 * @param dialogHeight 对话框高度
 * @return JSON格式的场景数据字符串
 */
QString getEquipmentRoomDataJson(QGraphicsScene *scene, qreal sceneWidth, qreal sceneHeight, int dialogWidth, int dialogHeight);

/**
 * @brief 从JSON文件加载设备房数据
 * @param scene 图形场景指针
 * @param sceneWidth 场景宽度
 * @param sceneHeight 场景高度
 * @param dialogWidth 对话框宽度（输出参数）
 * @param dialogHeight 对话框高度（输出参数）
 */
void loadEquipmentRoomData(QGraphicsScene *scene, qreal sceneWidth, qreal sceneHeight, int *dialogWidth = nullptr, int *dialogHeight = nullptr, qreal *savedSceneWidth = nullptr, qreal *savedSceneHeight = nullptr);


// ============================================================================
// 图形视图类声明
// ============================================================================

/**
 * @class EquipmentGraphicsView
 * @brief 设备房图形视图
 * 
 * 继承自QGraphicsView，提供设备房的显示和交互功能：
 * - 支持从设备面板拖拽设备到场景
 * - 支持放置模式（从工具栏放置设备）
 * - 背景矩形管理
 */
class EquipmentGraphicsView : public QGraphicsView
{
    Q_OBJECT
public:
    /**
     * @brief 构造图形视图
     * @param scene 关联的图形场景
     * @param parent 父窗口部件
     */
    explicit EquipmentGraphicsView(QGraphicsScene *scene, QWidget *parent = nullptr);
    
    void enterPlacingMode(int equipType);      //!< 进入放置模式
    void finishPlacing();                       //!< 结束放置模式
    void setBackgroundRectItem(QGraphicsRectItem *bg);  //!< 设置背景矩形
    void zoomIn();                              //!< 放大视图
    void zoomOut();                             //!< 缩小视图
    void resetZoom();                           //!< 重置缩放
    void setZoom(qreal zoom);                   //!< 设置到指定缩放比例（自动夹紧到 10%~500%）
    qreal getCurrentZoom() const { return m_zoomFactor; }  //!< 获取当前缩放比例
    
signals:
    void zoomChanged(qreal zoomFactor);         //!< 缩放比例变化信号
    void sceneContentChanged();                 //!< 场景内容变化（新增/删除设备等），供状态栏刷新

protected:
    // 事件处理
    void mousePressEvent(QMouseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    QGraphicsRectItem *bgRectItem;  //!< 背景矩形项
    bool isPlacingMode;             //!< 是否处于放置模式
    int placingEquipType;           //!< 正在放置的设备类型
    qreal m_zoomFactor;            //!< 当前缩放比例
};

// ============================================================================
// EquipmentRoomManager - 设备室管理器类
// ============================================================================

#include "undocommand.h"

class ElaText;
class EquipmentRoomManager : public QObject
{
    Q_OBJECT
public:
    explicit EquipmentRoomManager(QObject *parent = nullptr);
    ~EquipmentRoomManager();

signals:
    void sceneSizeChanged(qreal width, qreal height);

public:
    QDialog* dialog;
    QGraphicsScene* scene;
    QGraphicsRectItem* bgRect;
    ElaText* infoLabel;  //!< 底部操作提示标签
    QList<DeletedEquipmentItem> copiedItems;  //!< 复制缓存项
    QList<QList<DeletedCategoryChild>> copiedChildren; //!< 复制缓存子项
    int dialogWidth;
    int dialogHeight;
    qreal viewZoom;        //!< 保存时的视图缩放比例
    QPointF viewCenter;    //!< 保存时的视图中心位置
    bool isModified;  //!< 布局是否已修改未保存
    bool isInkMode;   //!< 是否开启水墨模式
    bool isSceneSizeLocked;  //!< 场景大小是否被用户锁定（手动调整过）
    CommandManager* cmdManager;  //!< 撤销/重做命令管理器

    void reset();

    // 统一的复制粘贴逻辑
    static void performCopy(QGraphicsScene* scene);
    static void performPaste(QGraphicsScene* scene, const QPointF& mousePos = QPointF());
};

// ============================================================================
// 全局设备室管理器实例
// ============================================================================
extern EquipmentRoomManager g_equipmentRoomManager;

#endif // EQUI_EQUIPMENTROOM_H
