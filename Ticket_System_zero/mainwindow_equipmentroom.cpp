/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
#include "mainwindow.h"
#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGraphicsView>
#include <QGraphicsScene>
#include <QGraphicsRectItem>
#include <QMessageBox>
#include <QMenu>
#include <QAction>
#include <QInputDialog>
#include <QRandomGenerator>
#include <QDateTime>
#include <QTimer>
#include <QDragMoveEvent>
#include <functional>

#include "ElaToolButton.h"
#include "ElaText.h"
#include "ElaMenu.h"
#include "ElaTheme.h"
#include "equi/equipmentroom.h"
#include "equi/undocommand.h"

void MainWindow::onEquipmentRoomClicked()
{
    if (g_equipmentRoomManager.dialog) {
        g_equipmentRoomManager.dialog->show();
        g_equipmentRoomManager.dialog->activateWindow();
        g_equipmentRoomManager.dialog->raise();
        return;
    }
    
    QDialog *dlg = new QDialog(nullptr);
    dlg->setWindowTitle(QString::fromUtf8("电厂设备室"));
    dlg->setWindowFlags(Qt::Window | Qt::WindowMinMaxButtonsHint | Qt::WindowCloseButtonHint);
    dlg->setMinimumSize(800, 500);
    dlg->setModal(false);
    dlg->setAttribute(Qt::WA_DeleteOnClose, true);
    g_equipmentRoomManager.dialog = dlg;

    g_equipmentRoomManager.cmdManager = new CommandManager(dlg);
    ElaTheme* theme = ElaTheme::getInstance();
    
    QVBoxLayout *mainLayout = new QVBoxLayout(dlg);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    // 1. 工具栏容器
    QWidget *toolbarContainer = new QWidget(dlg);
    toolbarContainer->setObjectName("toolbarContainer");
    toolbarContainer->setFixedHeight(48);
    QColor winBase = ElaThemeColor(theme->getThemeMode(), WindowBase);
    toolbarContainer->setStyleSheet(QString("QWidget#toolbarContainer { background-color: %1; border-bottom: 1px solid #E5E5EA; }").arg(winBase.name()));
    QHBoxLayout *toolbarLayout = new QHBoxLayout(toolbarContainer);
    toolbarLayout->setContentsMargins(16, 0, 16, 0);
    toolbarLayout->setSpacing(12);

    // 2. 侧边栏容器 (修正：与工具栏背景一致)
    QWidget *sidebarWidget = new QWidget(dlg);
    sidebarWidget->setObjectName("sidebarWidget");
    sidebarWidget->setFixedWidth(150);
    sidebarWidget->setStyleSheet(QString("QWidget#sidebarWidget { background-color: %1; border-right: 1px solid #E5E5EA; }").arg(winBase.name()));
    QVBoxLayout *sidebarLayout = new QVBoxLayout(sidebarWidget);
    sidebarLayout->setContentsMargins(10, 10, 10, 10);
    sidebarLayout->setSpacing(5);

    // 3. 场景与视图
    QGraphicsScene *scene = new QGraphicsScene(dlg);
    g_equipmentRoomManager.scene = scene;
    // 初始场景大小设为较大值，后续会根据视图自动调整
    scene->setSceneRect(0, 0, 2000, 2000);
    QGraphicsRectItem *bgRect = scene->addRect(0, 0, 2000, 2000, Qt::NoPen, QBrush(QColor("#f4f0f0")));
    bgRect->setZValue(-100);
    g_equipmentRoomManager.bgRect = bgRect;

    EquipmentGraphicsView *view = new EquipmentGraphicsView(scene, dlg);
    view->setBackgroundRectItem(bgRect);
    view->setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    view->setContextMenuPolicy(Qt::CustomContextMenu);
    // 启用交互和框选功能
    view->setInteractive(true);
    view->setDragMode(QGraphicsView::RubberBandDrag);  // 启用橡胶带框选
    // 设置视图策略：滚动条根据需要显示，视图适应窗口
    view->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    view->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    // 初始化时重置缩放，让场景正常大小显示
    view->resetZoom();

//CommandManager already created in EquipmentRoomManager
    
    // 4. 右键菜单 (修正：使用 addElaIconAction 避免高亮变白)
    ElaMenu *contextMenu = new ElaMenu(dlg);
    QAction *copyAction = contextMenu->addElaIconAction(ElaIconType::Copy, "复制");
    QAction *pasteAction = contextMenu->addElaIconAction(ElaIconType::Paste, "粘贴");
    contextMenu->addSeparator();
    QAction *deleteAction = contextMenu->addElaIconAction(ElaIconType::Trash, "删除");

    ElaText *statusLabel = new ElaText("...", dlg);
    statusLabel->setTextPixelSize(12);

    // 5. 状态栏更新逻辑 (修正：详细的说明)
    auto updateStatusLabel = [scene, statusLabel]() {
        int eq = 0, pt = 0, sg = 0, ct = 0, lb = 0;
        for (auto* it : scene->items()) {
            if (dynamic_cast<EquipmentBlockItem*>(it)) eq++;
            else if (dynamic_cast<PartitionLineItem*>(it)) pt++;
            else if (dynamic_cast<SegmentationLineItem*>(it)) sg++;
            else if (dynamic_cast<CategoryBoxItem*>(it)) ct++;
            else if (dynamic_cast<TextLabelItem*>(it)) lb++;
        }
        statusLabel->setText(QString::fromUtf8("设备:%1 | 分区:%2 | 分割:%3 | 分类:%4 | 标签:%5").arg(eq).arg(pt).arg(sg).arg(ct).arg(lb));
    };

    // 放置/拖拽新增设备后刷新底部计数
    connect(view, &EquipmentGraphicsView::sceneContentChanged, updateStatusLabel);

    // 6. 工具栏组件
    auto addBtn = [&](ElaIconType::IconName icon, const QString& txt) {
        ElaToolButton *b = new ElaToolButton(toolbarContainer);
        b->setText(txt); b->setElaIcon(icon, 18); b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        toolbarLayout->addWidget(b); return b;
    };

// 横分区
    ElaToolButton *btnH = addBtn(ElaIconType::GripLines, "横分区");
    connect(btnH, &ElaToolButton::clicked, [scene, updateStatusLabel]() {
        QRectF sr = scene->sceneRect();
        PartitionLineItem *ni = new PartitionLineItem(true, sr.height() * 0.5, sr.width(), sr.height());
        scene->addItem(ni); g_equipmentRoomManager.cmdManager->push(new AddSnapshotCommand(ni, "Add Partition"));
        g_equipmentRoomManager.cmdManager->commandPushed(); updateStatusLabel();
    });
    
    // 纵分区
    ElaToolButton *btnV = addBtn(ElaIconType::GripLinesVertical, "纵分区");
    connect(btnV, &ElaToolButton::clicked, [scene, updateStatusLabel]() {
        QRectF sr = scene->sceneRect();
        PartitionLineItem *ni = new PartitionLineItem(false, sr.width() * 0.5, sr.width(), sr.height());
        scene->addItem(ni); g_equipmentRoomManager.cmdManager->push(new AddSnapshotCommand(ni, "Add Partition"));
        g_equipmentRoomManager.cmdManager->commandPushed(); updateStatusLabel();
    });
    
    // 分割线 (修正:使用 addElaIconAction)
    ElaToolButton *btnSeg = addBtn(ElaIconType::Minus, "分割线");
    ElaMenu *segMenu = new ElaMenu(btnSeg);
    QAction *actH = segMenu->addElaIconAction(ElaIconType::ArrowRightLong, "水平");
    QAction *actV = segMenu->addElaIconAction(ElaIconType::ArrowDownLong, "垂直");
    QAction *actF = segMenu->addElaIconAction(ElaIconType::Minus, "自由");
    btnSeg->setMenu(segMenu);
    connect(actH, &QAction::triggered, [scene, updateStatusLabel]() {
        SegmentationLineItem *ni = new SegmentationLineItem(400, 400, 200, 0, SegmentationLineItem::Horizontal);
        scene->addItem(ni); g_equipmentRoomManager.cmdManager->push(new AddSnapshotCommand(ni, "Add Line"));
        g_equipmentRoomManager.cmdManager->commandPushed(); updateStatusLabel();
    });
    connect(actV, &QAction::triggered, [scene, updateStatusLabel]() {
        SegmentationLineItem *ni = new SegmentationLineItem(400, 400, 0, 200, SegmentationLineItem::Vertical);
        scene->addItem(ni); g_equipmentRoomManager.cmdManager->push(new AddSnapshotCommand(ni, "Add Line"));
        g_equipmentRoomManager.cmdManager->commandPushed(); updateStatusLabel();
    });
    connect(actF, &QAction::triggered, [scene, updateStatusLabel]() {
        SegmentationLineItem *ni = new SegmentationLineItem(400, 400, 200, 200, SegmentationLineItem::Free);
        scene->addItem(ni); g_equipmentRoomManager.cmdManager->push(new AddSnapshotCommand(ni, "Add Line"));
        g_equipmentRoomManager.cmdManager->commandPushed(); updateStatusLabel();
    });

    // 标签
    ElaToolButton *btnTag = addBtn(ElaIconType::Tag, "标签");
    connect(btnTag, &ElaToolButton::clicked, [scene, updateStatusLabel]() {
        TextLabelItem *lbl = new TextLabelItem(QString::fromUtf8("新标签"), 100, 100, 14);
        scene->addItem(lbl); g_equipmentRoomManager.cmdManager->push(new AddSnapshotCommand(lbl, "Add Label"));
        g_equipmentRoomManager.cmdManager->commandPushed(); updateStatusLabel();
    });
    
    // 设备
    ElaToolButton *btnEquip = addBtn(ElaIconType::Plus, "设备");
    connect(btnEquip, &ElaToolButton::clicked, [view]() {
        // 点击后进入设备选择模式
        QMessageBox::information(view, QString::fromUtf8("添加设备"), QString::fromUtf8("请从左侧设备面板选择设备"));
    });
    
    // 分类框
    ElaToolButton *btnCategory = addBtn(ElaIconType::Square, "分类框");
    connect(btnCategory, &ElaToolButton::clicked, [scene, updateStatusLabel]() {
        CategoryBoxItem *cat = new CategoryBoxItem(100, 100, 200, 150);
        scene->addItem(cat); g_equipmentRoomManager.cmdManager->push(new AddSnapshotCommand(cat, "Add Category"));
        g_equipmentRoomManager.cmdManager->commandPushed(); updateStatusLabel();
    });
    
    // 删除选中
    ElaToolButton *btnDelete = addBtn(ElaIconType::Trash, "删除选中");
    connect(btnDelete, &ElaToolButton::clicked, [scene, updateStatusLabel]() {
        // 用 selectedTopLevelItems 过滤掉"父项也被选中"的子项，避免递归删除时重复删除
        const QList<QGraphicsItem*> items = selectedTopLevelItems(scene);
        for (QGraphicsItem *s : items) {
            g_equipmentRoomManager.cmdManager->push(new DeleteItemCommand(s, "Delete"));
            safeDeleteItem(scene, s);
        }
        g_equipmentRoomManager.cmdManager->commandPushed(); updateStatusLabel();
    });
    
    ElaToolButton *btnSave = addBtn(ElaIconType::FloppyDisk, "保存布局");
    
    // 水墨模式 (修正：使用 addElaIconAction)
    ElaToolButton *btnInk = addBtn(ElaIconType::Palette, "水墨模式");
    ElaMenu *inkMenu = new ElaMenu(btnInk);
    QAction *actOn = inkMenu->addElaIconAction(ElaIconType::Paintbrush, "开启水墨");
    QAction *actOff = inkMenu->addElaIconAction(ElaIconType::RotateLeft, "恢复工业");
    btnInk->setMenu(inkMenu);

    ElaToolButton *btnClear = addBtn(ElaIconType::TrashCan, "清空");
    ElaToolButton *btnUndo = addBtn(ElaIconType::RotateLeft, "撤销");
    ElaToolButton *btnRedo = addBtn(ElaIconType::RotateRight, "前进");
    
    connect(btnUndo, &ElaToolButton::clicked, [scene, updateStatusLabel]() {
        if (g_equipmentRoomManager.cmdManager->canUndo()) {
            g_equipmentRoomManager.cmdManager->undo(scene);
            updateStatusLabel();
        }
    });
    
    connect(btnRedo, &ElaToolButton::clicked, [scene, updateStatusLabel]() {
        if (g_equipmentRoomManager.cmdManager->canRedo()) {
            g_equipmentRoomManager.cmdManager->redo(scene);
            updateStatusLabel();
        }
    });

    // 幕布尺寸调整按钮
    ElaToolButton *btnResize = addBtn(ElaIconType::ArrowsMaximize, "幕布尺寸");
    ElaMenu *resizeMenu = new ElaMenu(btnResize);
    QAction *actExpandV = resizeMenu->addElaIconAction(ElaIconType::ArrowUpFromLine, "纵向扩展");
    QAction *actShrinkV = resizeMenu->addElaIconAction(ElaIconType::ArrowDownToLine, "纵向缩小");
    QAction *actExpandH = resizeMenu->addElaIconAction(ElaIconType::ArrowLeftFromLine, "横向扩展");
    QAction *actShrinkH = resizeMenu->addElaIconAction(ElaIconType::ArrowRightToLine, "横向缩小");
    QAction *actResetSize = resizeMenu->addElaIconAction(ElaIconType::RotateRight, "重置大小");
    btnResize->setMenu(resizeMenu);

    toolbarLayout->addStretch();
    // 提示信息 (修正：精致字号 11px)
    ElaText *hint = new ElaText(QString::fromUtf8("提示：拖拽移动 | 双击查看或编辑内容"), dlg);
    hint->setTextPixelSize(11);
    toolbarLayout->addWidget(hint);

    // 7. 侧边栏内容
    ElaText *st = new ElaText("设备面板", dlg); st->setTextPixelSize(14); 
    QFont stf = st->font(); stf.setBold(true); st->setFont(stf);
    sidebarLayout->addWidget(st);
    
    // 自定义事件过滤器：去除拖拽时的拖影效果
    class DragFilter : public QObject {
    public:
        bool eventFilter(QObject *obj, QEvent *event) override {
            if (event->type() == QEvent::DragMove) {
                QDragMoveEvent *dragEvent = static_cast<QDragMoveEvent*>(event);
                dragEvent->acceptProposedAction();
                return true;
            }
            if (event->type() == QEvent::MouseButtonPress) {
                // 阻止默认的拖拽开始，改用点击模式
                QMouseEvent *mouseEvent = static_cast<QMouseEvent*>(event);
                if (mouseEvent->button() == Qt::LeftButton) {
                    // 让按钮正常响应点击，但不启动拖拽
                    return false; // 继续传递事件
                }
            }
            return QObject::eventFilter(obj, event);
        }
    };
    
    for (const auto &equip : g_equipmentList) {
        ElaToolButton *eb = new ElaToolButton(sidebarWidget);
        eb->setText(equip.name); eb->setFixedWidth(130);
        eb->setProperty("equipType", equip.type);
        connect(eb, &ElaToolButton::clicked, [eb, view]() { view->enterPlacingMode(eb->property("equipType").toInt()); });
        eb->installEventFilter(new DragFilter());
        sidebarLayout->addWidget(eb);
    }
    sidebarLayout->addStretch();

    // 8. 拼装显示
    mainLayout->addWidget(toolbarContainer);
    QHBoxLayout *mid = new QHBoxLayout(); mid->setContentsMargins(0,0,0,0); mid->setSpacing(0);
    mid->addWidget(sidebarWidget); mid->addWidget(view, 1);
    mainLayout->addLayout(mid, 1);
    QHBoxLayout *bot = new QHBoxLayout(); bot->setContentsMargins(15, 5, 15, 5);
    bot->addWidget(statusLabel);
    ElaText *info = new ElaText("准备就绪", dlg); info->setTextPixelSize(12);
    info->setStyleSheet("color: #27ae60; font-weight: bold;");
    g_equipmentRoomManager.infoLabel = info;
    bot->addWidget(info, 0, Qt::AlignCenter);  // 信息标签居中
    
    // 缩放比例标签（右下角）
    ElaText *zoomLabel = new ElaText("100%", dlg); zoomLabel->setTextPixelSize(11);
    zoomLabel->setObjectName("zoomLabel");
    zoomLabel->setStyleSheet("color: #7f8c8d; font-weight: bold; min-width: 50px;");
    bot->addWidget(zoomLabel, 0, Qt::AlignRight);
    
mainLayout->addLayout(bot);
    
    // 连接缩放变化信号到标签
    connect(view, &EquipmentGraphicsView::zoomChanged, [zoomLabel](qreal zoom) {
        zoomLabel->setText(QString("%1%").arg(qRound(zoom * 100)));
    });
    
    // 9. 逻辑
    auto updateInkStyle = [scene, bgRect, view]() {
        bool isInk = g_equipmentRoomManager.isInkMode;
        if (isInk) {
            bgRect->setBrush(QBrush(QColor("#FDFDFD"))); view->setBackgroundBrush(QBrush(QColor("#F5F5F5")));
        } else {
            bgRect->setBrush(QBrush(QColor("#f4f0f0"))); view->setBackgroundBrush(QBrush(QColor("#e1d9d9")));
        }
        for (auto* it : scene->items()) if(auto* e = dynamic_cast<EquipmentBlockItem*>(it)) e->updateLabelPosition();
        scene->update();
    };

    // 幕布尺寸调整功能
    auto resizeScene = [scene, bgRect](qreal deltaW, qreal deltaH) {
        QRectF oldRect = scene->sceneRect();
        qreal newW = oldRect.width() + deltaW;
        qreal newH = oldRect.height() + deltaH;

        newW = qMax(newW, 2000.0);
        newH = qMax(newH, 2000.0);

        scene->setSceneRect(0, 0, newW, newH);
        bgRect->setRect(0, 0, newW, newH);

        for (QGraphicsItem *item : scene->items()) {
            PartitionLineItem *pLine = dynamic_cast<PartitionLineItem*>(item);
            if (pLine) {
                pLine->updateSceneBounds(newW, newH);
            }
        }
        g_equipmentRoomManager.isModified = true;
        g_equipmentRoomManager.isSceneSizeLocked = true;
    };

    connect(actExpandV, &QAction::triggered, [resizeScene]() { resizeScene(0, 500); });
    connect(actShrinkV, &QAction::triggered, [resizeScene]() { resizeScene(0, -500); });
    connect(actExpandH, &QAction::triggered, [resizeScene]() { resizeScene(500, 0); });
    connect(actShrinkH, &QAction::triggered, [resizeScene]() { resizeScene(-500, 0); });
    connect(actResetSize, &QAction::triggered, [scene, bgRect]() {
        scene->setSceneRect(0, 0, 2000, 2000);
        bgRect->setRect(0, 0, 2000, 2000);
        for (QGraphicsItem *item : scene->items()) {
            PartitionLineItem *pLine = dynamic_cast<PartitionLineItem*>(item);
            if (pLine) {
                pLine->updateSceneBounds(2000, 2000);
            }
        }
        g_equipmentRoomManager.isModified = true;
        g_equipmentRoomManager.isSceneSizeLocked = false;
    });

    connect(actOn, &QAction::triggered, [updateInkStyle]() { g_equipmentRoomManager.isInkMode = true; updateInkStyle(); });
    connect(actOff, &QAction::triggered, [updateInkStyle]() { g_equipmentRoomManager.isInkMode = false; updateInkStyle(); });

    // 保存布局：按钮和"关闭时确认保存"共用同一套逻辑
    auto saveLayout = [scene, dlg, view](bool showToast) {
        g_equipmentRoomManager.viewZoom = view->getCurrentZoom();
        g_equipmentRoomManager.viewCenter = view->mapToScene(view->viewport()->rect().center());
        saveEquipmentRoomData(scene, scene->sceneRect().width(), scene->sceneRect().height(),
                              dlg->width(), dlg->height());
        if (showToast) {
            QMessageBox::information(dlg, "保存", "布局已保存。");
        }
    };
    connect(btnSave, &ElaToolButton::clicked, [saveLayout]() { saveLayout(true); });
    connect(btnClear, &ElaToolButton::clicked, [scene, updateStatusLabel, dlg]() {
        if (QMessageBox::question(dlg, "确认", "确认清空场景？") != QMessageBox::Yes) return;
        
        // 清空场景，添加到撤销栈
        QList<QGraphicsItem*> allItems;
        for (auto* it : scene->items()) {
            if (it->zValue() > -100) {  // 不删除背景
                allItems.append(it);
            }
        }
        
        if (!allItems.isEmpty()) {
            // 创建复合撤销命令
            g_equipmentRoomManager.cmdManager->push(new DeleteItemsListCommand(allItems, "Clear All"));
            g_equipmentRoomManager.cmdManager->commandPushed(); updateStatusLabel();
        }
    });

    // 分割线
    auto addSegLine = [scene, updateStatusLabel](int m) {
        SegmentationLineItem *ni = new SegmentationLineItem(400, 400, 200, m==SegmentationLineItem::Vertical?200:0, m);
        scene->addItem(ni); g_equipmentRoomManager.cmdManager->push(new AddSnapshotCommand(ni, "Add Line"));
        g_equipmentRoomManager.cmdManager->commandPushed(); updateStatusLabel();
    };
    connect(actH, &QAction::triggered, [addSegLine]() { addSegLine(SegmentationLineItem::Horizontal); });
    connect(actV, &QAction::triggered, [addSegLine]() { addSegLine(SegmentationLineItem::Vertical); });
    connect(actF, &QAction::triggered, [addSegLine]() { addSegLine(SegmentationLineItem::Free); });

    // 右键与快捷键
    connect(view, &QWidget::customContextMenuRequested, [scene, view, contextMenu, updateStatusLabel, copyAction, pasteAction, deleteAction](const QPoint &pos) {
        QPointF sp = view->mapToScene(pos); QGraphicsItem *it = scene->itemAt(sp, QTransform());
        copyAction->disconnect(); pasteAction->disconnect(); deleteAction->disconnect();
        if (it && it->zValue() > -100) {
            it->setSelected(true); copyAction->setEnabled(true); deleteAction->setEnabled(true);
            connect(copyAction, &QAction::triggered, [scene]() { EquipmentRoomManager::performCopy(scene); });
            connect(deleteAction, &QAction::triggered, [scene, updateStatusLabel]() {
                for (QGraphicsItem *s : selectedTopLevelItems(scene)) {
                    g_equipmentRoomManager.cmdManager->push(new DeleteItemCommand(s, "Delete"));
                    safeDeleteItem(scene, s);
                }
                g_equipmentRoomManager.cmdManager->commandPushed(); updateStatusLabel();
            });
        } else { copyAction->setEnabled(false); deleteAction->setEnabled(false); }
        pasteAction->setEnabled(!g_equipmentRoomManager.copiedItems.isEmpty());
        connect(pasteAction, &QAction::triggered, [scene, sp, updateStatusLabel]() { EquipmentRoomManager::performPaste(scene, sp); updateStatusLabel(); });
        contextMenu->exec(view->viewport()->mapToGlobal(pos));
    });

class KF : public QObject {
    public:
        QGraphicsScene* s; CommandManager* m; ElaToolButton* sv; ElaToolButton* u; ElaToolButton* r; EquipmentGraphicsView* v;
        KF(QGraphicsScene* sc, CommandManager* cm, ElaToolButton* svb, ElaToolButton* ub, ElaToolButton* rb, EquipmentGraphicsView* vv) 
            : s(sc), m(cm), sv(svb), u(ub), r(rb), v(vv) {
            connect(m, &CommandManager::commandPushed, [this]() { updateButtonStates(); });
            connect(m, &CommandManager::commandExecuted, [this]() { updateButtonStates(); });
            updateButtonStates();  // 初始化按钮状态
        }
        void updateButtonStates() {
            if (u) u->setEnabled(m->canUndo());
            if (r) r->setEnabled(m->canRedo());
        }
    protected:
        bool eventFilter(QObject* o, QEvent* e) override {
            if (e->type() == QEvent::KeyPress) {
                auto* ke = static_cast<QKeyEvent*>(e);
                if (ke->modifiers() & Qt::ControlModifier) {
                    if (ke->key() == Qt::Key_C) { EquipmentRoomManager::performCopy(s); return true; }
                    if (ke->key() == Qt::Key_V) { EquipmentRoomManager::performPaste(s); return true; }
                    if (ke->key() == Qt::Key_S) { if(sv) sv->click(); return true; }
                    if (ke->key() == Qt::Key_Z) { if(m->canUndo()) { m->undo(s); updateButtonStates(); } return true; }
                    if (ke->key() == Qt::Key_Y) { if(m->canRedo()) { m->redo(s); updateButtonStates(); } return true; }
                }
                // Delete 和 Backspace 删除选中项（先过滤掉父项也被选中的子项，避免重复删除）
                if (ke->key() == Qt::Key_Delete || ke->key() == Qt::Key_Backspace) {
                    for (QGraphicsItem *item : selectedTopLevelItems(s)) {
                        m->push(new DeleteItemCommand(item, "Delete"));
                        safeDeleteItem(s, item);
                    }
                    updateButtonStates();
                    return true;
                }
// + 和 0 键调整缩放
                if (ke->key() == Qt::Key_Equal) { v->zoomIn(); return true; }
                if (ke->key() == Qt::Key_Minus) { v->zoomOut(); return true; }
                if (ke->key() == Qt::Key_0) { v->resetZoom(); return true; }
            }
            return QObject::eventFilter(o, e);
}
    };
    dlg->installEventFilter(new KF(scene, g_equipmentRoomManager.cmdManager, btnSave, btnUndo, btnRedo, view));

    qreal savedSceneWidth = 2000, savedSceneHeight = 2000;
    loadEquipmentRoomData(scene, 2000, 2000, &g_equipmentRoomManager.dialogWidth, &g_equipmentRoomManager.dialogHeight, &savedSceneWidth, &savedSceneHeight);
    
    // 如果场景大小被锁定，恢复保存的场景大小
    if (g_equipmentRoomManager.isSceneSizeLocked) {
        scene->setSceneRect(0, 0, savedSceneWidth, savedSceneHeight);
        bgRect->setRect(0, 0, savedSceneWidth, savedSceneHeight);
        for (QGraphicsItem *item : scene->items()) {
            PartitionLineItem *pLine = dynamic_cast<PartitionLineItem*>(item);
            if (pLine) {
                pLine->updateSceneBounds(savedSceneWidth, savedSceneHeight);
            }
        }
    }

    if (g_equipmentRoomManager.dialogWidth > 100 && g_equipmentRoomManager.dialogHeight > 100) {
        dlg->resize(g_equipmentRoomManager.dialogWidth, g_equipmentRoomManager.dialogHeight);
    } else {
        dlg->resize(1100, 850);
    }
    
    // 恢复保存时的视图状态（缩放和中心位置）
    view->resetZoom();  // 先重置为 100%
    if (g_equipmentRoomManager.viewZoom > 0.1) {
        view->setZoom(g_equipmentRoomManager.viewZoom);   // 直接设置，不再用 while 反复 zoomIn/zoomOut
        view->centerOn(g_equipmentRoomManager.viewCenter);
        zoomLabel->setText(QString("%1%").arg(qRound(view->getCurrentZoom() * 100)));
    }

    // 关闭前确认：有未保存修改时提示保存/放弃/取消
    class CloseGuard : public QObject
    {
    public:
        CloseGuard(QDialog *dialog, std::function<void()> save)
            : QObject(dialog), m_dialog(dialog), m_save(std::move(save)) {}

    protected:
        bool eventFilter(QObject *obj, QEvent *event) override
        {
            if (obj == m_dialog && event->type() == QEvent::Close) {
                if (!g_equipmentRoomManager.isModified) {
                    return false;
                }
                const auto answer = QMessageBox::question(
                    m_dialog,
                    QString::fromUtf8("未保存的修改"),
                    QString::fromUtf8("设备室布局已修改，是否保存？"),
                    QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
                    QMessageBox::Save);
                if (answer == QMessageBox::Cancel) {
                    event->ignore();
                    return true;
                }
                if (answer == QMessageBox::Save) {
                    m_save();
                }
            }
            return false;
        }

    private:
        QDialog *m_dialog = nullptr;
        std::function<void()> m_save;
    };
    dlg->installEventFilter(new CloseGuard(dlg, [saveLayout]() { saveLayout(false); }));

    connect(dlg, &QDialog::finished, [this](int r) { Q_UNUSED(r); g_equipmentRoomManager.reset(); });

    updateInkStyle(); updateStatusLabel();
    dlg->show();
}

void MainWindow::updateEquipmentRoomTheme()
{
    if (!g_equipmentRoomManager.dialog || !g_equipmentRoomManager.scene || !g_equipmentRoomManager.bgRect) return;
    ElaTheme* theme = ElaTheme::getInstance();
    bool isDark = (theme->getThemeMode() == ElaThemeType::Dark);
    QColor winBase = ElaThemeColor(theme->getThemeMode(), WindowBase);
    g_equipmentRoomManager.dialog->setStyleSheet(QString("QDialog { background-color: %1; }").arg(winBase.name()));
    if (!g_equipmentRoomManager.isInkMode) {
        g_equipmentRoomManager.bgRect->setBrush(QBrush(isDark ? QColor("#2C3E50") : QColor("#f4f0f0")));
    }
    for (auto* it : g_equipmentRoomManager.scene->items()) {
        if (!it || it->zValue() <= -100) continue;
        if (auto* e = dynamic_cast<EquipmentBlockItem*>(it)) e->updateTheme(isDark);
        else if (auto* l = dynamic_cast<TextLabelItem*>(it)) l->updateTheme(isDark);
        else if (auto* c = dynamic_cast<CategoryBoxItem*>(it)) c->updateTheme(isDark);
        else if (auto* p = dynamic_cast<PartitionLineItem*>(it)) p->updateTheme(isDark);
        else if (auto* s = dynamic_cast<SegmentationLineItem*>(it)) s->updateTheme(isDark);
    }
    g_equipmentRoomManager.scene->update();
}
