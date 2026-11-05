/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
/**
 * @file placardstatistics.h
 * @brief 标示牌统计模块
 *
 * 统计操作票中"需要携带去现场悬挂"的标示牌数量。
 * 只统计挂设动作（悬挂/挂设/加挂/挂）对应的标示牌，
 * "收回/拆除/取下/摘除/撤除"等步骤不计入。
 */

#ifndef PLACARDSTATISTICS_H
#define PLACARDSTATISTICS_H

#include <QString>
#include <QList>
#include "operationticket/operationticket.h"

/**
 * @brief 单类标示牌的统计结果
 */
struct PlacardStat {
    QString displayName;      //!< 显示名称，如 "禁止合闸，有人工作"
    int count = 0;            //!< 需要携带的数量（仅统计悬挂）
    QList<int> stepNumbers;   //!< 涉及的步骤序号（已去重、升序）
};

/**
 * @brief 统计操作票步骤中需要悬挂的各类标示牌数量
 * @param steps 操作票步骤列表
 * @return 固定顺序的 5 类标示牌统计结果（数量可能为 0）
 *
 * 统计口径：
 * 1. 只统计"悬挂/挂设/加挂/挂"等挂设动作涉及的标示牌；"收回/拆除/取下/摘除/撤除"不计；
 * 2. 一条步骤中出现多块牌时分别计数；同一块牌重复出现按次数累计；
 * 3. 兼容全角/半角逗号与顿号、中英文引号与括号、空格与换行；
 * 4. "禁止操作"不会把"禁止操作，有人工作"重复计入（长名优先匹配）；
 * 5. "在此工作"等其他标示牌不纳入统计。
 */
QList<PlacardStat> countPlacardsForHanging(const QList<OperationStep> &steps);

#endif // PLACARDSTATISTICS_H
