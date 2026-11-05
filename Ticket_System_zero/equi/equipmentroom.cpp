/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
/**
 * @file equipmentroom.cpp
 * @brief 设备房图形界面组件实现文件
 * 
 * 本文件包含以下类的具体实现：
 * - EquipmentBlockItem: 设备方块
 * - TextLabelItem: 文字标签
 * - PartitionLineItem: 分区线
 * - SegmentationLineItem: 自由分割线
 * - CategoryBoxItem: 分类框
 * - 数据持久化函数
 */

#include <QTextDocument>
#include <QTextOption>
#include <QRandomGenerator>
#include <QFont>
#include <QSet>

#include "equi/equipmentroom.h"
#include "equi/equipmentinfodialog.h"

#include "ElaTheme.h"
#include "ElaText.h"
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QGraphicsDropShadowEffect>
#include <QInputDialog>
#include <QMessageBox>
#include <QtMath>
#include <QPainterPathStroker>
#include <QLineF>
#include <QFileDialog>
#include <QSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QDialogButtonBox>
#include <QDesktopServices>
#include <QUrl>
#include <QRegExp>
#include <QFileInfo>
#include <QPixmap>
#include <QColorDialog>
#include <QPushButton>

// ============================================================================
// 通用辅助函数
// ============================================================================

/**
 * @brief 取“顶层”选中项
 *
 * safeDeleteItem() 会递归删除子项；如果分类框和框内设备同时被选中，
 * 直接遍历 selectedItems() 会把同一个子项删除两次（第二次是悬空指针）。
 */
QList<QGraphicsItem*> selectedTopLevelItems(QGraphicsScene *scene)
{
    QList<QGraphicsItem*> result;
    if (!scene) {
        return result;
    }

    const QList<QGraphicsItem*> selected = scene->selectedItems();
    QSet<QGraphicsItem*> selectedSet;
    for (QGraphicsItem *item : selected) {
        selectedSet.insert(item);
    }

    for (QGraphicsItem *item : selected) {
        if (!item || item->zValue() <= -100) {
            continue;   // 背景矩形不参与删除
        }
        bool parentSelected = false;
        for (QGraphicsItem *parent = item->parentItem(); parent; parent = parent->parentItem()) {
            if (selectedSet.contains(parent)) {
                parentSelected = true;
                break;
            }
        }
        if (!parentSelected) {
            result.append(item);
        }
    }
    return result;
}

// ============================================================================
// EquipmentBlockItem - 设备方块类的实现
// ============================================================================

/**
 * @brief 设备方块构造函数
 * @param name 设备名称
 * @param x 初始X坐标
 * @param y 初始Y坐标
 * @param w 宽度
 * @param h 高度
 * @param parent 父图形项
 * @param type 设备类型 (0=普通方块, 1-18=设备类型)
 * 
 * 初始化设备方块，设置：
 * - 位置和尺寸
 * - 默认颜色（根据设备类型）
 * - 阴影效果
 * - 名称标签
 * - 交互标志（可移动、可选择）
 */
EquipmentBlockItem::EquipmentBlockItem(const QString &name, qreal x, qreal y, qreal w, qreal h,
                                       QGraphicsItem *parent, int type)
    : QGraphicsRectItem(0, 0, w, h, parent), resizeEdges(0), equipType(type)
{
    equipName = name;
    // 根据设备类型获取默认颜色
    equipColor = getDefaultColorForType(type);
    setPos(x, y);
    setPen(Qt::NoPen);                  // 无边框
    setBrush(Qt::NoBrush);              // 关键：设为无填充，只显示图标线条
    
    // 设置交互标志
    setFlag(QGraphicsItem::ItemIsMovable);           // 可拖拽移动
    setFlag(QGraphicsItem::ItemIsSelectable);       // 可选中
    setFlag(QGraphicsItem::ItemSendsGeometryChanges); // 发送几何变化通知
    setAcceptHoverEvents(true);                      // 接受悬停事件

    // 分类框内的设备由分类框自动排列（不单独拖动），避免"拖完下次打开又跑回去"
    if (parent && dynamic_cast<CategoryBoxItem *>(parent)) {
        setFlag(QGraphicsItem::ItemIsMovable, false);
        setCursor(Qt::ArrowCursor);
    }

    // 添加阴影效果
    QGraphicsDropShadowEffect *shadow = new QGraphicsDropShadowEffect;
    shadow->setBlurRadius(15);
    shadow->setColor(QColor(0, 0, 0, 40));
    shadow->setOffset(0, 4);
    setGraphicsEffect(shadow);

    // 创建设备名称标签
    nameLabel = new QGraphicsTextItem(name, this);
    nameLabel->setDefaultTextColor(Qt::black); // 统一使用黑色文字
    QFont font("Microsoft YaHei", 9);
    font.setBold(true);
    nameLabel->setFont(font);
    updateLabelPosition();
    updateSizeBtnRects();

    // 如果是设备类型（非0），显示标签
    if (equipType != 0) {
        nameLabel->setVisible(true);
    }
    setToolTip(name);
    setCursor(Qt::OpenHandCursor);
}

/**
 * @brief 设置设备颜色
 * @param color 新的颜色值
 */
void EquipmentBlockItem::setEquipmentColor(const QColor &color) {
    equipColor = color;
    setBrush(QBrush(color));
}

/**
 * @brief 获取设备类型对应的默认颜色
 * @param type 设备类型编号 (1-18)
 * @return 对应的默认颜色
 * 
 * 颜色编码对应关系：
 * 1-蓝色 2-绿色 3-橙色 4-紫色 5-红色 6-蓝色(浅) 7-青色
 * 8-橙黄 9-紫色 10-蓝色(深) 11-青绿 12-天蓝 13-橙红 14-棕色
 * 15-黄色 16-灰蓝 17-红色 18-蓝灰
 */
QColor EquipmentBlockItem::getDefaultColorForType(int type) {
    switch (type) {
        case 1: return QColor("#2196F3");
        case 2: return QColor("#4CAF50"); // 风力发电机
        case 3: return QColor("#E74C3C"); // 火力发电机
        case 4: return QColor("#E67E22");
        case 5: return QColor("#9B59B6");
        case 6: return QColor("#E74C3C");
        case 7: return QColor("#3498DB");
        case 8: return QColor("#1ABC9C");
        case 9: return QColor("#F39C12");
        case 10: return QColor("#8E44AD");
        case 11: return QColor("#2980B9");
        case 12: return QColor("#16A085");
        case 13: return QColor("#00BCD4");
        case 14: return QColor("#FF5722");
        case 15: return QColor("#795548");
        case 16: return QColor("#FFC107");
        case 17: return QColor("#607D8B");
        case 18: return QColor("#D32F2F");
        case 19: return QColor("#546E7A"); // 机旁柜
        default: return QColor("#85C1E9");
    }
}

/**
 * @brief 获取设备类型对应的默认名称
 * @param type 设备类型编号 (1-18)
 * @return 设备类型的中文名称
 */
QString EquipmentBlockItem::getNameForType(int type) {
    switch (type) {
        case 1: return QString::fromUtf8("水轮发电机");
        case 2: return QString::fromUtf8("风力发电机");
        case 3: return QString::fromUtf8("火力发电机");
        case 4: return QString::fromUtf8("变压器");
        case 5: return QString::fromUtf8("调速器");
        case 6: return QString::fromUtf8("刹车设备");
        case 7: return QString::fromUtf8("断路器");
        case 8: return QString::fromUtf8("隔离开关");
        case 9: return QString::fromUtf8("接地刀");
        case 10: return QString::fromUtf8("电压互感器");
        case 11: return QString::fromUtf8("电流互感器");
        case 12: return QString::fromUtf8("阀门");
        case 13: return QString::fromUtf8("水泵");
        case 14: return QString::fromUtf8("电动机");
        case 15: return QString::fromUtf8("熔断器");
        case 16: return QString::fromUtf8("避雷器");
        case 17: return QString::fromUtf8("电容器");
        case 18: return QString::fromUtf8("母线");
        case 19: return QString::fromUtf8("机旁柜");
        default: return QString::fromUtf8("设备");
    }
}

/**
 * @brief 更新主题（明暗色模式）
 * @param isDark 是否为深色模式
 */
void EquipmentBlockItem::updateTheme(bool isDark) {
    if (nameLabel) nameLabel->setDefaultTextColor(Qt::black); // 保持黑色
    update();
}

/**
 * @brief 更新标签位置
 * 
 * 根据方块尺寸和设备类型，调整标签在方块中的位置：
 * - 设备类型：标签位于底部
 * - 普通方块：标签居中
 */
void EquipmentBlockItem::updateLabelPosition() {
    if (!nameLabel) return;
    QRectF r = rect();
    
    // 设置文字对齐方式为居中
    QTextOption opt = nameLabel->document()->defaultTextOption();
    opt.setAlignment(Qt::AlignCenter);
    nameLabel->document()->setDefaultTextOption(opt);
    
    nameLabel->setTextWidth(r.width());
    
    // 水墨模式下使用楷体
    QFont font = nameLabel->font();
    if (g_equipmentRoomManager.isInkMode) {
        font.setFamily(QString::fromUtf8("楷体"));
        font.setBold(true);
    } else {
        font.setFamily(QString::fromUtf8("Microsoft YaHei"));
        font.setBold(false);
    }
    nameLabel->setFont(font);

    QRectF textRect = nameLabel->boundingRect();
    
    // 图标占上方 65%，文字占下方 35%
    qreal tx = 0; 
    qreal ty = r.height() * 0.65 + (r.height() * 0.35 - textRect.height()) / 2;
    
    nameLabel->setPos(tx, ty);
}

/**
 * @brief 设置设备名称
 * @param name 新的设备名称
 */
void EquipmentBlockItem::setEquipmentName(const QString &name) {
    equipName = name;
    if (nameLabel) {
        nameLabel->setPlainText(name);
        updateLabelPosition();
    }
    setToolTip(name);
}

/**
 * @brief 更新大小调整按钮区域
 * 
 * 计算并更新加减按钮的矩形区域
 */
void EquipmentBlockItem::updateSizeBtnRects() {
    QRectF r = rect();
    qreal btnSize = 14.0;
    qreal padding = 3.0;
    qreal gap = 2.0;
    // 加号按钮在右边，减号按钮在加号左边
    plusBtnRect  = QRectF(r.right() - padding - btnSize - gap - btnSize, r.top() + padding, btnSize, btnSize);
    minusBtnRect = QRectF(r.right() - padding - btnSize, r.top() + padding, btnSize, btnSize);
}

/**
 * @brief 绘制设备方块
 * @param painter 画家对象
 * @param option 样式选项
 * @param widget 窗口部件
 * 
 * 根据设备类型绘制不同的外观：
 * - 设备类型：绘制对应图标
 * - 普通方块：显示加减按钮
 */
void EquipmentBlockItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget) {
    Q_UNUSED(option);
    Q_UNUSED(widget);
    painter->setRenderHint(QPainter::Antialiasing);
    QRectF r = rect();

    if (r.width() > 10 && r.height() > 10) {
        if (nameLabel) nameLabel->setVisible(true);
        
        // 分割区域：上方 65% 绘图，下方 35% 留给文字
        QRectF iconRect = QRectF(r.left(), r.top(), r.width(), r.height() * 0.65);
        drawEquipmentIcon(painter, iconRect);
        
        if (isSelected()) {
            painter->setBrush(Qt::NoBrush);
            // 水墨模式使用朱砂红选中框，工业模式用蓝色
            QColor selectColor = g_equipmentRoomManager.isInkMode ? QColor("#B0313F") : QColor("#007AFF");
            painter->setPen(QPen(selectColor, 2, Qt::DashLine));
            painter->drawRoundedRect(r.adjusted(1, 1, -1, -1), 4, 4);
        }
    }
}

// 边缘检测常量定义
const int EdgeNone = 0;    // 无边缘
const int EdgeLeft = 1;    // 左边缘
const int EdgeRight = 2;  // 右边缘
const int EdgeTop = 4;     // 上边缘
const int EdgeBottom = 8; // 下边缘

/**
 * @brief 项位置变化事件处理
 * @param change 变化类型
 * @param value 新的值
 * @return 修改后的值
 * 
 * 限制设备方块在场景范围内移动
 */
QVariant EquipmentBlockItem::itemChange(GraphicsItemChange change, const QVariant &value) {
    if (!scene()) return QGraphicsRectItem::itemChange(change, value);
    
    if (change == ItemPositionChange) {
        g_equipmentRoomManager.isModified = true;
        QPointF newPos = value.toPointF();
        QRectF itemRect = rect();
        QGraphicsItem *p = parentItem();
        QRectF sceneRect = scene()->sceneRect();
        // 限制位置在场景范围内
        newPos.setX(qBound(sceneRect.left(), newPos.x(), sceneRect.right() - itemRect.width()));
        newPos.setY(qBound(sceneRect.top(), newPos.y(), sceneRect.bottom() - itemRect.height()));
        return newPos;
    }
    return QGraphicsRectItem::itemChange(change, value);
}

/**
 * @brief 获取边界矩形
 * @return 边界矩形（比实际矩形稍大）
 */
QRectF EquipmentBlockItem::boundingRect() const {
    const qreal margin = 8.0;
    return rect().adjusted(-margin, -margin, margin, margin);
}

/**
 * @brief 获取形状路径
 * @return 圆角矩形路径
 */
QPainterPath EquipmentBlockItem::shape() const {
    QPainterPath path;
    const qreal margin = 6.0;
    path.addRoundedRect(rect().adjusted(-margin, -margin, margin, margin), 4, 4);
    return path;
}

/**
 * @brief 检测鼠标位置所在的边缘
 * @param p 鼠标位置（局部坐标）
 * @return 边缘标志位组合
 */
int EquipmentBlockItem::detectEdges(const QPointF &p) const {
    QRectF r = rect();
    const qreal threshold = 8.0;
    QRectF expanded = r.adjusted(-threshold, -threshold, threshold, threshold);
    if (!expanded.contains(p)) return EdgeNone;
    int edges = EdgeNone;
    if (qAbs(p.x() - r.left()) < threshold) edges |= EdgeLeft;
    if (qAbs(p.x() - r.right()) < threshold) edges |= EdgeRight;
    if (qAbs(p.y() - r.top()) < threshold) edges |= EdgeTop;
    if (qAbs(p.y() - r.bottom()) < threshold) edges |= EdgeBottom;
    return edges;
}

/**
 * @brief 根据边缘获取对应的光标形状
 * @param edges 边缘标志位
 * @return Qt光标形状
 */
Qt::CursorShape EquipmentBlockItem::cursorForEdges(int edges) const {
    bool l = edges & EdgeLeft, r = edges & EdgeRight;
    bool t = edges & EdgeTop, b = edges & EdgeBottom;
    if ((t && l) || (b && r)) return Qt::SizeFDiagCursor;  // 左上-右下
    if ((t && r) || (b && l)) return Qt::SizeBDiagCursor;  // 右上-左下
    if (l || r) return Qt::SizeHorCursor;                   // 水平调整
    if (t || b) return Qt::SizeVerCursor;                   // 垂直调整
    return Qt::OpenHandCursor;
}

/**
 * @brief 鼠标悬停事件
 * @param event 鼠标事件
 * 
 * 根据鼠标位置动态改变光标形状，提示用户可调整大小
 */
void EquipmentBlockItem::hoverMoveEvent(QGraphicsSceneHoverEvent *event) {
    int edges = detectEdges(event->pos());
    setCursor(edges ? cursorForEdges(edges) : Qt::OpenHandCursor);
}

/**
 * @brief 鼠标按下事件
 * @param event 鼠标事件
 * 
 * 处理：
 * - 加号按钮点击：放大方块
 * - 减号按钮点击：缩小方块
 * - 边缘拖拽：调整大小
 * - 其他：移动方块
 */
void EquipmentBlockItem::mousePressEvent(QGraphicsSceneMouseEvent *event) {
    setFocus();
    QPointF pos = event->pos();
    updateSizeBtnRects();

    // 点击加号按钮：放大
    if (plusBtnRect.contains(pos)) {
        const qreal step = 10.0;
        QRectF newRect = rect();
        newRect.setWidth(newRect.width() + step);
        newRect.setHeight(newRect.height() + step);
        setRect(newRect);
        updateLabelPosition();
        updateSizeBtnRects();
        update();
        return;
    }
    // 点击减号按钮：缩小
    if (minusBtnRect.contains(pos)) {
        const qreal step = 10.0;
        QRectF newRect = rect();
        newRect.setWidth(qMax(40.0, newRect.width() - step));
        newRect.setHeight(qMax(30.0, newRect.height() - step));
        setRect(newRect);
        updateLabelPosition();
        updateSizeBtnRects();
        update();
        return;
    }
    // 检测是否在边缘上进行大小调整
    resizeEdges = detectEdges(pos);
    if (resizeEdges) {
        lastMousePos = event->scenePos();
        setCursor(cursorForEdges(resizeEdges));
        event->accept();
        return;
    }
    // 否则进入移动模式
    setCursor(Qt::ClosedHandCursor);
    QGraphicsRectItem::mousePressEvent(event);
}

/**
 * @brief 鼠标移动事件
 * @param event 鼠标事件
 * 
 * 根据当前resizeEdges状态处理：
 * - 大小调整：拖拽边缘改变尺寸
 * - 移动：拖拽整个方块
 */
void EquipmentBlockItem::mouseMoveEvent(QGraphicsSceneMouseEvent *event) {
    if (resizeEdges) {
        // 调整大小模式
        QPointF delta = event->scenePos() - lastMousePos;
        QRectF newRect = rect();
        QPointF newPos = pos();
        const qreal minW = 40.0;
        const qreal minH = 30.0;

        if (resizeEdges & EdgeRight) newRect.setWidth(qMax(minW, newRect.width() + delta.x()));
        if (resizeEdges & EdgeBottom) newRect.setHeight(qMax(minH, newRect.height() + delta.y()));
        if (resizeEdges & EdgeLeft) {
            qreal dx = delta.x();
            if (newRect.width() - dx < minW) dx = newRect.width() - minW;
            newRect.setWidth(newRect.width() - dx);
            newPos.setX(newPos.x() + dx);
        }
        if (resizeEdges & EdgeTop) {
            qreal dy = delta.y();
            if (newRect.height() - dy < minH) dy = newRect.height() - minH;
            newRect.setHeight(newRect.height() - dy);
            newPos.setY(newPos.y() + dy);
        }
        setRect(newRect);
        setPos(newPos);
        updateLabelPosition();
        updateSizeBtnRects();
        lastMousePos = event->scenePos();
    } else {
        QGraphicsRectItem::mouseMoveEvent(event);
    }
}

/**
 * @brief 鼠标释放事件
 * @param event 鼠标事件
 */
void EquipmentBlockItem::mouseReleaseEvent(QGraphicsSceneMouseEvent *event) {
    resizeEdges = EdgeNone;
    setCursor(parentItem() ? Qt::ArrowCursor : Qt::OpenHandCursor);
    QGraphicsRectItem::mouseReleaseEvent(event);

    // 分类框内的设备改过尺寸后重新排列，避免与相邻设备重叠
    if (CategoryBoxItem *box = dynamic_cast<CategoryBoxItem *>(parentItem())) {
        box->layoutChildren();
    }
}

/**
 * @brief 双击编辑设备信息
 */
void EquipmentBlockItem::mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event)
{
    Q_UNUSED(event);
    
    // 获取父窗口
    QGraphicsScene *sc = scene();
    if (!sc) return;
    
    QList<QGraphicsView*> views = sc->views();
    QWidget *parentWidget = nullptr;
    for (QGraphicsView *view : views) {
        parentWidget = view;
        break;
    }
    
    if (!parentWidget) return;
    
    // 使用独立的对话框类
    EquipmentInfoDialog dlg(equipName, equipInfo, equipImagePaths, 
                          equipColor, rect().size().toSize(), parentWidget);
    
    if (dlg.exec() == QDialog::Accepted) {
        g_equipmentRoomManager.isModified = true;
        QString newName = dlg.getEquipmentName();
        if (!newName.isEmpty()) {
            setEquipmentName(newName);
        }
        
        equipInfo = dlg.getEquipmentInfo();
        equipImagePaths = dlg.getImagePaths();
        setEquipmentColor(dlg.getEquipmentColor());
        
        QSize newSize = dlg.getEquipmentSize();
        setRect(0, 0, newSize.width(), newSize.height());
        updateLabelPosition();
    }
}

/**
 * @brief 根据equipType绘制不同的设备图标
 * @param painter 画家对象
 * @param r 绘制区域
 * - 1 (水轮发电机)：圆形+波浪+G字母
 * - 6 (断路器)：竖线+弧形
 * - 13 (电动机)：圆形+M字母
 * - 17 (母线)：水平线+垂直分支
 * - 其他：简单圆形
 */
/**
 * @brief 绘制具有水墨笔触感的线条
 * 
 * 通过增加随机波动模拟手绘效果
 */
void drawInkLine(QPainter* painter, const QPointF& p1, const QPointF& p2, qreal jitterSize = 0.8)
{
    QLineF line(p1, p2);
    qreal len = line.length();
    if (len < 1) return;

    int segments = qMax(2, static_cast<int>(len / 15.0)); // 每 15 像素一个分段
    QPainterPath path;
    path.moveTo(p1);

    for (int i = 1; i < segments; ++i) {
        qreal t = static_cast<qreal>(i) / segments;
        QPointF pt = line.pointAt(t);
        
        // 增加随机偏移
        qreal jx = (QRandomGenerator::global()->generateDouble() - 0.5) * jitterSize * 2;
        qreal jy = (QRandomGenerator::global()->generateDouble() - 0.5) * jitterSize * 2;
        path.lineTo(pt + QPointF(jx, jy));
    }
    path.lineTo(p2);
    painter->drawPath(path);
}

void EquipmentBlockItem::drawEquipmentIcon(QPainter *painter, const QRectF &r) {
    QColor textColor = QColor("#1A1A1A"); // 浓墨
    qreal iconWidth = r.width() * 0.8;
    qreal iconHeight = r.height() * 0.8;
    qreal iconSize = qMin(iconWidth, iconHeight);
    qreal cx = r.center().x();
    qreal cy = r.center().y();
    int fontSize = qBound(6, static_cast<int>(iconSize * 0.15), 14);
    qreal lineWidth = qMax(1.2, iconSize * 0.08); // 略微加粗模拟笔锋
    
    painter->setPen(QPen(textColor, lineWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter->setBrush(Qt::NoBrush); 

    // 使用 drawInkLine 替换原生绘制
    auto drawLineInk = [&](const QPointF& a, const QPointF& b) {
        if (g_equipmentRoomManager.isInkMode) {
            drawInkLine(painter, a, b);
        } else {
            painter->drawLine(a, b);
        }
    };

    switch (equipType) {
        case 1: { // 水轮发电机 (全新设计，类似水车)
            // 画外环 - 水车主轮
            painter->setPen(QPen(textColor, lineWidth, Qt::DashLine, Qt::RoundCap, Qt::RoundJoin));
            painter->drawEllipse(QPointF(cx, cy), iconSize * 0.35, iconSize * 0.35);
            
            // 画辐条
            for (int i = 0; i < 8; ++i) {
                qreal angle = i * M_PI / 4.0;
                qreal x1 = cx + iconSize * 0.05 * cos(angle);
                qreal y1 = cy + iconSize * 0.05 * sin(angle);
                qreal x2 = cx + iconSize * 0.35 * cos(angle);
                qreal y2 = cy + iconSize * 0.35 * sin(angle);
                drawLineInk(QPointF(x1, y1), QPointF(x2, y2));
            }
            
            // 中心轴
            painter->setPen(QPen(textColor, lineWidth * 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->drawEllipse(QPointF(cx, cy), iconSize * 0.05, iconSize * 0.05);
            
            // 水流示意
            painter->setPen(QPen(textColor, lineWidth * 0.6, Qt::DotLine, Qt::RoundCap, Qt::RoundJoin));
            drawLineInk(QPointF(cx - iconSize * 0.55, cy - iconSize * 0.1), QPointF(cx - iconSize * 0.35, cy - iconSize * 0.1));
            QPointF waveStart(cx - iconSize * 0.35, cy - iconSize * 0.1);
            for (int i = 0; i < 5; ++i) {
                drawLineInk(waveStart, QPointF(waveStart.x() + iconSize * 0.03, waveStart.y() + iconSize * 0.02 * (i % 2 == 0 ? 1 : -1)));
                waveStart = QPointF(waveStart.x() + iconSize * 0.03, waveStart.y() + iconSize * 0.02 * (i % 2 == 0 ? 1 : -1));
            }
            break;
        }
        case 2: { // 风力发电机
            // 塔架
            painter->setPen(QPen(textColor, lineWidth * 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            drawLineInk(QPointF(cx, cy + iconSize * 0.3), QPointF(cx, cy));
            
            // 风轮中心
            painter->setPen(QPen(textColor, lineWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->drawEllipse(QPointF(cx, cy), iconSize * 0.05, iconSize * 0.05);
            
            // 三叶片
            for (int i = 0; i < 3; ++i) {
                qreal angle = i * 2 * M_PI / 3.0;
                qreal bladeAngle = angle + M_PI / 6;
                drawLineInk(QPointF(cx, cy), QPointF(
                    cx + iconSize * 0.25 * cos(bladeAngle), 
                    cy + iconSize * 0.25 * sin(bladeAngle)
                ));
            }
            break;
        }
        case 3: { // 火力发电机 - 火焰加发电机
            // 锅炉部分
            painter->setPen(QPen(textColor, lineWidth * 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            drawLineInk(QPointF(cx - iconSize * 0.25, cy + iconSize * 0.25), QPointF(cx - iconSize * 0.25, cy - iconSize * 0.25));
            drawLineInk(QPointF(cx - iconSize * 0.25, cy - iconSize * 0.25), QPointF(cx - iconSize * 0.15, cy - iconSize * 0.25));
            
            // 烟囱
            painter->setPen(QPen(textColor, lineWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            drawLineInk(QPointF(cx - iconSize * 0.15, cy - iconSize * 0.25), QPointF(cx - iconSize * 0.15, cy - iconSize * 0.4));
            drawLineInk(QPointF(cx - iconSize * 0.12, cy - iconSize * 0.4), QPointF(cx - iconSize * 0.18, cy - iconSize * 0.4)); // 烟囱顶部
            painter->drawRect(QRectF(cx - iconSize * 0.15, cy - iconSize * 0.45, iconSize * 0.1, iconSize * 0.05));
            
            // 发电机体
            painter->setBrush(QColor("#3498DB")); // 发电机主体
            painter->setPen(QPen(textColor, lineWidth * 0.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->drawRect(QRectF(cx - iconSize * 0.1, cy - iconSize * 0.25, iconSize * 0.35, iconSize * 0.5));
            painter->setBrush(Qt::NoBrush);
            
            // 火焰动画 (静态火焰示意)
            painter->setPen(QPen(QColor("#E74C3C"), lineWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            drawLineInk(QPointF(cx - iconSize * 0.3, cy + iconSize * 0.15), QPointF(cx - iconSize * 0.35, cy + iconSize * 0.25));
            drawLineInk(QPointF(cx - iconSize * 0.32, cy + iconSize * 0.18), QPointF(cx - iconSize * 0.37, cy + iconSize * 0.28));
            drawLineInk(QPointF(cx - iconSize * 0.28, cy + iconSize * 0.12), QPointF(cx - iconSize * 0.33, cy + iconSize * 0.22));
            
            break;
        }
case 4: { // 变压器
            qreal w = iconSize * 0.35;
            qreal h = iconSize * 0.5;
            // 两个圆圈代表线圈
            painter->setPen(QPen(textColor, lineWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            drawLineInk(QPointF(cx, cy - h/2), QPointF(cx, cy - h/2 + h * 0.3));
            painter->drawEllipse(QPointF(cx, cy - h/2 + h * 0.2), w * 0.5, w * 0.4);
            drawLineInk(QPointF(cx, cy - h/2 + h * 0.5), QPointF(cx, cy - h/2 + h * 0.8));
            painter->drawEllipse(QPointF(cx, cy - h/2 + h * 0.7), w * 0.5, w * 0.4);
            drawLineInk(QPointF(cx, cy - h/2 + h), QPointF(cx, cy + h/2));
            break;
        }
        case 5: { // 调速器
            // 垂直轴 + 水平桨叶
            painter->setPen(QPen(textColor, lineWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            drawLineInk(QPointF(cx, cy - iconSize * 0.35), QPointF(cx, cy + iconSize * 0.35));
            drawLineInk(QPointF(cx - iconSize * 0.2, cy - iconSize * 0.2), QPointF(cx + iconSize * 0.2, cy - iconSize * 0.2));
            drawLineInk(QPointF(cx - iconSize * 0.2, cy + iconSize * 0.2), QPointF(cx + iconSize * 0.2, cy + iconSize * 0.2));
            // 上下箭头
            drawLineInk(QPointF(cx, cy - iconSize * 0.4), QPointF(cx - iconSize * 0.1, cy - iconSize * 0.25));
            drawLineInk(QPointF(cx - iconSize * 0.1, cy - iconSize * 0.25), QPointF(cx + iconSize * 0.1, cy - iconSize * 0.25));
            drawLineInk(QPointF(cx + iconSize * 0.1, cy - iconSize * 0.25), QPointF(cx, cy - iconSize * 0.1));
            break;
        }
        case 6: { // 刹车设备
            qreal w = iconSize * 0.3, h = iconSize * 0.25;
            drawLineInk(QPointF(cx-w, cy-h), QPointF(cx+w, cy+h));
            drawLineInk(QPointF(cx+w, cy-h), QPointF(cx-w, cy+h));
            // 刹车片
            drawLineInk(QPointF(cx-w*1.1, cy-h*1.1), QPointF(cx+w*1.1, cy+h*1.1));
            drawLineInk(QPointF(cx+w*1.1, cy-h*1.1), QPointF(cx-w*1.1, cy+h*1.1));
            break;
        }
        case 7: { // 断路器
            qreal m = iconSize * 0.15;
            drawLineInk(QPointF(cx, cy - iconSize * 0.4), QPointF(cx, cy - m));
            drawLineInk(QPointF(cx, cy + m), QPointF(cx, cy + iconSize * 0.4));
            // 矩形也用线条勾勒
            drawLineInk(QPointF(cx-m, cy-m), QPointF(cx+m, cy-m));
            drawLineInk(QPointF(cx+m, cy-m), QPointF(cx+m, cy+m));
            drawLineInk(QPointF(cx+m, cy+m), QPointF(cx-m, cy+m));
            drawLineInk(QPointF(cx-m, cy+m), QPointF(cx-m, cy-m));
            break;
        }
        case 8: { // 隔离开关
            qreal m = iconSize * 0.15;
            drawLineInk(QPointF(cx, cy - iconSize * 0.4), QPointF(cx, cy - m));
            drawLineInk(QPointF(cx, cy + m), QPointF(cx, cy + iconSize * 0.4));
            drawLineInk(QPointF(cx, cy + m), QPointF(cx + iconSize * 0.3, cy - m * 1.2));
            break;
        }
        case 9: { // 接地刀
            qreal m = iconSize * 0.15;
            drawLineInk(QPointF(cx, cy - iconSize * 0.4), QPointF(cx, cy + m));
            drawLineInk(QPointF(cx, cy + m), QPointF(cx + iconSize * 0.3, cy + m + iconSize * 0.2));
            // 接地符号
            painter->setPen(QPen(textColor, lineWidth * 0.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            drawLineInk(QPointF(cx + iconSize * 0.3, cy + m + iconSize * 0.25), QPointF(cx + iconSize * 0.15, cy + m + iconSize * 0.35));
            drawLineInk(QPointF(cx + iconSize * 0.15, cy + m + iconSize * 0.35), QPointF(cx + iconSize * 0.25, cy + m + iconSize * 0.35));
            drawLineInk(QPointF(cx + iconSize * 0.25, cy + m + iconSize * 0.35), QPointF(cx + iconSize * 0.2, cy + m + iconSize * 0.4));
            drawLineInk(QPointF(cx + iconSize * 0.2, cy + m + iconSize * 0.4), QPointF(cx + iconSize * 0.15, cy + m + iconSize * 0.4));
            break;
        }
        case 10: { // 电压互感器
            painter->setPen(QPen(textColor, lineWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            drawLineInk(QPointF(cx, cy - iconSize * 0.4), QPointF(cx, cy - iconSize * 0.15));
            drawLineInk(QPointF(cx, cy + iconSize * 0.15), QPointF(cx, cy + iconSize * 0.4));
            // 两个圆圈
            painter->drawEllipse(QPointF(cx - iconSize * 0.1, cy), iconSize * 0.08, iconSize * 0.12);
            painter->drawEllipse(QPointF(cx + iconSize * 0.1, cy), iconSize * 0.08, iconSize * 0.12);
            painter->drawText(QRectF(cx - iconSize * 0.2, cy - iconSize * 0.1, iconSize * 0.08, iconSize * 0.1), Qt::AlignCenter, "V");
            break;
        }
        case 11: { // 电流互感器
            qreal w = iconSize * 0.35, h = iconSize * 0.25;
            drawLineInk(QPointF(cx, cy - iconSize * 0.4), QPointF(cx, cy - h * 0.5));
            drawLineInk(QPointF(cx, cy + h * 0.5), QPointF(cx, cy + iconSize * 0.4));
            // 圆圈穿过导线
            painter->setPen(QPen(textColor, lineWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->drawEllipse(QPointF(cx, cy), h * 0.6, h * 0.6);
            painter->drawText(QRectF(cx - iconSize * 0.1, cy - iconSize * 0.1, iconSize * 0.08, iconSize * 0.1), Qt::AlignCenter, "A");
            break;
        }
        case 12: { // 阀门
            qreal w = iconSize * 0.35, h = iconSize * 0.25;
            drawLineInk(QPointF(cx-w, cy-h), QPointF(cx+w, cy+h));
            drawLineInk(QPointF(cx+w, cy+h), QPointF(cx+w, cy-h));
            drawLineInk(QPointF(cx+w, cy-h), QPointF(cx-w, cy+h));
            drawLineInk(QPointF(cx-w, cy+h), QPointF(cx-w, cy-h));
            // 阀门手柄
            drawLineInk(QPointF(cx, cy-h*0.8), QPointF(cx, cy+h*0.8));
            break;
        }
        case 13: { // 水泵
            // 圆形泵体 + 进出水管
            painter->setPen(QPen(textColor, lineWidth * 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->drawEllipse(QPointF(cx, cy), iconSize * 0.25, iconSize * 0.25);
            // 三角形表示泵
            drawLineInk(QPointF(cx - iconSize * 0.12, cy + iconSize * 0.1), QPointF(cx + iconSize * 0.12, cy + iconSize * 0.1));
            drawLineInk(QPointF(cx + iconSize * 0.12, cy + iconSize * 0.1), QPointF(cx, cy - iconSize * 0.1));
            drawLineInk(QPointF(cx, cy - iconSize * 0.1), QPointF(cx - iconSize * 0.12, cy + iconSize * 0.1));
            // 箭头
            drawLineInk(QPointF(cx, cy - iconSize * 0.4), QPointF(cx, cy - iconSize * 0.25));
            drawLineInk(QPointF(cx, cy - iconSize * 0.4), QPointF(cx - iconSize * 0.05, cy - iconSize * 0.2));
            drawLineInk(QPointF(cx, cy - iconSize * 0.4), QPointF(cx + iconSize * 0.05, cy - iconSize * 0.2));
            break;
        }
        case 14: { // 电动机
            // 圆形电机 + M 标志
            painter->setPen(QPen(textColor, lineWidth * 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->setBrush(Qt::NoBrush);
            painter->drawEllipse(QPointF(cx, cy), iconSize * 0.3, iconSize * 0.3);
            // M 字母
            QFont font("Arial", static_cast<int>(iconSize * 0.25));
            font.setBold(true);
            painter->setFont(font);
            painter->drawText(QRectF(cx - iconSize * 0.15, cy - iconSize * 0.15, iconSize * 0.3, iconSize * 0.3), Qt::AlignCenter, "M");
            break;
        }
        case 15: { // 熔断器
            // 矩形 + 中间线条
            qreal w = iconSize * 0.2, h = iconSize * 0.35;
            drawLineInk(QPointF(cx, cy - h/2), QPointF(cx, cy - h * 0.15));
            drawLineInk(QPointF(cx, cy + h * 0.15), QPointF(cx, cy + h/2));
            // 熔断器本体
            painter->setPen(QPen(textColor, lineWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            painter->drawRect(QRectF(cx - w/2, cy - h * 0.15, w, h * 0.3));
            drawLineInk(QPointF(cx - w/2, cy), QPointF(cx + w/2, cy));
            break;
        }
        case 16: { // 避雷器
            // 箭头向下的图形
            painter->setPen(QPen(textColor, lineWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            drawLineInk(QPointF(cx, cy - iconSize * 0.4), QPointF(cx, cy + iconSize * 0.35));
            // 箭头头部
            drawLineInk(QPointF(cx, cy + iconSize * 0.35), QPointF(cx - iconSize * 0.12, cy + iconSize * 0.2));
            drawLineInk(QPointF(cx, cy + iconSize * 0.35), QPointF(cx + iconSize * 0.12, cy + iconSize * 0.2));
            // 顶部横向线
            drawLineInk(QPointF(cx - iconSize * 0.15, cy - iconSize * 0.4), QPointF(cx + iconSize * 0.15, cy - iconSize * 0.4));
            break;
        }
        case 17: { // 母线
            qreal lineW = qMax(4.0, iconSize * 0.12);
            painter->setPen(QPen(textColor, lineW, Qt::SolidLine, Qt::RoundCap));
            drawLineInk(QPointF(cx - iconSize * 0.45, cy), QPointF(cx + iconSize * 0.45, cy));
            break;
        }
        case 18: { // 电容器
            // 两条平行线
            qreal h = iconSize * 0.15;
            painter->setPen(QPen(textColor, lineWidth * 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            drawLineInk(QPointF(cx - iconSize * 0.2, cy - h), QPointF(cx + iconSize * 0.2, cy - h));
            drawLineInk(QPointF(cx - iconSize * 0.2, cy + h), QPointF(cx + iconSize * 0.2, cy + h));
            // 上下连接线
            drawLineInk(QPointF(cx, cy - iconSize * 0.4), QPointF(cx, cy - h * 1.2));
            drawLineInk(QPointF(cx, cy + h * 1.2), QPointF(cx, cy + iconSize * 0.4));
            break;
        }
        case 0:  // 通用类型（未指定），使用机旁柜图标
        case 19: { // 机旁柜
            qreal s = iconSize * 0.35;
            drawLineInk(QPointF(cx-s, cy-s), QPointF(cx+s, cy-s));
            drawLineInk(QPointF(cx+s, cy-s), QPointF(cx+s, cy+s));
            drawLineInk(QPointF(cx+s, cy+s), QPointF(cx-s, cy+s));
            drawLineInk(QPointF(cx-s, cy+s), QPointF(cx-s, cy-s));
            drawLineInk(QPointF(cx-s*0.6, cy-s*0.3), QPointF(cx+s*0.6, cy-s*0.3));
            drawLineInk(QPointF(cx-s*0.6, cy-s*0.6), QPointF(cx+s*0.6, cy-s*0.6));
            painter->drawEllipse(QPointF(cx, cy + s * 0.35), 2.5, 2.5);
            break;
        }
        default: { // 未知类型，显示问号
            painter->setPen(QPen(textColor, lineWidth * 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            qreal s = iconSize * 0.35;
            drawLineInk(QPointF(cx-s, cy-s), QPointF(cx+s, cy-s));
            drawLineInk(QPointF(cx+s, cy-s), QPointF(cx+s, cy+s));
            drawLineInk(QPointF(cx+s, cy+s), QPointF(cx-s, cy+s));
            drawLineInk(QPointF(cx-s, cy+s), QPointF(cx-s, cy-s));
            // 显示问号
            QFont font("Arial", static_cast<int>(iconSize * 0.3));
            font.setBold(true);
            painter->setFont(font);
            painter->drawText(QRectF(cx - s, cy - s, s * 2, s * 2), Qt::AlignCenter, "?");
            break;
        }
    }
}


// ============================================================================
// TextLabelItem - 文字标签类的实现
// ============================================================================

/**
 * @brief 文字标签构造函数
 * @param text 初始文字
 * @param x X坐标
 * @param y Y坐标
 * @param fontSize 字体大小
 * @param color 文字颜色
 * @param parent 父图形项
 */
TextLabelItem::TextLabelItem(const QString &text, qreal x, qreal y, int fontSize,
                             const QColor &color, QGraphicsItem *parent)
    : QGraphicsRectItem(parent), labelFontSize(fontSize), labelColor(color), resizing(false)
{
    labelText = text;
    setPos(x, y);
    setPen(Qt::NoPen);
    setBrush(Qt::NoBrush);

    setFlag(QGraphicsItem::ItemIsMovable);
    setFlag(QGraphicsItem::ItemIsSelectable);
    setFlag(QGraphicsItem::ItemSendsGeometryChanges);
    setAcceptHoverEvents(true);

    textItem = new QGraphicsTextItem(text, this);
    QFont f("Microsoft YaHei", fontSize);
    f.setBold(true);
    textItem->setFont(f);
    textItem->setDefaultTextColor(color);
    textItem->setPos(4, 2);

    updateRect();
    setToolTip(QString::fromUtf8("文字标签：拖拽移动，双击编辑文字，右下角调整大小"));
    setCursor(Qt::OpenHandCursor);
}

/**
 * @brief 更新边框大小以适应文字
 */
void TextLabelItem::updateRect()
{
    if (!textItem) return;
    QRectF tb = textItem->boundingRect();
    setRect(0, 0, tb.width() + 8, tb.height() + 4);
}

/**
 * @brief 设置标签文字
 */
void TextLabelItem::setLabelText(const QString &text)
{
    labelText = text;
    if (textItem) {
        textItem->setPlainText(text);
        updateRect();
    }
}

/**
 * @brief 设置字体大小
 */
void TextLabelItem::setLabelFontSize(int size)
{
    labelFontSize = size;
    if (textItem) {
        QFont f = textItem->font();
        f.setPointSize(size);
        textItem->setFont(f);
        updateRect();
    }
}

/**
 * @brief 设置文字颜色
 */
void TextLabelItem::setLabelColor(const QColor &color)
{
    labelColor = color;
    if (textItem) {
        textItem->setDefaultTextColor(color);
    }
}

/**
 * @brief 更新主题
 */
void TextLabelItem::updateTheme(bool isDark)
{
    if (isDark) {
        setLabelColor(QColor("#ECF0F1"));
    } else {
        setLabelColor(QColor("#2c3e50"));
    }
}

/**
 * @brief 绘制文字标签
 */
void TextLabelItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    Q_UNUSED(option);
    Q_UNUSED(widget);
    painter->setRenderHint(QPainter::Antialiasing);
    QRectF r = rect();

    if (isSelected()) {
        painter->setPen(QPen(QColor("#3498DB"), 1.5, Qt::DashLine));
        painter->setBrush(QColor(52, 152, 219, 20));
        painter->drawRoundedRect(r, 4, 4);

        QRectF handle = resizeHandleRect();
        painter->setBrush(QColor("#3498DB"));
        painter->setPen(QPen(Qt::white, 1));
        painter->drawRect(handle);
    }
}

/**
 * @brief 双击编辑事件
 * 
 * 弹出输入对话框让用户编辑标签文字
 */
void TextLabelItem::mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event)
{
    Q_UNUSED(event);
    bool ok;
    QString newText = QInputDialog::getText(nullptr,
        QString::fromUtf8("编辑标签"),
        QString::fromUtf8("请输入标签文字："),
        QLineEdit::Normal, labelText, &ok);
    if (ok && !newText.trimmed().isEmpty()) {
        g_equipmentRoomManager.isModified = true;
        setLabelText(newText.trimmed());
    }
}

/**
 * @brief 位置变化约束
 * 
 * 限制标签在场景范围内移动
 */
QVariant TextLabelItem::itemChange(GraphicsItemChange change, const QVariant &value)
{
    if (change == ItemPositionChange && scene()) {
        g_equipmentRoomManager.isModified = true;
        QPointF newPos = value.toPointF();
        QRectF sr = scene()->sceneRect();
        QRectF r = rect();
        newPos.setX(qBound(sr.left(), newPos.x(), sr.right() - r.width()));
        newPos.setY(qBound(sr.top(), newPos.y(), sr.bottom() - r.height()));
        return newPos;
    }
    return QGraphicsRectItem::itemChange(change, value);
}

QRectF TextLabelItem::boundingRect() const
{
    QRectF r = rect();
    return r.adjusted(-3, -3, 3, 3);
}

QRectF TextLabelItem::resizeHandleRect() const
{
    QRectF r = rect();
    qreal handleSize = 12;
    return QRectF(r.right() - handleSize, r.bottom() - handleSize, handleSize, handleSize);
}

void TextLabelItem::hoverMoveEvent(QGraphicsSceneHoverEvent *event)
{
    if (resizeHandleRect().contains(event->pos())) {
        setCursor(Qt::SizeFDiagCursor);
    } else {
        setCursor(Qt::OpenHandCursor);
    }
    QGraphicsRectItem::hoverMoveEvent(event);
}

void TextLabelItem::mousePressEvent(QGraphicsSceneMouseEvent *event)
{
    if (resizeHandleRect().contains(event->pos())) {
        resizing = true;
        lastMousePos = event->pos();
        setCursor(Qt::SizeFDiagCursor);
        event->accept();
        return;
    }
    QGraphicsRectItem::mousePressEvent(event);
}

void TextLabelItem::mouseMoveEvent(QGraphicsSceneMouseEvent *event)
{
    if (resizing) {
        QPointF delta = event->pos() - lastMousePos;
        lastMousePos = event->pos();

        qreal newWidth = rect().width() + delta.x();
        qreal newHeight = rect().height() + delta.y();

        newWidth = qMax(newWidth, 50.0);
        newHeight = qMax(newHeight, 20.0);

        int newSize = qMax(8, qMin(72, static_cast<int>(newHeight * 0.6)));
        if (newSize != labelFontSize) {
            labelFontSize = newSize;
            if (textItem) {
                QFont f = textItem->font();
                f.setPointSize(newSize);
                textItem->setFont(f);
            }
        }

        setRect(0, 0, newWidth, newHeight);
        g_equipmentRoomManager.isModified = true;
        event->accept();
        return;
    }
    QGraphicsRectItem::mouseMoveEvent(event);
}

void TextLabelItem::mouseReleaseEvent(QGraphicsSceneMouseEvent *event)
{
    if (resizing) {
        resizing = false;
        setCursor(Qt::OpenHandCursor);
        updateRect();
        event->accept();
        return;
    }
    QGraphicsRectItem::mouseReleaseEvent(event);
}


// ============================================================================
// PartitionLineItem - 分区线类的实现
// ============================================================================

/**
 * @brief 分区线构造函数
 * @param horizontal 是否为横向
 * @param position 线条位置
 * @param sw 场景宽度
 * @param sh 场景高度
 * @param parent 父图形项
 */
PartitionLineItem::PartitionLineItem(bool horizontal, qreal position, qreal sw, qreal sh,
                                      QGraphicsItem *parent)
    : QGraphicsLineItem(parent), isHorizontal(horizontal), sceneW(sw), sceneH(sh)
{
    QPen p(QColor("#1A1A1A"), 4); // 使用浓墨色
    p.setStyle(Qt::SolidLine);
    setPen(p);

    if (isHorizontal) {
        setLine(0, 0, sw, 0);
        setPos(0, position);
    } else {
        setLine(0, 0, 0, sh);
        setPos(position, 0);
    }

    setFlag(QGraphicsItem::ItemIsMovable);
    setFlag(QGraphicsItem::ItemIsSelectable);
    setFlag(QGraphicsItem::ItemSendsGeometryChanges);
    setCursor(isHorizontal ? Qt::SizeVerCursor : Qt::SizeHorCursor);
    setToolTip(isHorizontal ? QString::fromUtf8("横向分区线") : QString::fromUtf8("纵向分区线"));
}

/**
 * @brief 更新场景边界
 */
void PartitionLineItem::updateSceneBounds(qreal sw, qreal sh)
{
    sceneW = sw;
    sceneH = sh;
    if (isHorizontal) {
        setLine(0, 0, sw, 0);
        if (pos().y() > sh - 10) setPos(0, sh - 10);
    } else {
        setLine(0, 0, 0, sh);
        if (pos().x() > sw - 10) setPos(sw - 10, 0);
    }
}

/**
 * @brief 绘制分区线
 */
void PartitionLineItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    Q_UNUSED(option);
    Q_UNUSED(widget);
    painter->setRenderHint(QPainter::Antialiasing);
    
    QPen p = pen();
    if (isSelected()) {
        p.setStyle(Qt::DashLine);
        p.setColor(QColor("#3498DB"));
        p.setWidth(5);
        painter->setPen(p);
        painter->drawLine(line());
    } else {
        painter->setPen(p);
        // 如果开启水墨模式则使用写意笔触
        if (g_equipmentRoomManager.isInkMode) {
            drawInkLine(painter, line().p1(), line().p2(), 1.0);
        } else {
            painter->drawLine(line());
        }
    }
}

/**
 * @brief 位置变化约束
 * 
 * 限制分区线只能在其方向上移动
 */
QVariant PartitionLineItem::itemChange(GraphicsItemChange change, const QVariant &value)
{
    if (change == ItemPositionChange && scene()) {
        g_equipmentRoomManager.isModified = true;
        QPointF newPos = value.toPointF();
        if (isHorizontal) {
            newPos.setX(0);
            newPos.setY(qBound(10.0, newPos.y(), sceneH - 10.0));
        } else {
            newPos.setX(qBound(10.0, newPos.x(), sceneW - 10.0));
            newPos.setY(0);
        }
        return newPos;
    }
    return QGraphicsLineItem::itemChange(change, value);
}

/**
 * @brief 更新主题
 */
void PartitionLineItem::updateTheme(bool isDark)
{
    QPen p = pen();
    p.setColor(Qt::black); // 保持黑色
    p.setWidth(4);
    p.setStyle(Qt::SolidLine);
    setPen(p);
}


// ============================================================================
// SegmentationLineItem - 自由分割线类的实现
// ============================================================================

/**
 * @brief 自由分割线构造函数
 * @param x 起点X坐标
 * @param y 起点Y坐标
 * @param dx 终点X偏移
 * @param dy 终点Y偏移
 * @param mode 线条模式 (0:自由, 1:水平, 2:垂直)
 * @param parent 父图形项
 */
SegmentationLineItem::SegmentationLineItem(qreal x, qreal y, qreal dx, qreal dy, int mode, QGraphicsItem *parent)
    : QGraphicsLineItem(parent), resizeHandle(None), lineMode(mode)
{
    setLine(0, 0, dx, dy);
    setPos(x, y);

    QPen p(QColor("#1A1A1A"), 4); // 使用浓墨色
    p.setStyle(Qt::SolidLine);
    setPen(p);

    setFlag(QGraphicsItem::ItemIsMovable);
    setFlag(QGraphicsItem::ItemIsSelectable);
    setFlag(QGraphicsItem::ItemSendsGeometryChanges);
    setAcceptHoverEvents(true);
    
    QString tip = QString::fromUtf8("分割线");
    if (mode == Horizontal) tip = QString::fromUtf8("水平分割线");
    else if (mode == Vertical) tip = QString::fromUtf8("垂直分割线");
    else tip = QString::fromUtf8("自由分割线");
    
    setToolTip(tip + QString::fromUtf8("：拖拽端点调整长度"));
    setCursor(Qt::OpenHandCursor);
}

/**
 * @brief 更新主题
 */
void SegmentationLineItem::updateTheme(bool isDark)
{
    QPen p = pen();
    p.setColor(Qt::black); // 保持黑色
    p.setWidth(4);
    p.setStyle(Qt::SolidLine);
    setPen(p);
}

/**
 * @brief 获取边界矩形
 */
QRectF SegmentationLineItem::boundingRect() const
{
    return QGraphicsLineItem::boundingRect().adjusted(-6, -6, 6, 6);
}

/**
 * @brief 获取形状路径
 */
QPainterPath SegmentationLineItem::shape() const
{
    QPainterPath path;
    QPainterPathStroker stroker;
    stroker.setWidth(12);
    path.moveTo(line().p1());
    path.lineTo(line().p2());
    return stroker.createStroke(path);
}

/**
 * @brief 绘制分割线
 * 
 * 选中或悬停时显示端点手柄
 */
void SegmentationLineItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    Q_UNUSED(widget);
    painter->setRenderHint(QPainter::Antialiasing);
    
    QPen p = pen();
    if (isSelected()) {
        p.setStyle(Qt::DashLine);
        p.setColor(QColor("#3498DB"));
        painter->setPen(p);
        painter->drawLine(line());
    } else {
        painter->setPen(p);
        // 如果开启水墨模式则使用写意笔触
        if (g_equipmentRoomManager.isInkMode) {
            drawInkLine(painter, line().p1(), line().p2(), 1.2);
        } else {
            painter->drawLine(line());
        }
    }

    // 选中或悬停时显示端点
    if (isSelected() || (option->state & QStyle::State_MouseOver)) {
        painter->setBrush(Qt::white);
        painter->setPen(QPen(QColor("#3498DB"), 1));
        qreal r = 4;
        painter->drawEllipse(line().p1(), r, r);
        painter->drawEllipse(line().p2(), r, r);
    }
}

/**
 * @brief 鼠标按下事件
 * 
 * 检测是否点击了端点，决定是调整端点还是移动整条线
 */
void SegmentationLineItem::mousePressEvent(QGraphicsSceneMouseEvent *event)
{
    QPointF p = event->pos();
    if (QLineF(p, line().p1()).length() < 10) {
        resizeHandle = Start;
        setCursor(Qt::CrossCursor);
    } else if (QLineF(p, line().p2()).length() < 10) {
        resizeHandle = End;
        setCursor(Qt::CrossCursor);
    } else {
        resizeHandle = None;
        setCursor(Qt::ClosedHandCursor);
        QGraphicsLineItem::mousePressEvent(event);
    }
}

/**
 * @brief 鼠标移动事件
 */
void SegmentationLineItem::mouseMoveEvent(QGraphicsSceneMouseEvent *event)
{
    if (resizeHandle != None) {
        g_equipmentRoomManager.isModified = true;
        QLineF l = line();
        QPointF p = event->pos();
        
        if (lineMode == Horizontal) {
            // 水平模式：保持 Y 坐标一致
            if (resizeHandle == Start) {
                l.setP1(QPointF(p.x(), l.p2().y()));
            } else {
                l.setP2(QPointF(p.x(), l.p1().y()));
            }
        }
        else if (lineMode == Vertical) {
            // 垂直模式：保持 X 坐标一致
            if (resizeHandle == Start) {
                l.setP1(QPointF(l.p2().x(), p.y()));
            } else {
                l.setP2(QPointF(l.p1().x(), p.y()));
            }
        }
        else {
            // 自由模式
            if (resizeHandle == Start) l.setP1(p);
            else l.setP2(p);
        }
        
        setLine(l);
    } else {
        QGraphicsLineItem::mouseMoveEvent(event);
    }
}

/**
 * @brief 鼠标释放事件
 */
void SegmentationLineItem::mouseReleaseEvent(QGraphicsSceneMouseEvent *event)
{
    resizeHandle = None;
    setCursor(Qt::OpenHandCursor);
    QGraphicsLineItem::mouseReleaseEvent(event);
}


// ============================================================================
// CategoryBoxItem - 分类框类的实现
// ============================================================================

/**
 * @brief 分类框构造函数
 * @param x X坐标
 * @param y Y坐标
 * @param w 宽度
 * @param h 高度
 * @param parent 父图形项
 */
CategoryBoxItem::CategoryBoxItem(qreal x, qreal y, qreal w, qreal h, QGraphicsItem *parent)
    : QGraphicsRectItem(parent), resizing(false)
{
    setRect(0, 0, w, h);
    setPos(x, y);

    setFlag(QGraphicsItem::ItemIsMovable);
    setFlag(QGraphicsItem::ItemIsSelectable);
    setFlag(QGraphicsItem::ItemSendsGeometryChanges);

    titleItem = new QGraphicsTextItem(QString::fromUtf8("未命名分类"), this);
    QFont f("Microsoft YaHei", 10);
    f.setBold(true);
    titleItem->setFont(f);
    titleItem->setDefaultTextColor(Qt::white); // 标题文字改为白色以适应深色背景

    updateButtonRects();
    setCursor(Qt::OpenHandCursor);
}

/**
 * @brief 获取标题
 */
QString CategoryBoxItem::title() const { return titleItem ? titleItem->toPlainText() : QString(); }

/**
 * @brief 设置标题
 */
void CategoryBoxItem::setTitle(const QString &t) { 
    if (titleItem) {
        titleItem->setPlainText(t); 
        g_equipmentRoomManager.isModified = true;
    }
}

/**
 * @brief 添加子设备
 * @param name 设备名称
 */
void CategoryBoxItem::addChildEquipment(const QString &name)
{
    g_equipmentRoomManager.isModified = true;
    // 强制使用类型 18 (机旁柜) 或 类型 0 (默认通用类型，现已指向机旁柜图标)
    // 默认宽 80，高 60
    EquipmentBlockItem *block = new EquipmentBlockItem(name, 10, 30, 80, 60, this, 0); 
    layoutChildren();
}

/**
 * @brief 布局子设备
 * 
 * 使用简单的流式布局算法，自动排列子设备
 */
void CategoryBoxItem::layoutChildren()
{
    if (!scene()) return;

    const qreal leftMargin = 6.0;
    const qreal topMargin = 40.0;
    const qreal hSpacing = 6.0;
    const qreal vSpacing = 6.0;

    QList<EquipmentBlockItem*> blocks;
    for (QGraphicsItem *it : childItems()) {
        if (!it) continue;
        EquipmentBlockItem *b = dynamic_cast<EquipmentBlockItem*>(it);
        if (b) blocks.append(b);
    }
    if (blocks.isEmpty()) return;

    qreal availW = rect().width() - leftMargin * 2;
    qreal x = leftMargin;
    qreal y = topMargin;
    qreal rowMaxH = 0;

    for (auto b : blocks) {
        if (!b) continue;
        qreal bw = b->rect().width();
        qreal bh = b->rect().height();

        // 换行条件：放不下时
        if (x + bw > leftMargin + availW && x > leftMargin + 0.1) {
            x = leftMargin;
            y += rowMaxH + vSpacing;
            rowMaxH = 0;
        }

        b->setPos(x, y);
        x += bw + hSpacing;
        if (bh > rowMaxH) rowMaxH = bh;
    }
}

void CategoryBoxItem::notifyChildrenChanged() { layoutChildren(); }

/**
 * @brief 双击编辑标题
 */
void CategoryBoxItem::mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event)
{
    QPointF p = event->pos();
    if (titleItem && titleItem->boundingRect().translated(titleItem->pos()).contains(p)) {
        bool ok;
        QString text = QInputDialog::getText(nullptr, QString::fromUtf8("编辑分类框标签"),
                                            QString::fromUtf8("请输入标签名称："), QLineEdit::Normal,
                                             titleItem->toPlainText(), &ok);
        if (ok) {
            g_equipmentRoomManager.isModified = true;
            setTitle(text);
        }
        return;
    }
    QGraphicsRectItem::mouseDoubleClickEvent(event);
}

/**
 * @brief 鼠标按下事件
 * 
 * 处理：添加按钮、删除按钮、右下角调整大小
 */
void CategoryBoxItem::mousePressEvent(QGraphicsSceneMouseEvent *event)
{
    QPointF p = event->pos();
    updateButtonRects();

    // 点击添加按钮
    if (addBtnRect.contains(p)) {
        bool ok;
        QString name = QInputDialog::getText(nullptr,
            QString::fromUtf8("在分区内添加设备"),
            QString::fromUtf8("设备名称："), QLineEdit::Normal, QString(), &ok);
        if (ok && !name.trimmed().isEmpty()) {
            addChildEquipment(name.trimmed());
        }
        return;
    }
    // 点击删除按钮
    if (removeBtnRect.contains(p)) {
        QList<EquipmentBlockItem*> selectedChildren;
        for (QGraphicsItem *child : childItems()) {
            EquipmentBlockItem *e = dynamic_cast<EquipmentBlockItem*>(child);
            if (e && e->isSelected()) {
                selectedChildren.append(e);
            }
        }

        // 有选中设备时，删除选中的设备
        if (!selectedChildren.isEmpty()) {
            QMessageBox::StandardButton reply;
            reply = QMessageBox::question(nullptr, QString::fromUtf8("删除设备"),
                QString::fromUtf8("确定要删除选中的 %1 个设备吗？").arg(selectedChildren.size()),
                QMessageBox::Yes | QMessageBox::No);
            if (reply == QMessageBox::Yes) {
                QGraphicsScene *s = scene();
                for (int i = 0; i < selectedChildren.size(); ++i) {
                    EquipmentBlockItem *e = selectedChildren.at(i);
                    e->setParentItem(nullptr);
                    safeDeleteItem(s, e);
                }
                layoutChildren();
            }
        } else {
            // 无选中设备时，询问是否删除整个分类框
            QMessageBox::StandardButton reply;
            reply = QMessageBox::question(nullptr, QString::fromUtf8("删除分类框"),
                QString::fromUtf8("确定要删除该分类框及其内部所有设备吗？"),
                QMessageBox::Yes | QMessageBox::No);
            if (reply == QMessageBox::Yes) {
                safeDeleteItem(scene(), this);
                return;
            }
        }
        return;
    }

    // 右下角拖拽调整大小
    QRectF r = this->rect();
    const qreal edgeThreshold = 8.0;
    if (qAbs(p.x() - r.right()) < edgeThreshold && qAbs(p.y() - r.bottom()) < edgeThreshold) {
        resizing = true;
        lastMousePos = event->scenePos();
        setCursor(Qt::SizeFDiagCursor);
    } else {
        // 正常处理鼠标按下，保留 Qt 的选中状态管理（支持 Ctrl 多选）
        setCursor(Qt::OpenHandCursor);
        QGraphicsRectItem::mousePressEvent(event);
    }
}

/**
 * @brief 键盘事件
 */
void CategoryBoxItem::keyPressEvent(QKeyEvent *event)
{
    QGraphicsRectItem::keyPressEvent(event);
}

/**
 * @brief 鼠标移动事件
 */
void CategoryBoxItem::mouseMoveEvent(QGraphicsSceneMouseEvent *event)
{
    if (resizing) {
        g_equipmentRoomManager.isModified = true;
        QPointF delta = event->scenePos() - lastMousePos;
        QRectF newRect = rect();
        newRect.setWidth(qMax(80.0, newRect.width() + delta.x()));
        newRect.setHeight(qMax(60.0, newRect.height() + delta.y()));
        setRect(newRect);
        lastMousePos = event->scenePos();
        updateButtonRects();
        layoutChildren();
    } else {
        QGraphicsRectItem::mouseMoveEvent(event);
    }
}

/**
 * @brief 鼠标释放事件
 */
void CategoryBoxItem::mouseReleaseEvent(QGraphicsSceneMouseEvent *event)
{
    if (resizing) resizing = false;
    setCursor(Qt::OpenHandCursor);
    QGraphicsRectItem::mouseReleaseEvent(event);
}

/**
 * @brief 绘制分类框
 * 
 * 绘制：圆角矩形边框、标题背景、按钮（选中/悬停时）
 */
void CategoryBoxItem::paint(QPainter *painter, const QStyleOptionGraphicsItem *option, QWidget *widget)
{
    Q_UNUSED(option);
    Q_UNUSED(widget);
    painter->setRenderHint(QPainter::Antialiasing);
    QRectF r = rect();

    // 模式切换配色
    QColor themeColor = g_equipmentRoomManager.isInkMode ? QColor("#1A1A1A") : Qt::black;
    
    // 绘制主背景
    if (g_equipmentRoomManager.isInkMode) {
        painter->setBrush(QColor(0, 0, 0, 3)); // 极淡背景
    } else {
        painter->setBrush(QColor(0, 0, 0, 10));
    }
    
    painter->setPen(QPen(themeColor, 2.0)); 
    painter->drawRoundedRect(r, 6, 6);

    // 绘制标题栏背景
    QRectF titleRect = QRectF(r.left(), r.top(), r.width(), 24);
    painter->setBrush(themeColor);
    painter->setPen(Qt::NoPen);
    painter->drawRoundedRect(titleRect, 6, 6);
    painter->drawRect(QRectF(r.left(), r.top() + 18, r.width(), 6));

    if (isSelected()) {
        QColor selectColor = g_equipmentRoomManager.isInkMode ? QColor("#B0313F") : QColor("#3498DB");
        painter->setPen(QPen(selectColor, 2.5, Qt::DashLine));
        painter->setBrush(Qt::NoBrush);
        painter->drawRoundedRect(r.adjusted(-3, -3, 3, 3), 8, 8);
    }

    // 绘制添加/删除按钮 (在右侧)
    updateButtonRects();
    
    // 水墨模式更新字体
    QFont btnFont = g_equipmentRoomManager.isInkMode ? QFont("楷体", 9, QFont::Bold) : QFont("Microsoft YaHei", 8, QFont::Bold);
    painter->setFont(btnFont);
    painter->setPen(Qt::white);
    painter->drawText(addBtnRect, Qt::AlignCenter, QString::fromUtf8("增加"));
    painter->drawText(removeBtnRect, Qt::AlignCenter, QString::fromUtf8("删除"));
    
    // 绘制调整大小指示器 (右下角)
    painter->setPen(QPen(themeColor, 1.5));
    painter->drawLine(r.right()-10, r.bottom()-4, r.right()-4, r.bottom()-10);
    painter->drawLine(r.right()-6, r.bottom()-4, r.right()-4, r.bottom()-6);
}

/**
 * @brief 获取边界矩形
 * @return 边界矩形（包含选中状态的虚线边框）
 * 
 * 选中状态绘制时使用 r.adjusted(-3, -3, 3, 3)，所以 boundingRect 需要包含这个范围
 */
QRectF CategoryBoxItem::boundingRect() const
{
    return rect().adjusted(-5, -5, 5, 5);
}

/**
 * @brief 更新按钮区域
 */
void CategoryBoxItem::updateButtonRects()
{
    QRectF r = rect();
    qreal btnW = 36.0; // 增大宽度以容纳“增加/删除”
    qreal btnH = 20.0;
    qreal padding = 2.0;
    qreal gap = 4.0;
    removeBtnRect = QRectF(r.right() - padding - btnW, r.top() + padding, btnW, btnH);
    addBtnRect    = QRectF(r.right() - padding - btnW - gap - btnW, r.top() + padding, btnW, btnH);

    // 标题全局居中
    if (titleItem) {
        QRectF tBound = titleItem->boundingRect();
        qreal tx = (r.width() - tBound.width()) / 2.0;
        titleItem->setPos(tx, 0);
    }
}

/**
 * @brief 更新主题
 */
void CategoryBoxItem::updateTheme(bool isDark)
{
    if (titleItem) {
        titleItem->setDefaultTextColor(Qt::white);
        QFont f = titleItem->font();
        if (g_equipmentRoomManager.isInkMode) {
            f.setFamily(QString::fromUtf8("楷体"));
            f.setBold(true);
        } else {
            f.setFamily(QString::fromUtf8("Microsoft YaHei"));
            f.setBold(true);
        }
        titleItem->setFont(f);
    }
    update();
}


// ============================================================================
// 数据持久化函数实现
// ============================================================================

/**
 * @brief 获取设备房数据文件路径
 * @return JSON文件的完整路径
 * 
 * 搜索顺序：
 * 1. 应用程序目录下的 equipment_room.json
 * 2. 应用程序目录上一级的 equipment_room.json
 * 3. 当前工作目录下的 equipment_room.json
 */
QString getEquipmentRoomDataPath()
{
    const QString appDir = QApplication::applicationDirPath();
    QStringList candidates;
    candidates << QDir(appDir).filePath("equipment_room.json");
    candidates << QDir(appDir).filePath("../equipment_room.json");
    candidates << QDir(QDir::currentPath()).filePath("equipment_room.json");

    for (const QString &path : candidates) {
        if (QFile::exists(path)) return path;
    }
    return candidates.first();
}

/**
 * @brief 保存设备房数据
 * @param scene 图形场景
 * @param sceneWidth 场景宽度
 * @param sceneHeight 场景高度
 * @param dialogWidth 对话框宽度
 * @param dialogHeight 对话框高度
 * 
 * 保存内容：
 * - 场景尺寸
 * - 分区线列表
 * - 分类框列表（含子设备）
 * - 文字标签列表
 * - 自由分割线列表
 * - 独立设备列表
 */
void saveEquipmentRoomData(QGraphicsScene *scene, qreal sceneWidth, qreal sceneHeight, int dialogWidth, int dialogHeight)
{
    if (!scene) return;
    
    QJsonObject root;
    root["sceneWidth"] = sceneWidth;
    root["sceneHeight"] = sceneHeight;
    
    if (dialogWidth > 0 && dialogHeight > 0) {
        root["dialogWidth"] = dialogWidth;
        root["dialogHeight"] = dialogHeight;
    }

    root["viewZoom"] = g_equipmentRoomManager.viewZoom;
    root["viewCenterX"] = g_equipmentRoomManager.viewCenter.x();
    root["viewCenterY"] = g_equipmentRoomManager.viewCenter.y();
    root["isInkMode"] = g_equipmentRoomManager.isInkMode;
    root["isSceneSizeLocked"] = g_equipmentRoomManager.isSceneSizeLocked;

    QJsonArray partitions;
    for (QGraphicsItem *item : scene->items()) {
        PartitionLineItem *pItem = dynamic_cast<PartitionLineItem*>(item);
        if (pItem) {
            QJsonObject pObj;
            pObj["type"] = pItem->isHorizontal ? "horizontal" : "vertical";
            pObj["position"] = pItem->isHorizontal ? pItem->pos().y() : pItem->pos().x();
            partitions.append(pObj);
        }
    }
    root["partitions"] = partitions;

    // 保存分类框
    QJsonArray categoryBoxes;
    for (QGraphicsItem *item : scene->items()) {
        CategoryBoxItem *c = dynamic_cast<CategoryBoxItem*>(item);
        if (!c) continue;
        QJsonObject cObj;
        cObj["x"] = c->pos().x();
        cObj["y"] = c->pos().y();
        cObj["width"] = c->rect().width();
        cObj["height"] = c->rect().height();
        cObj["title"] = c->title();

        // 保存子设备
        QJsonArray childrenArr;
        for (QGraphicsItem *child : c->childItems()) {
            EquipmentBlockItem *e = dynamic_cast<EquipmentBlockItem*>(child);
            if (!e) continue;
            QJsonObject eObj;
            eObj["name"] = e->equipName;
            eObj["info"] = e->equipInfo;
            eObj["imagePaths"] = QJsonArray::fromStringList(e->equipImagePaths);
            eObj["color"] = e->equipColor.name();
            eObj["x"] = e->pos().x();
            eObj["y"] = e->pos().y();
            eObj["width"] = e->rect().width();
            eObj["height"] = e->rect().height();
            eObj["equipType"] = e->equipType;
            childrenArr.append(eObj);
        }
        cObj["children"] = childrenArr;
        categoryBoxes.append(cObj);
    }
    root["categoryBoxes"] = categoryBoxes;

    // 保存文字标签
    QJsonArray labels;
    for (QGraphicsItem *item : scene->items()) {
        TextLabelItem *lbl = dynamic_cast<TextLabelItem*>(item);
        if (!lbl) continue;
        QJsonObject lObj;
        lObj["text"] = lbl->labelText;
        lObj["x"] = lbl->pos().x();
        lObj["y"] = lbl->pos().y();
        lObj["fontSize"] = lbl->labelFontSize;
        lObj["color"] = lbl->labelColor.name();
        labels.append(lObj);
    }
    root["labels"] = labels;

    // 保存自由分割线
    QJsonArray segLines;
    for (QGraphicsItem *item : scene->items()) {
        SegmentationLineItem *sItem = dynamic_cast<SegmentationLineItem*>(item);
        if (!sItem) continue;
        QJsonObject sObj;
        sObj["x"] = sItem->pos().x();
        sObj["y"] = sItem->pos().y();
        sObj["dx"] = sItem->line().dx();
        sObj["dy"] = sItem->line().dy();
        sObj["mode"] = sItem->lineMode; // 保存模式
        segLines.append(sObj);
    }
    root["segmentationLines"] = segLines;

    // 保存独立设备（不在分类框内的）
    QJsonArray equipment;
    for (QGraphicsItem *item : scene->items()) {
        EquipmentBlockItem *eItem = dynamic_cast<EquipmentBlockItem*>(item);
        if (!eItem) continue;
        // 跳过分类框内的设备
        if (eItem->parentItem() && dynamic_cast<CategoryBoxItem*>(eItem->parentItem())) continue;

        QJsonObject eObj;
        eObj["name"] = eItem->equipName;
        eObj["info"] = eItem->equipInfo;
        eObj["imagePaths"] = QJsonArray::fromStringList(eItem->equipImagePaths);
        eObj["color"] = eItem->equipColor.name();
        eObj["x"] = eItem->pos().x();
        eObj["y"] = eItem->pos().y();
        eObj["width"] = eItem->rect().width();
        eObj["height"] = eItem->rect().height();
        eObj["equipType"] = eItem->equipType;
        equipment.append(eObj);
    }
    root["equipment"] = equipment;

    // 写入文件
    QString filePath = getEquipmentRoomDataPath();
    QJsonDocument doc(root);
    QFile file(filePath);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        file.write(doc.toJson(QJsonDocument::Indented));
        file.close();
        g_equipmentRoomManager.isModified = false;
    }
}

/**
 * @brief 获取设备房数据的JSON字符串（不写入文件，用于比较）
 */
QString getEquipmentRoomDataJson(QGraphicsScene *scene, qreal sceneWidth, qreal sceneHeight, int dialogWidth, int dialogHeight)
{
    if (!scene) return QString();
    
    QJsonObject root;
    root["sceneWidth"] = sceneWidth;
    root["sceneHeight"] = sceneHeight;
    
    if (dialogWidth > 0 && dialogHeight > 0) {
        root["dialogWidth"] = dialogWidth;
        root["dialogHeight"] = dialogHeight;
    }

    QJsonArray partitions;
    for (QGraphicsItem *item : scene->items()) {
        PartitionLineItem *pItem = dynamic_cast<PartitionLineItem*>(item);
        if (pItem) {
            QJsonObject pObj;
            pObj["type"] = pItem->isHorizontal ? "horizontal" : "vertical";
            pObj["position"] = pItem->isHorizontal ? pItem->pos().y() : pItem->pos().x();
            partitions.append(pObj);
        }
    }
    root["partitions"] = partitions;

    QJsonArray categoryBoxes;
    for (QGraphicsItem *item : scene->items()) {
        CategoryBoxItem *c = dynamic_cast<CategoryBoxItem*>(item);
        if (!c) continue;
        QJsonObject cObj;
        cObj["x"] = c->pos().x();
        cObj["y"] = c->pos().y();
        cObj["width"] = c->rect().width();
        cObj["height"] = c->rect().height();
        cObj["title"] = c->title();

        QJsonArray childrenArr;
        for (QGraphicsItem *child : c->childItems()) {
            EquipmentBlockItem *e = dynamic_cast<EquipmentBlockItem*>(child);
            if (!e) continue;
            QJsonObject eObj;
            eObj["name"] = e->equipName;
            eObj["info"] = e->equipInfo;
            eObj["imagePaths"] = QJsonArray::fromStringList(e->equipImagePaths);
            eObj["color"] = e->equipColor.name();
            eObj["x"] = e->pos().x();
            eObj["y"] = e->pos().y();
            eObj["width"] = e->rect().width();
            eObj["height"] = e->rect().height();
            eObj["equipType"] = e->equipType;
            childrenArr.append(eObj);
        }
        cObj["children"] = childrenArr;
        categoryBoxes.append(cObj);
    }
    root["categoryBoxes"] = categoryBoxes;

    QJsonArray labels;
    for (QGraphicsItem *item : scene->items()) {
        TextLabelItem *lbl = dynamic_cast<TextLabelItem*>(item);
        if (!lbl) continue;
        QJsonObject lObj;
        lObj["text"] = lbl->labelText;
        lObj["x"] = lbl->pos().x();
        lObj["y"] = lbl->pos().y();
        lObj["fontSize"] = lbl->labelFontSize;
        lObj["color"] = lbl->labelColor.name();
        labels.append(lObj);
    }
    root["labels"] = labels;

    QJsonArray segLines;
    for (QGraphicsItem *item : scene->items()) {
        SegmentationLineItem *sItem = dynamic_cast<SegmentationLineItem*>(item);
        if (!sItem) continue;
        QJsonObject sObj;
        sObj["x"] = sItem->pos().x();
        sObj["y"] = sItem->pos().y();
        sObj["dx"] = sItem->line().dx();
        sObj["dy"] = sItem->line().dy();
        segLines.append(sObj);
    }
    root["segmentationLines"] = segLines;

    QJsonArray equipment;
    for (QGraphicsItem *item : scene->items()) {
        EquipmentBlockItem *eItem = dynamic_cast<EquipmentBlockItem*>(item);
        if (!eItem) continue;
        if (eItem->parentItem() && dynamic_cast<CategoryBoxItem*>(eItem->parentItem())) continue;

        QJsonObject eObj;
        eObj["name"] = eItem->equipName;
        eObj["info"] = eItem->equipInfo;
        eObj["imagePaths"] = QJsonArray::fromStringList(eItem->equipImagePaths);
        eObj["color"] = eItem->equipColor.name();
        eObj["x"] = eItem->pos().x();
        eObj["y"] = eItem->pos().y();
        eObj["width"] = eItem->rect().width();
        eObj["height"] = eItem->rect().height();
        eObj["equipType"] = eItem->equipType;
        equipment.append(eObj);
    }
    root["equipment"] = equipment;

    QJsonDocument doc(root);
    return doc.toJson(QJsonDocument::Compact);
}

/**
 * @brief 加载设备房数据
 * @param scene 图形场景
 * @param sceneWidth 场景宽度
 * @param sceneHeight 场景高度
 * @param dialogWidth 对话框宽度（输出）
 * @param dialogHeight 对话框高度（输出）
 */
void loadEquipmentRoomData(QGraphicsScene *scene, qreal sceneWidth, qreal sceneHeight, int *dialogWidth, int *dialogHeight, qreal *savedSceneWidth, qreal *savedSceneHeight)
{
    QString path = getEquipmentRoomDataPath();
    QFile file(path);
    if (!file.exists() || !file.open(QIODevice::ReadOnly | QIODevice::Text)) return;

    QByteArray data = file.readAll();
    file.close();

    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (doc.isNull()) return;

    QJsonObject root = doc.object();

    qreal loadedSceneWidth = root["sceneWidth"].toDouble(2000);
    qreal loadedSceneHeight = root["sceneHeight"].toDouble(2000);
    
    if (dialogWidth && dialogHeight) {
        *dialogWidth = root["dialogWidth"].toInt(0);
        *dialogHeight = root["dialogHeight"].toInt(0);
    }

    if (savedSceneWidth && savedSceneHeight) {
        *savedSceneWidth = loadedSceneWidth;
        *savedSceneHeight = loadedSceneHeight;
    }

    g_equipmentRoomManager.viewZoom = root["viewZoom"].toDouble(1.0);
    g_equipmentRoomManager.viewCenter = QPointF(
        root["viewCenterX"].toDouble(1000),
        root["viewCenterY"].toDouble(1000)
    );
    g_equipmentRoomManager.isInkMode = root["isInkMode"].toBool(false);
    g_equipmentRoomManager.isSceneSizeLocked = root["isSceneSizeLocked"].toBool(false);

    QJsonArray partitions = root["partitions"].toArray();
    for (const QJsonValue &val : partitions) {
        QJsonObject pObj = val.toObject();
        bool isHorizontal = (pObj["type"].toString() == "horizontal");
        qreal position = pObj["position"].toDouble();
        PartitionLineItem *pItem = new PartitionLineItem(isHorizontal, position, loadedSceneWidth, loadedSceneHeight);
        scene->addItem(pItem);
    }

    // 加载分类框
    QJsonArray categoryBoxesArr = root["categoryBoxes"].toArray();
    for (const QJsonValue &cval : categoryBoxesArr) {
        QJsonObject cObj = cval.toObject();
        qreal x = cObj["x"].toDouble();
        qreal y = cObj["y"].toDouble();
        qreal w = cObj["width"].toDouble(200);
        qreal h = cObj["height"].toDouble(150);
        QString ctitle = cObj["title"].toString();

        CategoryBoxItem *cItem = new CategoryBoxItem(x, y, w, h);
        if (!ctitle.isEmpty()) cItem->setTitle(ctitle);
        scene->addItem(cItem);

        // 加载子设备
        QJsonArray children = cObj["children"].toArray();
        for (const QJsonValue &childVal : children) {
            QJsonObject eObj = childVal.toObject();
            QString name = eObj["name"].toString();
            qreal ex = eObj["x"].toDouble();
            qreal ey = eObj["y"].toDouble();
            qreal ew = eObj["width"].toDouble(120);
            qreal eh = eObj["height"].toDouble(80);
            int equipType = eObj["equipType"].toInt(0);

            EquipmentBlockItem *eItem = new EquipmentBlockItem(name, ex, ey, ew, eh, cItem, equipType);
            eItem->equipInfo = eObj["info"].toString();
            QJsonArray imgArr = eObj["imagePaths"].toArray();
            QStringList imgPaths;
            for (const QJsonValue &v : imgArr) {
                imgPaths.append(v.toString());
            }
            eItem->equipImagePaths = imgPaths;
            if (eObj.contains("color")) {
                eItem->setEquipmentColor(QColor(eObj["color"].toString()));
            }
        }
        cItem->layoutChildren();
    }

    // 加载文字标签
    QJsonArray labelsArr = root["labels"].toArray();
    for (const QJsonValue &val : labelsArr) {
        QJsonObject lObj = val.toObject();
        QString text = lObj["text"].toString();
        qreal x = lObj["x"].toDouble();
        qreal y = lObj["y"].toDouble();
        int fontSize = lObj["fontSize"].toInt(14);
        QColor color(lObj["color"].toString("#2c3e50"));

        scene->addItem(new TextLabelItem(text, x, y, fontSize, color));
    }

    // 加载自由分割线
    QJsonArray segLinesArr = root["segmentationLines"].toArray();
    for (const QJsonValue &val : segLinesArr) {
        QJsonObject sObj = val.toObject();
        qreal x = sObj["x"].toDouble();
        qreal y = sObj["y"].toDouble();
        qreal dx = sObj["dx"].toDouble();
        qreal dy = sObj["dy"].toDouble();
        int mode = sObj["mode"].toInt(0);
        scene->addItem(new SegmentationLineItem(x, y, dx, dy, mode));
    }

    // 加载独立设备
    QJsonArray equipment = root["equipment"].toArray();
    for (const QJsonValue &val : equipment) {
        QJsonObject eObj = val.toObject();
        QString name = eObj["name"].toString();
        qreal x = eObj["x"].toDouble();
        qreal y = eObj["y"].toDouble();
        qreal w = eObj["width"].toDouble(120);
        qreal h = eObj["height"].toDouble(80);
        int equipType = eObj["equipType"].toInt(0);

        EquipmentBlockItem *eItem = new EquipmentBlockItem(name, x, y, w, h, nullptr, equipType);
        eItem->equipInfo = eObj["info"].toString();
        QJsonArray imgArr = eObj["imagePaths"].toArray();
        QStringList imgPaths;
        for (const QJsonValue &v : imgArr) {
            imgPaths.append(v.toString());
        }
        eItem->equipImagePaths = imgPaths;
        if (eObj.contains("color")) {
            eItem->setEquipmentColor(QColor(eObj["color"].toString()));
        }
        scene->addItem(eItem);
    }
    g_equipmentRoomManager.isModified = false;
}

// ============================================================================
// EquipmentRoomManager - 设备室管理器实现
// ============================================================================

EquipmentRoomManager::EquipmentRoomManager(QObject *parent)
    : QObject(parent), dialog(nullptr), scene(nullptr), bgRect(nullptr), infoLabel(nullptr), cmdManager(nullptr), dialogWidth(0), dialogHeight(0), viewZoom(1.0), viewCenter(0, 0), isModified(false), isInkMode(false), isSceneSizeLocked(false)
{
}

EquipmentRoomManager::~EquipmentRoomManager()
{
    if (cmdManager) {
        delete cmdManager;
        cmdManager = nullptr;
    }
}

void EquipmentRoomManager::reset()
{
    dialog = nullptr;
    scene = nullptr;
    bgRect = nullptr;
    infoLabel = nullptr;
    if (cmdManager) {
        delete cmdManager;
        cmdManager = nullptr;
    }
    copiedItems.clear();
    copiedChildren.clear();
    dialogWidth = 0;
    dialogHeight = 0;
    viewZoom = 1.0;
    viewCenter = QPointF(0, 0);
    isModified = false;
}

void EquipmentRoomManager::performCopy(QGraphicsScene *scene)
{
    if (!scene) return;
    QList<QGraphicsItem*> selected = scene->selectedItems();
    if (selected.isEmpty()) return;

    g_equipmentRoomManager.copiedItems.clear();
    g_equipmentRoomManager.copiedChildren.clear();

    // 预处理：建立选中项集合，用于排除“父子同时被选中”导致的重复复制
    QSet<QGraphicsItem*> selectedSet;
    for (QGraphicsItem* item : selected) selectedSet.insert(item);

    for (QGraphicsItem *item : selected) {
        if (!item || item->zValue() <= -100) continue;

        // 如果该项的父项也在选中列表中，我们只复制父项（及其所有子项），不单独复制子项
        QGraphicsItem* p = item->parentItem();
        bool parentSelected = false;
        while (p) {
            if (selectedSet.contains(p)) {
                parentSelected = true;
                break;
            }
            p = p->parentItem();
        }
        if (parentSelected) continue;

        if (EquipmentBlockItem *e = dynamic_cast<EquipmentBlockItem*>(item)) {
            DeletedEquipmentItem dei;
            dei.itemType = 0;
            dei.equipType = e->equipType;
            dei.name = e->equipName;
            dei.info = e->equipInfo;
            dei.imagePaths = e->equipImagePaths;
            dei.equipColor = e->equipColor.name();
            dei.x = e->scenePos().x();
            dei.y = e->scenePos().y();
            dei.w = e->rect().width();
            dei.h = e->rect().height();
            dei.parentTitle = "";
            g_equipmentRoomManager.copiedItems.append(dei);
            g_equipmentRoomManager.copiedChildren.append(QList<DeletedCategoryChild>());
        }
        else if (CategoryBoxItem *c = dynamic_cast<CategoryBoxItem*>(item)) {
            DeletedEquipmentItem dei;
            dei.itemType = 2;
            dei.title = c->title();
            dei.x = c->scenePos().x();
            dei.y = c->scenePos().y();
            dei.w = c->rect().width();
            dei.h = c->rect().height();
            g_equipmentRoomManager.copiedItems.append(dei);

            QList<DeletedCategoryChild> children;
            for (QGraphicsItem *child : c->childItems()) {
                if (EquipmentBlockItem *ce = dynamic_cast<EquipmentBlockItem*>(child)) {
                    DeletedCategoryChild dcc;
                    dcc.name = ce->equipName;
                    dcc.x = ce->pos().x(); // 记录相对坐标
                    dcc.y = ce->pos().y();
                    dcc.equipType = ce->equipType;
                    children.append(dcc);
                }
            }
            g_equipmentRoomManager.copiedChildren.append(children);
        }
        else if (TextLabelItem *t = dynamic_cast<TextLabelItem*>(item)) {
            DeletedEquipmentItem dei;
            dei.itemType = 3;
            dei.name = t->labelText;
            dei.x = t->scenePos().x();
            dei.y = t->scenePos().y();
            dei.w = t->rect().width();
            dei.h = t->rect().height();
            dei.fontSize = t->labelFontSize;
            dei.labelColor = t->labelColor.name();
            g_equipmentRoomManager.copiedItems.append(dei);
            g_equipmentRoomManager.copiedChildren.append(QList<DeletedCategoryChild>());
        }
        else if (PartitionLineItem *pl = dynamic_cast<PartitionLineItem*>(item)) {
            DeletedEquipmentItem dei;
            dei.itemType = 1; // PartitionLine
            dei.isHorizontal = pl->isHorizontal;
            dei.x = pl->scenePos().x();
            dei.y = pl->scenePos().y();
            dei.sceneW = pl->sceneW;
            dei.sceneH = pl->sceneH;
            g_equipmentRoomManager.copiedItems.append(dei);
            g_equipmentRoomManager.copiedChildren.append(QList<DeletedCategoryChild>());
        }
        else if (SegmentationLineItem *s = dynamic_cast<SegmentationLineItem*>(item)) {
            DeletedEquipmentItem dei;
            dei.itemType = 4;
            dei.x = s->scenePos().x();
            dei.y = s->scenePos().y();
            dei.w = s->line().dx();
            dei.h = s->line().dy();
            dei.equipType = s->lineMode; // 借用这个字段存 mode
            g_equipmentRoomManager.copiedItems.append(dei);
            g_equipmentRoomManager.copiedChildren.append(QList<DeletedCategoryChild>());
        }
    }
    
    if (g_equipmentRoomManager.infoLabel) {
        g_equipmentRoomManager.infoLabel->setText(QString::fromUtf8("已成功复制 %1 个项目").arg(g_equipmentRoomManager.copiedItems.size()));
    }
}

void EquipmentRoomManager::performPaste(QGraphicsScene *scene, const QPointF& mousePos)
{
    if (!scene || g_equipmentRoomManager.copiedItems.isEmpty()) return;

    g_equipmentRoomManager.isModified = true;
    scene->clearSelection();

    // 计算粘贴偏移
    // 如果提供了有效鼠标位置，则以鼠标位置为基准计算偏移；否则使用固定偏移
    qreal baseDeltaX = 20.0;
    qreal baseDeltaY = 20.0;
    
    if (!mousePos.isNull()) {
        // 找到复制项中的左上角点，计算它与鼠标位置的差值
        qreal minX = 999999, minY = 999999;
        for (const DeletedEquipmentItem &dei : g_equipmentRoomManager.copiedItems) {
            if (dei.x < minX) minX = dei.x;
            if (dei.y < minY) minY = dei.y;
        }
        baseDeltaX = mousePos.x() - minX;
        baseDeltaY = mousePos.y() - minY;
    }

    for (int i = 0; i < g_equipmentRoomManager.copiedItems.size(); ++i) {
        const DeletedEquipmentItem &dei = g_equipmentRoomManager.copiedItems[i];
        const QList<DeletedCategoryChild> &children = g_equipmentRoomManager.copiedChildren.value(i);

        QGraphicsItem* newItem = nullptr;
        qreal targetX = dei.x + baseDeltaX;
        qreal targetY = dei.y + baseDeltaY;

        if (dei.itemType == 0) {
            EquipmentBlockItem *e = new EquipmentBlockItem(
                dei.name, targetX, targetY, dei.w, dei.h, nullptr, dei.equipType);
            e->equipInfo = dei.info;
            e->equipImagePaths = dei.imagePaths;
            e->setEquipmentColor(QColor(dei.equipColor));
            scene->addItem(e);
            newItem = e;
        }
        else if (dei.itemType == 2) {
            CategoryBoxItem *c = new CategoryBoxItem(targetX, targetY, dei.w, dei.h);
            c->setTitle(dei.title);
            scene->addItem(c);
            for (const DeletedCategoryChild &dcc : children) {
                new EquipmentBlockItem(dcc.name, dcc.x, dcc.y, 90, 50, c, dcc.equipType);
            }
            c->layoutChildren();
            newItem = c;
        }
        else if (dei.itemType == 3) {
            TextLabelItem *t = new TextLabelItem(dei.name, targetX, targetY, dei.fontSize, QColor(dei.labelColor));
            scene->addItem(t);
            newItem = t;
        }
        else if (dei.itemType == 1) {
            PartitionLineItem *p = new PartitionLineItem(dei.isHorizontal, 
                dei.isHorizontal ? targetY : targetX, 
                dei.sceneW, dei.sceneH);
            scene->addItem(p);
            newItem = p;
        }
        else if (dei.itemType == 4) {
            SegmentationLineItem *s = new SegmentationLineItem(targetX, targetY, dei.w, dei.h, dei.equipType);
            scene->addItem(s);
            newItem = s;
        }

        if (newItem) newItem->setSelected(true);
    }

    if (g_equipmentRoomManager.infoLabel) {
        g_equipmentRoomManager.infoLabel->setText(QString::fromUtf8("已成功粘贴 %1 个项目").arg(g_equipmentRoomManager.copiedItems.size()));
    }
}

// 全局设备室管理器实例
EquipmentRoomManager g_equipmentRoomManager;
