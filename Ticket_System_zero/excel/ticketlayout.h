/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
/**
 * @file ticketlayout.h
 * @brief 操作票 Excel 模板版式探测（只读）
 *
 * 目的：不再在代码里硬编码"页起始行 10/31/57…""每页 14/19 行""备注行 = 组首行+20"
 * 这些数字，而是直接从模板中读出真实版式。
 *
 * 模板里的天然锚点（当前 空白操作票.xlsx 均满足）：
 * - 每页页首行的 B 列写着"顺序"；
 * - 每页备注行的 A 列写着"备注"；
 * - 基本信息区的标签写在 A 列 / F 列（如"编 号""发 令 单 位""受 令 时 间"）。
 *
 * 由"页首行 + 备注行"即可推出该页全部布局：
 *   步骤区 = 页首行+1 … 备注行-2
 *   转下页 = 备注行-1
 *   签名行 = 备注行+1
 *   每页容量 = 备注行 - 页首行 - 2
 *
 * 本模块只负责"读"，不修改任何单元格，供日志核对与后续写入逻辑改造使用。
 */

#ifndef EXCEL_TICKETLAYOUT_H
#define EXCEL_TICKETLAYOUT_H

#include <QString>
#include <QStringList>
#include <QList>

/**
 * @brief 模板中的一个基本信息字段（标签 + 应写入的单元格）
 */
struct TicketField {
    QString key;           //!< 内部键：title / ticketNumber / issuingUnit / ...
    QString label;         //!< 模板中的标签文字（已去掉空格），如"编号"
    int labelRow = 0;      //!< 标签所在行（从 1 开始）
    int labelColumn = 0;   //!< 标签所在列（从 1 开始）
    int valueRow = 0;      //!< 填写内容应写入的行（合并区左上角）
    int valueColumn = 0;   //!< 填写内容应写入的列（合并区左上角）
    QString valueRange;    //!< 合并区文本，如 "G3:I3"；未合并时为单个单元格地址
};

/**
 * @brief 模板中的一页（一个"页块"）
 */
struct TicketPage {
    int pageIndex = 0;     //!< 页码（从 1 开始）
    int headerRow = 0;     //!< 页首行：B 列写着"顺序"的那一行
    int firstStepRow = 0;  //!< 本页第一条步骤所在行
    int lastStepRow = 0;   //!< 本页最后一条步骤可用的行
    int capacity = 0;      //!< 本页能放多少条步骤
    int nextPageRow = 0;   //!< "转下页"标记行
    int remarkRow = 0;     //!< 备注行
    int signatureRow = 0;  //!< 签名行
};

/**
 * @brief 模板版式探测结果
 */
struct TicketTemplateLayout {
    bool valid = false;          //!< 是否探测成功
    QString sheetName;           //!< 使用的工作表名
    QString error;               //!< 失败原因（valid=false 时有效）
    QStringList warnings;        //!< 探测过程中发现的可疑点
    QList<TicketPage> pages;     //!< 按顺序排列的页块
    QList<TicketField> fields;   //!< 基本信息字段锚点（仅第一页上方）
    int sequenceColumn = 0;      //!< 序号列（通常 B 列）
    int contentColumn = 0;       //!< 操作项目列（通常 C 列）
    QString contentRange;        //!< 操作项目合并区，如 "C10:H10"
    int firstRow = 0;            //!< 工作表有效区起始行
    int lastRow = 0;             //!< 工作表有效区结束行

    /**
     * @brief 生成便于写日志的多行摘要
     */
    QString summary() const;
};

/**
 * @brief 读取 Excel 模板并探测其版式
 * @param xlsxPath 模板文件路径（.xlsx）
 * @return 探测结果；文件不存在/格式不支持/未编译 QXlsx 时 valid=false
 *
 * 该函数只读文件，不会修改模板内容。
 */
TicketTemplateLayout detectTicketTemplateLayout(const QString &xlsxPath);

#endif // EXCEL_TICKETLAYOUT_H
