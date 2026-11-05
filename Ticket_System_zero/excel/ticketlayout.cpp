/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
/**
 * @file ticketlayout.cpp
 * @brief 操作票 Excel 模板版式探测实现
 *
 * 只读流程：
 * 1. 打开模板、取第一个工作表；
 * 2. 扫描 B 列"顺序"得到每页页首行，扫描 A 列"备注"得到备注行；
 * 3. 用"页首行 + 备注行"推导每页步骤区、容量、转下页行、签名行；
 * 4. 扫描第一页上方的标签（编号/发令单位/…），按"标签所在合并区的右邻列"定位写入格；
 * 5. 汇总成 TicketTemplateLayout，供日志核对。
 */

#include "ticketlayout.h"

#include <QFileInfo>
#include <QChar>

#ifdef QXLSX_LIBRARY
#include "xlsxdocument.h"
#include "xlsxworksheet.h"
#include "xlsxcellrange.h"
#endif

namespace {

/** 转成 1 起列的字母名，如 7 -> "G"、"27" -> "AA" */
QString columnName(int column)
{
    QString name;
    while (column > 0) {
        const int remainder = (column - 1) % 26;
        name.prepend(QChar('A' + remainder));
        column = (column - 1) / 26;
    }
    return name;
}

/** 单元格地址，如 (3, 7) -> "G3" */
QString cellName(int row, int column)
{
    return columnName(column) + QString::number(row);
}

/**
 * 去掉空格（含全角空格）与首尾标点，便于把 "编 号"、"操作任务：" 这类写法
 * 都归一到同一个标签文本。
 */
QString normalizeLabel(const QString &text)
{
    QString result;
    result.reserve(text.size());
    for (int i = 0; i < text.size(); ++i) {
        const QChar ch = text.at(i);
        if (ch.isSpace()) {
            continue;
        }
        result.append(ch);
    }

    // 去掉结尾的冒号/逗号/顿号/句号（模板里"操作任务："就是这种写法）
    while (!result.isEmpty()) {
        const ushort code = result.at(result.size() - 1).unicode();
        const bool trailingPunct = (code == ':' || code == 0xFF1A      // : ：
                                    || code == ',' || code == 0xFF0C   // , ，
                                    || code == 0x3001                  // 、
                                    || code == '.' || code == 0x3002   // . 。
                                    || code == ';' || code == 0xFF1B); // ; ；
        if (!trailingPunct) {
            break;
        }
        result.chop(1);
    }

    return result;
}

} // namespace

QString TicketTemplateLayout::summary() const
{
    if (!valid) {
        return QString("模板版式探测失败：%1").arg(error);
    }

    QStringList lines;
    lines << QString("工作表：%1（有效区 A%2 ~ 第%3行）")
                 .arg(sheetName)
                 .arg(firstRow)
                 .arg(lastRow);
    lines << QString("页块数量：%1").arg(pages.size());
    for (const TicketPage &page : pages) {
        lines << QString("  第%1页：页首行=%2，步骤行=%3-%4（容量 %5），转下页=%6，备注=%7，签名=%8")
                     .arg(page.pageIndex)
                     .arg(page.headerRow)
                     .arg(page.firstStepRow)
                     .arg(page.lastStepRow)
                     .arg(page.capacity)
                     .arg(page.nextPageRow)
                     .arg(page.remarkRow)
                     .arg(page.signatureRow);
    }

    lines << QString("序号列=%1，操作项目列=%2，操作项目合并区=%3")
                 .arg(columnName(sequenceColumn))
                 .arg(columnName(contentColumn))
                 .arg(contentRange);

    lines << QString("基本信息字段：%1 个").arg(fields.size());
    for (const TicketField &field : fields) {
        lines << QString("  %1 %2（标签 %3）→ 写入 %4")
                     .arg(field.key)
                     .arg(field.label)
                     .arg(cellName(field.labelRow, field.labelColumn))
                     .arg(field.valueRange);
    }

    for (const QString &warning : warnings) {
        lines << QString("警告：%1").arg(warning);
    }

    return lines.join("\n");
}

TicketTemplateLayout detectTicketTemplateLayout(const QString &xlsxPath)
{
    TicketTemplateLayout layout;

#ifndef QXLSX_LIBRARY
    layout.error = QString::fromUtf8("当前编译未包含 QXlsx，无法读取 Excel 模板");
    return layout;
#else
    const QFileInfo fileInfo(xlsxPath);
    if (!fileInfo.exists() || !fileInfo.isFile()) {
        layout.error = QString("模板文件不存在：%1").arg(xlsxPath);
        return layout;
    }

    QXlsx::Document document(xlsxPath);
    if (!document.load()) {
        layout.error = QString("无法打开模板文件（可能已损坏或不是 .xlsx）：%1").arg(xlsxPath);
        return layout;
    }

    const QStringList sheetNames = document.sheetNames();
    if (sheetNames.isEmpty()) {
        layout.error = QString("模板中没有工作表：%1").arg(xlsxPath);
        return layout;
    }

    layout.sheetName = sheetNames.first();
    document.selectSheet(layout.sheetName);
    QXlsx::Worksheet *sheet = document.currentWorksheet();
    if (!sheet) {
        layout.error = QString("无法读取工作表：%1").arg(layout.sheetName);
        return layout;
    }

    const QXlsx::CellRange dimension = sheet->dimension();
    layout.firstRow = qMax(1, dimension.firstRow());
    layout.lastRow = qMax(1, dimension.lastRow());
    const int lastColumn = qMax(1, dimension.lastColumn());
    const QList<QXlsx::CellRange> merges = sheet->mergedCells();

    // 读取单元格文本（已去空格），用于标签匹配
    auto cellText = [sheet](int row, int column) {
        return normalizeLabel(sheet->read(row, column).toString());
    };

    // 找出包含指定单元格的合并区；没有则返回无效 CellRange
    auto mergeAt = [&merges](int row, int column) {
        for (const QXlsx::CellRange &range : merges) {
            if (range.firstRow() <= row && row <= range.lastRow() &&
                range.firstColumn() <= column && column <= range.lastColumn()) {
                return range;
            }
        }
        return QXlsx::CellRange();
    };

    // ---------- 1. 扫描页首行（B 列"顺序"）与备注行（A 列"备注"） ----------
    QList<int> headerRows;
    QList<int> remarkRows;
    for (int row = 1; row <= layout.lastRow; ++row) {
        if (cellText(row, 1) == QString::fromUtf8("备注")) {
            remarkRows.append(row);
        }
        if (cellText(row, 2) == QString::fromUtf8("顺序")) {
            headerRows.append(row);
        }
    }

    if (headerRows.isEmpty()) {
        layout.error = QString("未找到页首行：模板 B 列中应有\"顺序\"字样");
        return layout;
    }

    // ---------- 2. 由页首行 + 备注行推导每页布局 ----------
    for (int i = 0; i < headerRows.size(); ++i) {
        const int headerRow = headerRows.at(i);
        const int nextHeaderRow = (i + 1 < headerRows.size()) ? headerRows.at(i + 1)
                                                              : layout.lastRow + 1;

        int remarkRow = 0;
        for (int candidate : remarkRows) {
            if (candidate > headerRow && candidate < nextHeaderRow) {
                remarkRow = candidate;
                break;
            }
        }

        if (remarkRow == 0) {
            layout.warnings << QString("第%1页（页首行 %2）之后没有找到\"备注\"行，已跳过")
                                   .arg(i + 1)
                                   .arg(headerRow);
            continue;
        }

        TicketPage page;
        page.pageIndex = layout.pages.size() + 1;
        page.headerRow = headerRow;
        page.firstStepRow = headerRow + 1;
        page.remarkRow = remarkRow;
        page.nextPageRow = remarkRow - 1;
        page.signatureRow = remarkRow + 1;
        page.lastStepRow = remarkRow - 2;
        page.capacity = page.lastStepRow - page.firstStepRow + 1;

        if (page.capacity <= 0) {
            layout.warnings << QString("第%1页（页首行 %2，备注行 %3）可用步骤行数不足，已跳过")
                                   .arg(page.pageIndex)
                                   .arg(headerRow)
                                   .arg(remarkRow);
            continue;
        }

        layout.pages.append(page);
    }

    if (layout.pages.isEmpty()) {
        layout.error = QString("未能推导出任何有效页块，请检查模板的\"顺序\"/\"备注\"标签");
        return layout;
    }

    // ---------- 3. 序号列 / 操作项目列 / 操作项目合并区 ----------
    const int firstHeaderRow = layout.pages.first().headerRow;
    for (int column = 1; column <= lastColumn; ++column) {
        const QString text = cellText(firstHeaderRow, column);
        if (text == QString::fromUtf8("顺序")) {
            layout.sequenceColumn = column;
        } else if (text.contains(QString::fromUtf8("操作项目"))) {
            layout.contentColumn = column;
        }
    }
    if (layout.sequenceColumn == 0) {
        layout.sequenceColumn = 2;   // 兜底：沿用常见的 B 列
        layout.warnings << QString("未在页首行找到\"顺序\"列，暂按 B 列处理");
    }
    if (layout.contentColumn == 0) {
        layout.contentColumn = 3;    // 兜底：沿用常见的 C 列
        layout.warnings << QString("未在页首行找到\"操作项目\"列，暂按 C 列处理");
    }

    const TicketPage &firstPage = layout.pages.first();
    const QXlsx::CellRange contentMerge = mergeAt(firstPage.firstStepRow, layout.contentColumn);
    layout.contentRange = contentMerge.isValid()
                              ? contentMerge.toString()
                              : cellName(firstPage.firstStepRow, layout.contentColumn);

    // ---------- 4. 基本信息字段（仅第一页上方） ----------
    struct FieldDef {
        const char *key;
        const char *label;
    };
    static const FieldDef kFieldDefs[] = {
        { "ticketNumber",  "编号" },
        { "issuingUnit",   "发令单位" },
        { "issuer",        "发令人" },
        { "recipient",     "受令人" },
        { "orderTime",     "受令时间" },
        { "startTime",     "操作开始时间" },
        { "endTime",       "操作结束时间" },
        { "operationTask", "操作任务" },
    };

    for (int row = 1; row < firstHeaderRow; ++row) {
        for (int column = 1; column <= lastColumn; ++column) {
            const QString text = cellText(row, column);
            if (text.isEmpty()) {
                continue;
            }
            for (const FieldDef &definition : kFieldDefs) {
                if (text != QString::fromUtf8(definition.label)) {
                    continue;
                }

                TicketField field;
                field.key = QString::fromUtf8(definition.key);
                field.label = text;
                field.labelRow = row;
                field.labelColumn = column;

                // 标签若跨合并区（如 A5:B5），内容写在合并区右侧一列；否则写在标签右侧一列
                const QXlsx::CellRange labelMerge = mergeAt(row, column);
                field.valueRow = row;
                field.valueColumn = labelMerge.isValid() ? labelMerge.lastColumn() + 1 : column + 1;

                if (field.valueColumn > lastColumn) {
                    layout.warnings << QString("字段\"%1\"（%2）右侧没有可写单元格")
                                           .arg(field.label)
                                           .arg(cellName(row, column));
                    continue;
                }

                const QXlsx::CellRange valueMerge = mergeAt(field.valueRow, field.valueColumn);
                field.valueRange = valueMerge.isValid()
                                       ? valueMerge.toString()
                                       : cellName(field.valueRow, field.valueColumn);

                layout.fields.append(field);
                break;
            }
        }
    }

    // 标题：第一页上方 A 列中带"操作票"字样的单元格（如 A2）
    for (int row = 1; row < firstHeaderRow; ++row) {
        const QString text = cellText(row, 1);
        if (text.contains(QString::fromUtf8("操作票"))) {
            TicketField title;
            title.key = QStringLiteral("title");
            title.label = text;
            title.labelRow = row;
            title.labelColumn = 1;
            title.valueRow = row;
            title.valueColumn = 1;
            const QXlsx::CellRange titleMerge = mergeAt(row, 1);
            title.valueRange = titleMerge.isValid() ? titleMerge.toString() : cellName(row, 1);
            layout.fields.prepend(title);
            break;
        }
    }
    if (layout.fields.isEmpty() || layout.fields.first().key != QStringLiteral("title")) {
        layout.warnings << QString("未找到标题单元格（第一页上方 A 列应含\"操作票\"字样）");
    }

    if (layout.fields.size() < 9) {
        layout.warnings << QString("基本信息字段只识别到 %1 个（预期标题 + 8 项）")
                               .arg(layout.fields.size());
    }

    layout.valid = true;
    return layout;
#endif // QXLSX_LIBRARY
}
