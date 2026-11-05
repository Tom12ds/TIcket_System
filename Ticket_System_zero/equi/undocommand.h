/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
/**
 * @file undocommand.h
 * @brief 设备室撤销/重做命令系统
 * 
 * 提供基于命令模式的撤销/重做功能：
 * - Command: 命令基类
 * - AddItemCommand: 添加项目命令
 * - DeleteItemCommand: 删除项目命令
 * - MoveItemCommand: 移动项目命令
 * - CommandManager: 命令管理器
 */

#ifndef EQUI_UNDOCOMMAND_H
#define EQUI_UNDOCOMMAND_H

#include <QGraphicsScene>
#include <QGraphicsItem>
#include <QStack>
#include <QList>
#include <QString>
#include <QColor>
#include <QPointF>
#include <QRectF>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include "equi/equipmentroom.h"

class Command
{
public:
    virtual ~Command() {}
    virtual void undo(QGraphicsScene *scene) = 0;
    virtual void redo(QGraphicsScene *scene) = 0;
    virtual QString getDescription() const = 0;
};

class AddItemCommand : public Command
{
public:
    AddItemCommand(QGraphicsItem *item, const QString &desc = QString::fromUtf8("添加项目"))
        : m_item(item), m_description(desc)
    {
        m_itemData = serializeItem(item);
    }
    
    void undo(QGraphicsScene *scene) override
    {
        if (m_item && m_item->scene() == scene) {
            scene->removeItem(m_item);
        }
    }
    
    void redo(QGraphicsScene *scene) override
    {
        if (m_item && m_item->scene() != scene) {
            scene->addItem(m_item);
        }
    }
    
    QString getDescription() const override { return m_description; }
    
private:
    QGraphicsItem *m_item;
    QString m_description;
    QJsonObject m_itemData;
    
    QJsonObject serializeItem(QGraphicsItem *item)
    {
        QJsonObject obj;
        obj["type"] = "AddItem";
        return obj;
    }
};

class DeleteItemCommand : public Command
{
public:
    DeleteItemCommand(QGraphicsItem *item, const QString &desc = QString::fromUtf8("删除项目"))
        : m_description(desc), m_itemType(-1), m_pos(0, 0), m_rect(0, 0, 0, 0)
    {
        if (EquipmentBlockItem *e = dynamic_cast<EquipmentBlockItem*>(item)) {
            m_itemType = 0;
            m_name = e->equipName;
            m_equipType = e->equipType;
            m_equipInfo = e->equipInfo;
            m_equipColor = e->equipColor.name();
            m_pos = e->scenePos();
            m_rect = e->rect();
            if (CategoryBoxItem *parent = dynamic_cast<CategoryBoxItem*>(e->parentItem())) {
                m_parentTitle = parent->title();
            }
        }
        else if (CategoryBoxItem *c = dynamic_cast<CategoryBoxItem*>(item)) {
            m_itemType = 2;
            m_title = c->title();
            m_pos = c->scenePos();
            m_rect = c->rect();
        }
        else if (TextLabelItem *t = dynamic_cast<TextLabelItem*>(item)) {
            m_itemType = 3;
            m_name = t->labelText;
            m_pos = t->scenePos();
            m_rect = t->rect();
            m_fontSize = t->labelFontSize;
            m_labelColor = t->labelColor.name();
        }
        else if (PartitionLineItem *p = dynamic_cast<PartitionLineItem*>(item)) {
            m_itemType = 1;
            m_isHorizontal = p->isHorizontal;
            m_pos = p->scenePos();
            m_sceneW = p->sceneW;
            m_sceneH = p->sceneH;
        }
        else if (SegmentationLineItem *s = dynamic_cast<SegmentationLineItem*>(item)) {
            m_itemType = 4;
            m_pos = s->scenePos();
            m_lineDx = s->line().dx();
            m_lineDy = s->line().dy();
            m_equipType = s->lineMode; // 存储模式
        }
        return;
    }
    
    void undo(QGraphicsScene *scene) override
    {
        QGraphicsItem *item = createItem();
        if (item) {
            scene->addItem(item);
        }
    }
    
    void redo(QGraphicsScene *scene) override
    {
        QList<QGraphicsItem*> items = scene->items();
        for (QGraphicsItem *item : items) {
            if (isSameItem(item)) {
                scene->removeItem(item);
                delete item;
                break;
            }
        }
    }
    
    QString getDescription() const override { return m_description; }
    
private:
    QString m_description;
    int m_itemType;
    QString m_name;
    QString m_title;
    QString m_equipInfo;
    QString m_equipColor;
    QString m_labelColor;
    QPointF m_pos;
    QRectF m_rect;
    int m_equipType;
    int m_fontSize;
    bool m_isHorizontal;
    qreal m_sceneW, m_sceneH;
    qreal m_lineDx, m_lineDy;
    QString m_parentTitle;
    
    bool isSameItem(QGraphicsItem *item) const
    {
        if (m_itemType == 0) {
            EquipmentBlockItem *e = dynamic_cast<EquipmentBlockItem*>(item);
            if (e) return e->equipName == m_name && qAbs(e->scenePos().x() - m_pos.x()) < 1 && qAbs(e->scenePos().y() - m_pos.y()) < 1;
        }
        if (m_itemType == 2) {
            CategoryBoxItem *c = dynamic_cast<CategoryBoxItem*>(item);
            if (c) return c->title() == m_title && qAbs(c->scenePos().x() - m_pos.x()) < 1;
        }
        if (m_itemType == 3) {
            TextLabelItem *t = dynamic_cast<TextLabelItem*>(item);
            if (t) return t->labelText == m_name && qAbs(t->scenePos().x() - m_pos.x()) < 1;
        }
        if (m_itemType == 1) {
            PartitionLineItem *p = dynamic_cast<PartitionLineItem*>(item);
            if (p) return p->isHorizontal == m_isHorizontal && qAbs(p->scenePos().x() - m_pos.x()) < 1 && qAbs(p->scenePos().y() - m_pos.y()) < 1;
        }
        if (m_itemType == 4) {
            SegmentationLineItem *s = dynamic_cast<SegmentationLineItem*>(item);
            if (s) return qAbs(s->scenePos().x() - m_pos.x()) < 1 && qAbs(s->scenePos().y() - m_pos.y()) < 1;
        }
        return false;
    }
    
    QGraphicsItem* createItem() const
    {
        if (m_itemType == 0) {
            EquipmentBlockItem *e = new EquipmentBlockItem(m_name, m_pos.x(), m_pos.y(), m_rect.width(), m_rect.height(), nullptr, m_equipType);
            e->equipInfo = m_equipInfo;
            e->setEquipmentColor(QColor(m_equipColor));
            return e;
        }
        if (m_itemType == 2) {
            CategoryBoxItem *c = new CategoryBoxItem(m_pos.x(), m_pos.y(), m_rect.width(), m_rect.height());
            c->setTitle(m_title);
            return c;
        }
        if (m_itemType == 3) {
            TextLabelItem *t = new TextLabelItem(m_name, m_pos.x(), m_pos.y(), m_fontSize, QColor(m_labelColor));
            return t;
        }
        if (m_itemType == 1) {
            PartitionLineItem *p = new PartitionLineItem(m_isHorizontal, m_isHorizontal ? m_pos.y() : m_pos.x(), m_sceneW, m_sceneH);
            return p;
        }
        if (m_itemType == 4) {
            SegmentationLineItem *s = new SegmentationLineItem(m_pos.x(), m_pos.y(), m_lineDx, m_lineDy, m_equipType);
            return s;
        }
        return nullptr;
    }
};

class MoveItemCommand : public Command
{
public:
    MoveItemCommand(QGraphicsItem *item, const QPointF &oldPos, const QPointF &newPos, const QString &desc = QString::fromUtf8("移动项目"))
        : m_item(item), m_oldPos(oldPos), m_newPos(newPos), m_description(desc) {}
    
    void undo(QGraphicsScene *scene) override
    {
        if (m_item) {
            m_item->setPos(m_oldPos);
        }
    }
    
    void redo(QGraphicsScene *scene) override
    {
        if (m_item) {
            m_item->setPos(m_newPos);
        }
    }
    
    QString getDescription() const override { return m_description; }
    
private:
    QGraphicsItem *m_item;
    QPointF m_oldPos;
    QPointF m_newPos;
    QString m_description;
};

class DeleteItemsListCommand : public Command{
public:
    DeleteItemsListCommand(const QList<QGraphicsItem*> &items, const QString &desc = QString::fromUtf8("批量删除"))
        : m_description(desc)
    {
        for (QGraphicsItem *item : items) {
            m_items.append(new DeleteItemCommand(item));
        }
    }
    
    ~DeleteItemsListCommand()
    {
        qDeleteAll(m_items);
    }
    
    void undo(QGraphicsScene *scene) override
    {
        for (DeleteItemCommand *cmd : m_items) {
            cmd->undo(scene);
        }
    }
    
    void redo(QGraphicsScene *scene) override
    {
        for (DeleteItemCommand *cmd : m_items) {
            cmd->redo(scene);
        }
    }
    
    QString getDescription() const override { return m_description; }
    
private:
    QString m_description;
    QList<DeleteItemCommand*> m_items;
};

/**
 * @brief 添加项目的撤销命令
 *
 * 与 DeleteItemCommand 共用同一套"快照/重建"逻辑，但语义相反：
 *   undo → 删除刚添加的项目
 *   redo → 按快照重新创建
 *
 * 不能直接复用 DeleteItemCommand 做"添加"：它的 undo 是"重建"，
 * 会导致撤销一次添反而多出一个项目。
 */
class AddSnapshotCommand : public Command
{
public:
    AddSnapshotCommand(QGraphicsItem *item, const QString &desc = QString::fromUtf8("添加项目"))
        : m_deleteSnapshot(new DeleteItemCommand(item, desc)), m_description(desc) {}

    ~AddSnapshotCommand() override { delete m_deleteSnapshot; }

    void undo(QGraphicsScene *scene) override { m_deleteSnapshot->redo(scene); }   // 删除刚添加的
    void redo(QGraphicsScene *scene) override { m_deleteSnapshot->undo(scene); }   // 按快照重建

    QString getDescription() const override { return m_description; }

private:
    DeleteItemCommand *m_deleteSnapshot = nullptr;
    QString m_description;
};

class CommandManager : public QObject
{
    Q_OBJECT
public:
    explicit CommandManager(QObject *parent = nullptr) : QObject(parent), m_undoLimit(50) {}
    
    void push(Command *cmd)
    {
        m_undoStack.push(cmd);
        m_redoStack.clear();
        
        while (m_undoStack.size() > m_undoLimit) {
            delete m_undoStack.takeFirst();
        }
        
        emit commandPushed();
    }
    
    bool canUndo() const { return !m_undoStack.isEmpty(); }
    bool canRedo() const { return !m_redoStack.isEmpty(); }
    
    void undo(QGraphicsScene *scene)
    {
        if (m_undoStack.isEmpty()) return;
        
        Command *cmd = m_undoStack.pop();
        cmd->undo(scene);
        m_redoStack.push(cmd);
        
        emit commandExecuted();
    }
    
    void redo(QGraphicsScene *scene)
    {
        if (m_redoStack.isEmpty()) return;
        
        Command *cmd = m_redoStack.pop();
        cmd->redo(scene);
        m_undoStack.push(cmd);
        
        emit commandExecuted();
    }
    
    void clear()
    {
        qDeleteAll(m_undoStack);
        qDeleteAll(m_redoStack);
        m_undoStack.clear();
        m_redoStack.clear();
    }
    
    QString getUndoDescription() const
    {
        if (m_undoStack.isEmpty()) return QString::fromUtf8("无法撤销");
        return m_undoStack.top()->getDescription();
    }
    
    QString getRedoDescription() const
    {
        if (m_redoStack.isEmpty()) return QString::fromUtf8("无法重做");
        return m_redoStack.top()->getDescription();
    }
    
    int undoCount() const { return m_undoStack.size(); }
    int redoCount() const { return m_redoStack.size(); }
    
signals:
    void commandPushed();
    void commandExecuted();
    
private:
    QStack<Command*> m_undoStack;
    QStack<Command*> m_redoStack;
    int m_undoLimit;
};

#endif
