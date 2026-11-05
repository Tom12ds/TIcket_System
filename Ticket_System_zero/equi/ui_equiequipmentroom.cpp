/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
#include "equi/equipmentroom.h"

#include <QMouseEvent>
#include <QKeyEvent>
#include <QDropEvent>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QMimeData>
#include <QResizeEvent>
#include <QWheelEvent>
#include <QApplication>
#include "ElaText.h"
#include "equi/undocommand.h"


EquipmentGraphicsView::EquipmentGraphicsView(QGraphicsScene *scene, QWidget *parent)
    : QGraphicsView(scene, parent), bgRectItem(nullptr), isPlacingMode(false), placingEquipType(0), m_zoomFactor(1.0)
{
    setMouseTracking(true);
    setAcceptDrops(true);
    // 需要接收键盘事件，放置模式下按 Esc 可取消
    setFocusPolicy(Qt::StrongFocus);
    // 优化设置：减少拖影效果
    setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
    setOptimizationFlags(QGraphicsView::DontSavePainterState);
}

/**
 * @brief 设置到指定缩放比例
 * 统一在这里把比例夹紧到 10%~500%，并直接用 setTransform 应用，
 * 避免"数值被夹住、变换却继续放大/缩小"的不一致。
 */
void EquipmentGraphicsView::setZoom(qreal zoom)
{
    m_zoomFactor = qBound(qreal(0.1), zoom, qreal(5.0));
    QTransform transform;
    transform.scale(m_zoomFactor, m_zoomFactor);
    setTransform(transform);
    emit zoomChanged(m_zoomFactor);
}

void EquipmentGraphicsView::zoomIn()
{
    setZoom(m_zoomFactor * 1.2);
}

void EquipmentGraphicsView::zoomOut()
{
    setZoom(m_zoomFactor / 1.2);
}

void EquipmentGraphicsView::resetZoom()
{
    setZoom(1.0);
}

void EquipmentGraphicsView::enterPlacingMode(int equipType)
{
    isPlacingMode = true;
    placingEquipType = equipType;
    QApplication::setOverrideCursor(Qt::CrossCursor);
}

void EquipmentGraphicsView::finishPlacing()
{
    isPlacingMode = false;
    placingEquipType = 0;
    QApplication::restoreOverrideCursor();
}

void EquipmentGraphicsView::setBackgroundRectItem(QGraphicsRectItem *bg)
{
    bgRectItem = bg;
}

void EquipmentGraphicsView::mousePressEvent(QMouseEvent *event)
{
    if (isPlacingMode && event->button() == Qt::LeftButton) {
        if (!scene()) return;
        QPointF scenePos = mapToScene(event->pos());
        qreal x = scenePos.x() - 45;
        qreal y = scenePos.y() - 25;
        QRectF sr = scene()->sceneRect();
        x = qBound(sr.left() + 5, x, sr.right() - 95);
        y = qBound(sr.top() + 5, y, sr.bottom() - 55);

        QString equipName = EquipmentBlockItem::getNameForType(placingEquipType);
        EquipmentBlockItem *newEquip = new EquipmentBlockItem(equipName, x, y, 80, 60, nullptr, placingEquipType);
        if (g_equipmentRoomManager.infoLabel) g_equipmentRoomManager.infoLabel->setText(QString::fromUtf8("添加设备: %1").arg(equipName));
        scene()->addItem(newEquip);
        // 进入撤销栈：撤销这一步会移除刚放置的设备
        if (g_equipmentRoomManager.cmdManager) {
            g_equipmentRoomManager.cmdManager->push(new AddSnapshotCommand(newEquip, QString::fromUtf8("添加设备")));
        }
        g_equipmentRoomManager.isModified = true;
        emit sceneContentChanged();

        finishPlacing();
        return;
    }
    QGraphicsView::mousePressEvent(event);
}

void EquipmentGraphicsView::dragEnterEvent(QDragEnterEvent *event)
{
    // 接受所有拖拽事件
    event->acceptProposedAction();
}

void EquipmentGraphicsView::dragMoveEvent(QDragMoveEvent *event)
{
    // 接受所有拖拽事件
    event->acceptProposedAction();
    // 强制重绘视图以减少拖影残留
    viewport()->update();
}

void EquipmentGraphicsView::dragLeaveEvent(QDragLeaveEvent *event)
{
    // 拖拽离开时强制重绘，清除残留拖影
    viewport()->update();
    QGraphicsView::dragLeaveEvent(event);
}

void EquipmentGraphicsView::dropEvent(QDropEvent *event)
{
    if (event->mimeData()->hasFormat(EQUIPMENT_DRAG_MIME_TYPE)) {
        QByteArray data = event->mimeData()->data(EQUIPMENT_DRAG_MIME_TYPE);
        int equipType = QString::fromUtf8(data).toInt();
        if (equipType > 0 && scene()) {
            QPointF scenePos = mapToScene(event->pos());
            qreal x = scenePos.x() - 45;
            qreal y = scenePos.y() - 25;
            QRectF sr = scene()->sceneRect();
            x = qBound(sr.left() + 5, x, sr.right() - 95);
            y = qBound(sr.top() + 5, y, sr.bottom() - 55);
            QString equipName = EquipmentBlockItem::getNameForType(equipType);
            EquipmentBlockItem *newEquip = new EquipmentBlockItem(equipName, x, y, 80, 60, nullptr, equipType);
            if (g_equipmentRoomManager.infoLabel) g_equipmentRoomManager.infoLabel->setText(QString::fromUtf8("拖拽添加设备: %1").arg(equipName));
            scene()->addItem(newEquip);
            if (g_equipmentRoomManager.cmdManager) {
                g_equipmentRoomManager.cmdManager->push(new AddSnapshotCommand(newEquip, QString::fromUtf8("拖拽添加设备")));
            }
            g_equipmentRoomManager.isModified = true;
            emit sceneContentChanged();
            event->acceptProposedAction();
        }
    }
}

void EquipmentGraphicsView::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    if (!scene()) return;

    if (g_equipmentRoomManager.isSceneSizeLocked) {
        return;
    }

    qreal newWidth = viewport()->width();
    qreal newHeight = viewport()->height();
    QRectF oldSceneRect = scene()->sceneRect();

    if (qAbs(newWidth - oldSceneRect.width()) > 1 || qAbs(newHeight - oldSceneRect.height()) > 1) {
        qreal expandW = qMax(qreal(2000), newWidth);
        qreal expandH = qMax(qreal(2000), newHeight);
        scene()->setSceneRect(0, 0, expandW, expandH);

        if (bgRectItem) {
            bgRectItem->setRect(0, 0, expandW, expandH);
        }

        for (QGraphicsItem *item : scene()->items()) {
            PartitionLineItem *pLine = dynamic_cast<PartitionLineItem*>(item);
            if (pLine) {
                pLine->updateSceneBounds(expandW, expandH);
            }
        }
    }
}

void EquipmentGraphicsView::wheelEvent(QWheelEvent *event)
{
    if (event->modifiers() & Qt::ControlModifier) {
        int delta = event->angleDelta().y();
        if (delta != 0) {
            if (delta > 0) {
                zoomIn();
            } else {
                zoomOut();
            }
            event->accept();
            return;
        }
    }
    QGraphicsView::wheelEvent(event);
}

/**
 * @brief 键盘事件：放置模式下按 Esc 取消，避免光标一直停在十字状态
 */
void EquipmentGraphicsView::keyPressEvent(QKeyEvent *event)
{
    if (isPlacingMode && event->key() == Qt::Key_Escape) {
        finishPlacing();
        if (g_equipmentRoomManager.infoLabel) {
            g_equipmentRoomManager.infoLabel->setText(QString::fromUtf8("已取消放置"));
        }
        event->accept();
        return;
    }
    QGraphicsView::keyPressEvent(event);
}

// End of simplified implementation