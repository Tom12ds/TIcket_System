/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
/**
 * @file placardstatistics.cpp
 * @brief 标示牌统计模块实现
 *
 * 核心思路：
 * 1. 先对步骤文本做"归一化"：去掉空格/引号/括号/逗号顿号冒号，句号问号感叹号换成句子分隔符；
 * 2. 用"长名优先"的顺序匹配 5 类标示牌，命中后用占位符覆盖该段，避免短名重复计数；
 * 3. 每命中一次，回头找同一句里最近的动作词：
 *    挂设类（悬挂/挂设/加挂/挂）→ 计入；
 *    收回类（收回/拆除/取下/摘除/撤除/撤销/摘掉/收掉）→ 不计；
 *    没有动作词时，若同一句后半段出现挂设动作（如"……标示牌悬挂在1QF上"）也计入。
 */

#include "placardstatistics.h"

#include <QString>
#include <QStringList>
#include <algorithm>

namespace {

const QChar kSentenceMark(0x0001);  // 句子分隔占位符
const QChar kConsumed(0x0002);      // 已匹配区段占位符

struct PlacardDef {
    const char *display;   // 显示名称（UTF-8）
    const char *pattern;   // 归一化后的匹配串（UTF-8）
};

// 长名在前、短名在后：长名先匹配并占位，短名不会重复计数
const PlacardDef kPlacards[] = {
    { "禁止合闸，线路有人工作", "禁止合闸线路有人工作" },
    { "禁止合闸，有人工作",     "禁止合闸有人工作" },
    { "禁止操作，有人工作",     "禁止操作有人工作" },
    { "禁止分闸",               "禁止分闸" },
    { "禁止操作",               "禁止操作" }
};

/** 是否是需要忽略的标点（引号、括号、逗号、顿号、冒号、分号） */
bool isIgnoredPunct(const QChar &ch)
{
    switch (ch.unicode()) {
    case '"': case '\'':
    case 0x201C: case 0x201D:          // “ ”
    case 0x2018: case 0x2019:          // ‘ ’
    case 0x300C: case 0x300D:          // 「 」
    case 0x300E: case 0x300F:          // 『 』
    case 0x300A: case 0x300B:          // 《 》
    case 0xFF08: case 0xFF09:          // （ ）
    case '(': case ')':
    case 0xFF0C: case ',':             // ， ,
    case 0x3001:                       // 、
    case 0xFF1A: case ':':             // ： :
    case 0xFF1B: case ';':             // ； ;
        return true;
    default:
        return false;
    }
}

/** 是否是句子结束符（换行按空白处理，避免"禁止合闸，\n有人工作"被拆成两句） */
bool isSentenceEnd(const QChar &ch)
{
    switch (ch.unicode()) {
    case 0x3002:                       // 。
    case 0xFF01: case '!':             // ！
    case 0xFF1F: case '?':             // ？
        return true;
    default:
        return false;
    }
}

/**
 * @brief 归一化步骤文本，便于匹配
 * 去掉空白与标点；句子结束符保留为 kSentenceMark，便于在同一句内查找动作词
 */
QString normalizeText(const QString &text)
{
    QString out;
    out.reserve(text.size());
    for (int i = 0; i < text.size(); ++i) {
        const QChar ch = text.at(i);
        if (isSentenceEnd(ch)) {
            if (!out.isEmpty() && out.at(out.size() - 1) != kSentenceMark) {
                out.append(kSentenceMark);
            }
            continue;
        }
        if (ch.isSpace() || isIgnoredPunct(ch)) {
            continue;
        }
        out.append(ch);
    }
    return out;
}

/** 在 [start, end) 范围内找 words 中最后出现的位置，找不到返回 -1 */
int lastIndexOfAny(const QString &text, const QStringList &words, int start, int end)
{
    int best = -1;
    for (const QString &w : words) {
        const int from = end - w.size();
        if (from < start) continue;
        const int p = text.lastIndexOf(w, from);
        if (p >= start && p + w.size() <= end && p > best) {
            best = p;
        }
    }
    return best;
}

/** 在 [start, end) 范围内找 words 中最早出现的位置，找不到返回 -1 */
int firstIndexOfAny(const QString &text, const QStringList &words, int start, int end)
{
    int best = -1;
    for (const QString &w : words) {
        const int p = text.indexOf(w, start);
        if (p >= 0 && p + w.size() <= end && (best < 0 || p < best)) {
            best = p;
        }
    }
    return best;
}

enum class PlacardAction { None, Hang, Remove };

/**
 * @brief 判断某次标示牌出现属于"悬挂"还是"收回/拆除"
 * @param text 归一化后的步骤文本
 * @param occStart 牌名起始位置
 * @param occEnd 牌名结束位置（不含）
 */
PlacardAction actionOfOccurrence(const QString &text, int occStart, int occEnd)
{
    static const QStringList hangVerbs = { QStringLiteral("悬挂"), QStringLiteral("挂设"),
                                           QStringLiteral("加挂"), QStringLiteral("挂") };
    static const QStringList removeVerbs = { QStringLiteral("收回"), QStringLiteral("拆除"),
                                              QStringLiteral("取下"), QStringLiteral("摘除"),
                                              QStringLiteral("撤除"), QStringLiteral("撤销"),
                                              QStringLiteral("摘掉"), QStringLiteral("收掉") };

    // 限定在同一句内
    int segStart = text.lastIndexOf(kSentenceMark, occStart) + 1;
    int segEnd = text.indexOf(kSentenceMark, occEnd);
    if (segEnd < 0) {
        segEnd = text.size();
    }

    const int lastHang = lastIndexOfAny(text, hangVerbs, segStart, occStart);
    const int lastRemove = lastIndexOfAny(text, removeVerbs, segStart, occStart);

    if (lastHang < 0 && lastRemove < 0) {
        // 兜底：牌名写在动作前面（如"……标示牌悬挂在1QF上"）
        if (firstIndexOfAny(text, hangVerbs, occEnd, segEnd) >= 0) {
            return PlacardAction::Hang;
        }
        return PlacardAction::None;
    }

    // 取离牌名最近的那个动作词
    return (lastRemove > lastHang) ? PlacardAction::Remove : PlacardAction::Hang;
}

} // namespace

QList<PlacardStat> countPlacardsForHanging(const QList<OperationStep> &steps)
{
    QList<PlacardStat> result;
    for (const PlacardDef &def : kPlacards) {
        PlacardStat stat;
        stat.displayName = QString::fromUtf8(def.display);
        stat.count = 0;
        result.append(stat);
    }

    for (const OperationStep &step : steps) {
        QString text = normalizeText(step.description);
        if (text.isEmpty()) {
            continue;
        }

        for (int i = 0; i < result.size(); ++i) {
            const QString pattern = QString::fromUtf8(kPlacards[i].pattern);
            int searchFrom = 0;
            while (searchFrom < text.size()) {
                const int pos = text.indexOf(pattern, searchFrom);
                if (pos < 0) {
                    break;
                }
                const int endPos = pos + pattern.size();

                if (actionOfOccurrence(text, pos, endPos) == PlacardAction::Hang) {
                    result[i].count += 1;
                    if (!result[i].stepNumbers.contains(step.sequence)) {
                        result[i].stepNumbers.append(step.sequence);
                    }
                }

                // 用占位符覆盖已匹配区段，避免"禁止操作"重复匹配"禁止操作，有人工作"
                for (int k = pos; k < endPos; ++k) {
                    text[k] = kConsumed;
                }
                searchFrom = endPos;
            }
        }
    }

    for (PlacardStat &stat : result) {
        std::sort(stat.stepNumbers.begin(), stat.stepNumbers.end());
    }
    return result;
}
