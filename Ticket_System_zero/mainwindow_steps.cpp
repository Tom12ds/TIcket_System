/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
#include "mainwindow.h"
#include "logger/logger.h"

// ElaWidgetTools组件头文件
#include "ElaTheme.h"
#define eTheme ElaTheme::getInstance()
#include "ElaIcon.h"
#define eIcon ElaIcon::getInstance()

// Qt核心组件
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
#include <QItemSelection>
#include <QItemSelectionModel>
#include <QFile>
#include <QTextStream>
#include <QFileDialog>
#include <QStandardPaths>
#include <QApplication>
#include <QDesktopServices>
#include <QDir>
#include <QCoreApplication>
#include <QIcon>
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
#include <QKeyEvent>
#include <QEvent>
#include <QDropEvent>
#include <QDragMoveEvent>
#include <QDragEnterEvent>
#include <QMimeData>
#include <QCursor>
#include <QClipboard>
#include <QInputDialog>
#include <QDialog>
#include <QDialogButtonBox>
#include <QTimeEdit>
#include <QTime>
#include <QCheckBox>
#include <QListWidget>
#include <QTextCursor>
#include <QTextBlock>
#include <QStyledItemDelegate>
#include <QPlainTextEdit>
#include <QStandardItemModel>
#include <QStandardItem>
#include <QThread>
#include <QToolButton>
#include <QStringListModel>
#include <QScreen>
#include <QPixmap>
#include <QDataStream>
#include <memory>
#include <algorithm>

// 操作步骤管理相关函数实现将在这里添加
// 由于函数较大，将逐步从mainwindow.cpp中提取并移动到这里

void MainWindow::updateStepsTable()
{
    QList<OperationStep> pageSteps = currentTicket->getStepsForPage(currentPage);
    int totalPages = currentTicket->getTotalPages();

    // 如果总页数为0，说明没有步骤，设置为1页
    if (totalPages == 0) {
        totalPages = 1;
    }

    // 关键修复：在更新表格前，先完全重置表格状态，清除拖拽相关状态
    // 先关闭所有打开的编辑器，避免编辑状态与拖拽状态冲突               
    // 让表格失去焦点，这会自动关闭所有打开的编辑器
    stepsTable->clearFocus();
    
    // 让所有可能打开的编辑器失去焦点
    QModelIndex currentIdx = stepsTable->currentIndex();
    if (currentIdx.isValid()) {
        QWidget *editor = stepsTable->indexWidget(currentIdx);
        if (editor) {
            editor->clearFocus();
        }
    }
    // 关闭所有可能打开的编辑器
    for (int i = 0; i < stepsTable->rowCount(); i++) {
        for (int j = 0; j < stepsTable->columnCount(); j++) {
            QModelIndex idx = stepsTable->model()->index(i, j);
            if (idx.isValid()) {
                QWidget *editor = stepsTable->indexWidget(idx);
                if (editor) {
                    editor->clearFocus();
                }
            }
        }
    }
    
    // 先确保所有行都可见，避免状态导致行被拖拽隐藏
    for (int i = 0; i < stepsTable->rowCount(); i++) {
        stepsTable->showRow(i);
    }
    
    // 清除选择状态，避免拖拽状态影响
    stepsTable->clearSelection();
    stepsTable->setCurrentItem(nullptr);
    
    // 关键修复：在清空内容前，先强制刷新视图，清除拖拽状态
    stepsTable->viewport()->update();
    QApplication::processEvents();
    
    // 完全重置行数，强制清除所有内部状态（包括拖拽状态）
    // 注意：先清空内容，再重置行数，避免item引用失效
    stepsTable->clearContents();
    
    // 重置行数，强制清除所有内部状态
    stepsTable->setRowCount(0);
    stepsTable->setRowCount(14); // 固定14行
    
    for (int i = 0; i < 14; i++) {
        // 顺序列（索引0）
        QTableWidgetItem *seqItem = new QTableWidgetItem();
        if (i < pageSteps.size()) {
            int seqNumber = (currentPage - 1) * 14 + i + 1;
            seqItem->setText(QString::number(seqNumber));
        }
        seqItem->setTextAlignment(Qt::AlignCenter);
        // 顺序列不可编辑
        seqItem->setFlags(seqItem->flags() & ~Qt::ItemIsEditable);
        stepsTable->setItem(i, 0, seqItem);

        // 操作项目列（索引1）
        QTableWidgetItem *descItem = new QTableWidgetItem();
        if (i < pageSteps.size()) {
            QString desc = pageSteps[i].description;
            // 清理不可见字符，但保留换行符
            desc.replace(QChar(0xFEFF), ' ');
            desc.replace(QChar(0x00A0), ' ');
            desc.replace(QChar(0x200B), ' ');
            desc.replace(QChar(0x200C), ' ');
            desc.replace(QChar(0x200D), ' ');
            desc.replace(QChar(0x3000), ' ');
            // 不调用simplified()，保留换行符和多行格式
            descItem->setData(Qt::EditRole, desc);  // 使用EditRole保存多行文本
            descItem->setText(desc);  // 同时设置text用于显示（QTableWidget会自动处理换行显示）
        }
        descItem->setTextAlignment(Qt::AlignVCenter | Qt::AlignLeft);
        // 设置操作项目列为可编辑
        descItem->setFlags(descItem->flags() | Qt::ItemIsEditable);
        // ====== 设置操作项目列的字体样式 ======
        // 与保存到 Excel 一致：超过 41 字时缩小字体（每多约 10 字减 1 号，最小 8 号）
        const int maxCharsPerLine = 41;
        int descLen = (i < pageSteps.size()) ? pageSteps[i].description.length() : 0;
        int fontSize = 12;
        if (descLen > maxCharsPerLine) {
            fontSize = 12 - ((descLen - maxCharsPerLine + 9) / 10);
            if (fontSize < 8) fontSize = 8;
        }
        QFont descFont("SimSun", fontSize);
        descFont.setBold(true);
        descFont.setItalic(false);
        descItem->setFont(descFont);
        // 设置文字颜色（可以修改颜色代码，如 "#000000" 黑色，"#ff0000" 红色等）
        descItem->setForeground(QBrush(QColor("#2c3e50")));  // 深灰蓝色
        // ========================================
        stepsTable->setItem(i, 1, descItem);
        
        // 关键修复：每创建一个item后，立即确保行可见
        stepsTable->showRow(i);
    }

    // 更新分页标签
    if (pageLabel) {
        pageLabel->setText(QString("第%1页 / 共%2页").arg(currentPage).arg(totalPages));
    }

    // 更新翻页按钮状态
    prevPageBtn->setEnabled(currentPage > 1);
    nextPageBtn->setEnabled(currentPage < totalPages);
    
    // 关键修复：确保所有行都可见，并且所有item都正确设置（修复拖拽后行消失的问题）
    for (int i = 0; i < 14; i++) {
        stepsTable->showRow(i);  // 确保行可见
        
        // 确保每一行的item都存在且正确设置flags
        QTableWidgetItem *seqItem = stepsTable->item(i, 0);
        QTableWidgetItem *descItem = stepsTable->item(i, 1);
        
        if (seqItem) {
            // 确保item是启用的
            seqItem->setFlags(seqItem->flags() | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        }
        if (descItem) {
            // 确保item是启用的
            descItem->setFlags(descItem->flags() | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        }
    }
    
    // 关键修复：强制刷新视图，确保拖拽后文字正确显示
    // 清除选择状态，避免拖拽状态影响显示
    stepsTable->clearSelection();
    stepsTable->setCurrentItem(nullptr);
    
    // 关键修复：强制刷新每一行的显示区域
    for (int i = 0; i < 14; i++) {
        stepsTable->showRow(i);
        QTableWidgetItem *item = stepsTable->item(i, 0);
        if (item) {
            QRect rect = stepsTable->visualItemRect(item);
            stepsTable->update(rect);
        }
        item = stepsTable->item(i, 1);
        if (item) {
            QRect rect = stepsTable->visualItemRect(item);
            stepsTable->update(rect);
        }
    }
    
    // 强制刷新整个视图
    stepsTable->viewport()->update();  // 更新视口
    stepsTable->update();  // 更新整个表格
    stepsTable->repaint();  // 立即重绘
    QApplication::processEvents();  // 处理事件队列，确保界面更新
    
    // 再次确保所有行可见（双重保险）
    for (int i = 0; i < 14; i++) {
        stepsTable->showRow(i);
    }
}

void MainWindow::saveStepsToFile()
{
    if (currentTicket->operationTask.isEmpty()) {
        LOG("保存失败：操作任务为空");
        return;
    }

    QString tasksDir = OperationTaskConfig::getTasksDirectory();
    QPair<QString, QString> parts = OperationTaskConfig::parseFullTaskName(currentTicket->operationTask);
    QString stepFile;
    if (!parts.first.isEmpty() && !parts.second.isEmpty()) {
        stepFile = QDir(tasksDir).filePath(parts.first + "/" + parts.second + ".txt");
    } else {
        stepFile = QDir(tasksDir).filePath(currentTicket->operationTask + ".txt");
    }

    LOGV(QString("准备保存到文件: %1").arg(stepFile));

    QFile file(stepFile);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "保存失败",
            QString("无法打开文件进行写入：\n%1\n\n请检查文件权限或路径是否正确。").arg(stepFile));
        LOG(QString("文件打开失败: %1").arg(stepFile));
        return;
    }

    QTextStream out(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    out.setCodec("UTF-8");
#endif

    // 按照步骤顺序写入文件
    for (const OperationStep &step : currentTicket->steps) {
        out << step.sequence << ":" << step.description << "\n";
    }

    file.close();

    LOGV(QString("步骤已成功保存到文件: %1，步骤数=%2").arg(stepFile).arg(currentTicket->steps.size()));
}

void MainWindow::onAddStepClicked()
{
    // 兼容旧调用，默认使用单行插入
    onAddStepSingleClicked();
}

void MainWindow::onAddStepSingleClicked()
{
    // 单行插入：原有的添加步骤逻辑
    // 新建操作票时允许添加操作步骤（operationTask为空也可以添加）
    // 只有在已有操作任务但任务被删除的情况下才提示选择操作任务
    
    // 获取当前选中的行，如果没有选中，则插入到当前页的最后
    int selectedRow = stepsTable->currentRow();
    QList<OperationStep> pageSteps = currentTicket->getStepsForPage(currentPage);

    int insertIndex = -1;
    int newSequence = 1;

    if (selectedRow >= 0 && selectedRow < pageSteps.size()) {
        // 在选中行的下一个位置插入
        int selectedGlobalIndex = (currentPage - 1) * 14 + selectedRow;
        insertIndex = selectedGlobalIndex + 1;
        newSequence = pageSteps[selectedRow].sequence + 1;
    } else if (!pageSteps.isEmpty()) {
        // 如果没有选中或选中了空行，插入到当前页最后一个步骤之后
        insertIndex = (currentPage - 1) * 14 + pageSteps.size();
        newSequence = pageSteps.last().sequence + 1;
    } else {
        // 当前页为空，插入到第一个位置
        insertIndex = (currentPage - 1) * 14;
        // 计算新序号：如果前面有步骤，应该是前一个步骤序号+1，否则是1
        if (currentTicket->steps.size() > 0 && insertIndex > 0) {
            newSequence = currentTicket->steps[insertIndex - 1].sequence + 1;
        } else {
            // 如果完全没有步骤，序号从1开始
            // 如果有步骤，序号应该是最后一个步骤的序号+1
            if (currentTicket->steps.size() > 0) {
                newSequence = currentTicket->steps.last().sequence + 1;
            } else {
                newSequence = 1;
            }
        }
    }

    // 创建添加对话框
    QDialog dialog(this);
    dialog.setWindowTitle("添加操作项目");
    dialog.setModal(true);
    dialog.resize(600, 200);

    QVBoxLayout *layout = new QVBoxLayout(&dialog);

    QString insertPositionText;
    if (selectedRow >= 0 && selectedRow < pageSteps.size()) {
        insertPositionText = QString("新步骤将插入到序号 %1 之后").arg(pageSteps[selectedRow].sequence);
    } else if (!pageSteps.isEmpty()) {
        insertPositionText = QString("新步骤将插入到序号 %1 之后").arg(pageSteps.last().sequence);
    } else {
        insertPositionText = "新步骤将插入到开头";
    }

    QLabel *label = new QLabel(QString("%1，请输入操作项目内容：").arg(insertPositionText));
    layout->addWidget(label);
    
    // 提示标签
    QLabel *hintLabel = new QLabel("提示：输入设备名称时，按Tab键可自动完成（例如：输入\"1号\"按Tab键）");
    hintLabel->setStyleSheet("color: gray; font-size: 10px;");
    layout->addWidget(hintLabel);

    QTextEdit *textEdit = new QTextEdit();
    textEdit->setPlaceholderText("请输入操作项目描述...");
    textEdit->setMinimumHeight(100);
    layout->addWidget(textEdit);
    
    // 自动完成建议列表
    QListWidget *suggestionList = new QListWidget(&dialog);
    suggestionList->setVisible(false);
    suggestionList->setMaximumHeight(150);
    layout->addWidget(suggestionList);
    
    // 设置自动完成功能
    connect(textEdit, &QTextEdit::textChanged, [this, textEdit, suggestionList]() {
        QTextCursor cursor = textEdit->textCursor();
        int pos = cursor.position();
        QString text = textEdit->toPlainText();
        
        // 获取光标前的文本，查找最后一个可能的设备名称前缀
        QString beforeCursor = text.left(pos);
        int lastSpace = beforeCursor.lastIndexOf(' ');
        int lastNewline = beforeCursor.lastIndexOf('\n');
        int startPos = qMax(lastSpace, lastNewline) + 1;
        QString prefix = beforeCursor.mid(startPos);
        
        if (prefix.length() >= 1) {
            QStringList suggestions = getDeviceNameSuggestions(prefix);
            if (!suggestions.isEmpty()) {
                suggestionList->clear();
                for (const QString &suggestion : suggestions) {
                    suggestionList->addItem(suggestion);
                }
                suggestionList->setVisible(true);
                suggestionList->setCurrentRow(0);  // 默认选中第一项
            } else {
                suggestionList->setVisible(false);
            }
        } else {
            suggestionList->setVisible(false);
        }
    });
    
    // Tab键自动完成：创建事件过滤器
    class TabAutoCompleteFilter : public QObject {
    public:
        TabAutoCompleteFilter(QTextEdit *edit, QListWidget *list, QObject *parent = nullptr)
            : QObject(parent), textEdit(edit), suggestionList(list) {}
        
        bool eventFilter(QObject *obj, QEvent *event) override {
            if (event->type() == QEvent::KeyPress) {
                QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
                if (keyEvent->key() == Qt::Key_Tab && suggestionList->isVisible() && suggestionList->count() > 0) {
                    QListWidgetItem *currentItem = suggestionList->currentItem();
                    if (currentItem) {
                        QString selectedText = currentItem->text();
                        QTextCursor cursor = textEdit->textCursor();
                        int pos = cursor.position();
                        QString text = textEdit->toPlainText();
                        
                        // 查找要替换的前缀
                        QString beforeCursor = text.left(pos);
                        int lastSpace = beforeCursor.lastIndexOf(' ');
                        int lastNewline = beforeCursor.lastIndexOf('\n');
                        int startPos = qMax(lastSpace, lastNewline) + 1;
                        QString prefix = beforeCursor.mid(startPos);
                        
                        // 替换前缀为完整设备名称
                        cursor.setPosition(startPos);
                        cursor.setPosition(pos, QTextCursor::KeepAnchor);
                        cursor.insertText(selectedText);
                        
                        suggestionList->setVisible(false);
                        return true;  // 事件已处理
                    }
                }
            }
            return QObject::eventFilter(obj, event);
        }
    private:
        QTextEdit *textEdit;
        QListWidget *suggestionList;
    };
    
    textEdit->installEventFilter(new TabAutoCompleteFilter(textEdit, suggestionList, textEdit));
    
    // 点击建议列表项时自动完成
    connect(suggestionList, &QListWidget::itemDoubleClicked, [textEdit, suggestionList](QListWidgetItem *item) {
        QString selectedText = item->text();
        QTextCursor cursor = textEdit->textCursor();
        int pos = cursor.position();
        QString text = textEdit->toPlainText();
        
        // 查找要替换的前缀
        QString beforeCursor = text.left(pos);
        int lastSpace = beforeCursor.lastIndexOf(' ');
        int lastNewline = beforeCursor.lastIndexOf('\n');
        int startPos = qMax(lastSpace, lastNewline) + 1;
        
        // 替换前缀为完整设备名称
        cursor.setPosition(startPos);
        cursor.setPosition(pos, QTextCursor::KeepAnchor);
        cursor.insertText(selectedText);
        
        suggestionList->setVisible(false);
    });

    QDialogButtonBox *buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttonBox, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttonBox);

    // 显示对话框
    if (dialog.exec() == QDialog::Accepted) {
        QString newDescription = textEdit->toPlainText().trimmed();
        if (!newDescription.isEmpty()) {
            // 创建新步骤
            OperationStep newStep;
            newStep.sequence = newSequence;
            newStep.description = newDescription;
            newStep.rehearsed = false;
            newStep.completed = false;

            // 如果insertIndex超出范围，追加到末尾
            if (insertIndex < 0 || insertIndex > currentTicket->steps.size()) {
                insertIndex = currentTicket->steps.size();
            }

            // 插入新步骤
            currentTicket->steps.insert(insertIndex, newStep);

            // 重新编号所有步骤，确保序号连续（从1开始）
            for (int i = 0; i < currentTicket->steps.size(); i++) {
                currentTicket->steps[i].sequence = i + 1;
            }

            // 刷新表格显示（可能需要调整当前页）
            int newTotalPages = currentTicket->getTotalPages();
            if (currentPage > newTotalPages) {
                currentPage = newTotalPages;
            }
            updateStepsTable();

            // 保存到文件（只有在有操作任务时才保存，新建操作票时可以不保存）
            if (!currentTicket->operationTask.isEmpty()) {
                saveStepsToFile();
                int finalSequence = currentTicket->steps[insertIndex].sequence;
                QMessageBox::information(this, "添加成功", QString("操作项目已添加（序号：%1）并保存到文件！").arg(finalSequence));
            } else {
                int finalSequence = currentTicket->steps[insertIndex].sequence;
                QMessageBox::information(this, "添加成功", QString("操作项目已添加（序号：%1）").arg(finalSequence));
            }
        } else {
            QMessageBox::warning(this, "输入错误", "操作项目描述不能为空！");
        }
    }
}

void MainWindow::onAddStepMultiClicked()
{
    // 多行插入：允许一次性添加多行操作项目
    int selectedRow = stepsTable->currentRow();
    QList<OperationStep> pageSteps = currentTicket->getStepsForPage(currentPage);

    int insertIndex = -1;
    int newSequence = 1;

    if (selectedRow >= 0 && selectedRow < pageSteps.size()) {
        int selectedGlobalIndex = (currentPage - 1) * 14 + selectedRow;
        insertIndex = selectedGlobalIndex + 1;
        newSequence = pageSteps[selectedRow].sequence + 1;
    } else if (!pageSteps.isEmpty()) {
        insertIndex = (currentPage - 1) * 14 + pageSteps.size();
        newSequence = pageSteps.last().sequence + 1;
    } else {
        insertIndex = (currentPage - 1) * 14;
        if (currentTicket->steps.size() > 0 && insertIndex > 0) {
            newSequence = currentTicket->steps[insertIndex - 1].sequence + 1;
        } else {
            if (currentTicket->steps.size() > 0) {
                newSequence = currentTicket->steps.last().sequence + 1;
            } else {
                newSequence = 1;
            }
        }
    }

    // 创建多行添加对话框
    QDialog dialog(this);
    dialog.setWindowTitle("多行添加操作项目");
    dialog.setModal(true);
    dialog.resize(650, 400);

    QVBoxLayout *layout = new QVBoxLayout(&dialog);

    QString insertPositionText;
    if (selectedRow >= 0 && selectedRow < pageSteps.size()) {
        insertPositionText = QString("新步骤将插入到序号 %1 之后").arg(pageSteps[selectedRow].sequence);
    } else if (!pageSteps.isEmpty()) {
        insertPositionText = QString("新步骤将插入到序号 %1 之后").arg(pageSteps.last().sequence);
    } else {
        insertPositionText = "新步骤将插入到开头";
    }

    // 标题和插入位置说明
    QLabel *titleLabel = new QLabel(QString("【多行插入模式】\n%1").arg(insertPositionText));
    titleLabel->setFont(QFont("Microsoft YaHei", 10, QFont::Bold));
    titleLabel->setWordWrap(true);
    layout->addWidget(titleLabel);

    // 使用说明
    QLabel *instructionLabel = new QLabel("使用说明：");
    instructionLabel->setFont(QFont("Microsoft YaHei", 9, QFont::Bold));
    layout->addWidget(instructionLabel);

    QLabel *instructionText = new QLabel(
        "1. 在下方文本框中输入操作项目，<b>每行一个</b>\n"
        "2. 按 <b>Enter</b> 键换行，继续输入下一个操作项目\n"
        "3. 输入完成后点击<b>\"确定\"</b>按钮批量添加\n"
        "4. 空行会被自动忽略，不会添加到步骤中"
    );
    instructionText->setWordWrap(true);
    instructionText->setStyleSheet("color: #333333; background-color: #F0F0F0; padding: 8px; border-radius: 4px;");
    layout->addWidget(instructionText);

    // 示例
    QLabel *exampleLabel = new QLabel("示例：");
    exampleLabel->setFont(QFont("Microsoft YaHei", 9, QFont::Bold));
    layout->addWidget(exampleLabel);

    QLabel *exampleText = new QLabel(
        "检查 1 号主变油位正常\n"
        "检查 1 号主变套管无渗漏\n"
        "检查 1 号主变呼吸器硅胶颜色正常\n"
        "记录 1 号主变上层油温"
    );
    exampleText->setWordWrap(true);
    exampleText->setStyleSheet("color: #0066CC; background-color: #F9F9F9; padding: 8px; border-left: 3px solid #0066CC; font-family: 'Consolas', 'Courier New';");
    layout->addWidget(exampleText);

    // 输入标签
    QLabel *inputLabel = new QLabel("请输入多行操作项目（每行一个）：");
    inputLabel->setFont(QFont("Microsoft YaHei", 9, QFont::Bold));
    layout->addWidget(inputLabel);
    
    // Tab 自动完成提示
    QLabel *hintLabel = new QLabel("💡 提示：输入设备名称时，按 <b>Tab</b> 键可自动完成（例如：输入\"1 号\"按 Tab 键）");
    hintLabel->setWordWrap(true);
    hintLabel->setStyleSheet("color: #666666; font-size: 11px; padding: 4px;");
    layout->addWidget(hintLabel);

    QTextEdit *textEdit = new QTextEdit();
    textEdit->setPlaceholderText("请输入操作项目，每行一个...\n\n例如：\n检查 1 号主变油位正常\n检查 1 号主变套管无渗漏");
    textEdit->setMinimumHeight(150);
    layout->addWidget(textEdit);

    QDialogButtonBox *buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttonBox, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttonBox);

    // 显示对话框
    if (dialog.exec() == QDialog::Accepted) {
        QString multiText = textEdit->toPlainText().trimmed();
        if (!multiText.isEmpty()) {
            // 按行分割
            QStringList lines = multiText.split('\n', Qt::SkipEmptyParts);
            if (!lines.isEmpty()) {
                // 批量创建新步骤
                QList<OperationStep> newSteps;
                int seq = newSequence;
                for (const QString &line : lines) {
                    QString desc = line.trimmed();
                    if (!desc.isEmpty()) {
                        OperationStep newStep;
                        newStep.sequence = seq++;
                        newStep.description = desc;
                        newStep.rehearsed = false;
                        newStep.completed = false;
                        newSteps.append(newStep);
                    }
                }

                if (!newSteps.isEmpty()) {
                    // 如果 insertIndex 超出范围，追加到末尾
                    if (insertIndex < 0 || insertIndex > currentTicket->steps.size()) {
                        insertIndex = currentTicket->steps.size();
                    }

                    // 批量插入新步骤
                    for (int i = 0; i < newSteps.size(); i++) {
                        currentTicket->steps.insert(insertIndex + i, newSteps[i]);
                    }

                    // 重新编号所有步骤，确保序号连续（从 1 开始）
                    for (int i = 0; i < currentTicket->steps.size(); i++) {
                        currentTicket->steps[i].sequence = i + 1;
                    }

                    // 刷新表格显示
                    int newTotalPages = currentTicket->getTotalPages();
                    if (currentPage > newTotalPages) {
                        currentPage = newTotalPages;
                    }
                    updateStepsTable();

                    // 保存到文件
                    if (!currentTicket->operationTask.isEmpty()) {
                        saveStepsToFile();
                        QMessageBox::information(this, "添加成功", QString("已添加 %1 个操作项目并保存到文件！").arg(newSteps.size()));
                    } else {
                        QMessageBox::information(this, "添加成功", QString("已添加 %1 个操作项目！").arg(newSteps.size()));
                    }
                } else {
                    QMessageBox::warning(this, "输入错误", "没有有效的操作项目！");
                }
            }
        } else {
            QMessageBox::warning(this, "输入错误", "操作项目描述不能为空！");
        }
    }
}

void MainWindow::onReplaceStepClicked()
{
    // 检查是否有操作步骤
    if (currentTicket->steps.isEmpty()) {
        QMessageBox::information(this, "提示", "当前没有操作步骤，无法进行替换！");
        return;
    }
    
    // 获取全部步骤（不只是当前页）
    QList<OperationStep> allSteps = currentTicket->steps;
    if (allSteps.isEmpty()) {
        QMessageBox::information(this, "提示", "当前没有操作步骤，无法进行替换！");
        return;
    }
    
    // 创建对话框（非模态对话框，允许在主界面操作）
    ElaDialog *dialog = new ElaDialog(this);
    dialog->setWindowTitle("替换操作顺序");
    dialog->setModal(false);  // 设置为非模态对话框
    dialog->setAttribute(Qt::WA_DeleteOnClose);  // 关闭时自动删除
    dialog->resize(800, 650);  // 设置初始大小
    
    QVBoxLayout *mainLayout = new QVBoxLayout(dialog);
    mainLayout->setSpacing(10);
    mainLayout->setContentsMargins(20, 20, 20, 20);
    
    // 说明文字
    ElaText *infoLabel = new ElaText("请选择要替换顺序的操作步骤，然后输入新的顺序号：", dialog);
    infoLabel->setTextPixelSize(16);
    mainLayout->addWidget(infoLabel);
    
    // 创建表格显示全部步骤（使用ElaTableView风格）
    QTableWidget *stepListTable = new QTableWidget(dialog);
    stepListTable->setColumnCount(3);
    stepListTable->setHorizontalHeaderLabels(QStringList() << "选择" << "当前顺序" << "操作项目");
    stepListTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    stepListTable->setSelectionMode(QAbstractItemView::SingleSelection);
    stepListTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    stepListTable->setAlternatingRowColors(true);
    
    // 应用Ela主题样式
    QColor tableBaseColor = ElaThemeColor(eTheme->getThemeMode(), BasicBase);
    QColor tableTextColor = ElaThemeColor(eTheme->getThemeMode(), BasicText);
    QColor tableBorderColor = ElaThemeColor(eTheme->getThemeMode(), BasicBorder);
    QColor tableSelectedColor = ElaThemeColor(eTheme->getThemeMode(), BasicSelectedHover);
    QString tableStyle = QString(
        "QTableWidget { background-color: %1; color: %2; border: 1px solid %3; gridline-color: %3; } "
        "QTableWidget::item { padding: 5px; } "
        "QTableWidget::item:selected { background-color: %4; } "
        "QHeaderView::section { background-color: %1; color: %2; border: 1px solid %3; padding: 5px; } "
    ).arg(tableBaseColor.name())
     .arg(tableTextColor.name())
     .arg(tableBorderColor.name())
     .arg(tableSelectedColor.name());
    stepListTable->setStyleSheet(tableStyle);
    
    // 填充表格
    stepListTable->setRowCount(allSteps.size());
    QList<QCheckBox*> checkBoxes;
    for (int i = 0; i < allSteps.size(); i++) {
        const OperationStep &step = allSteps[i];
        
        // 复选框列
        QCheckBox *checkBox = new QCheckBox();
        checkBox->setChecked(false);
        stepListTable->setCellWidget(i, 0, checkBox);
        checkBoxes.append(checkBox);
        
        // 当前顺序列
        QTableWidgetItem *seqItem = new QTableWidgetItem(QString::number(step.sequence));
        seqItem->setTextAlignment(Qt::AlignCenter);
        stepListTable->setItem(i, 1, seqItem);
        
        // 操作项目列
        QTableWidgetItem *descItem = new QTableWidgetItem(step.description);
        stepListTable->setItem(i, 2, descItem);
    }
    
    // 调整列宽
    stepListTable->setColumnWidth(0, 60);
    stepListTable->setColumnWidth(1, 100);
    stepListTable->horizontalHeader()->setStretchLastSection(true);
    
    mainLayout->addWidget(stepListTable);
    
    // 新顺序输入区域
    QHBoxLayout *inputLayout = new QHBoxLayout();
    ElaText *newSeqLabel = new ElaText("新顺序号：", dialog);
    newSeqLabel->setTextPixelSize(12);
    inputLayout->addWidget(newSeqLabel);
    
    ElaLineEdit *newSeqEdit = new ElaLineEdit(dialog);  // 指定父对象，避免 ElaLineEdit 构造时闪现小窗口
    newSeqEdit->setPlaceholderText("输入新的顺序号（例如：1,2,3 或 1-3）");
    newSeqEdit->setMinimumWidth(200);
    inputLayout->addWidget(newSeqEdit);
    inputLayout->addStretch();
    
    mainLayout->addLayout(inputLayout);
    
    // 提示信息
    ElaText *hintLabel = new ElaText("提示：可以输入单个数字（如：5）或范围（如：1-3）或逗号分隔的多个数字（如：1,3,5）", dialog);
    hintLabel->setTextPixelSize(10);
    QColor hintColor = ElaThemeColor(eTheme->getThemeMode(), BasicText);
    hintColor.setAlpha(128);  // 半透明
    hintLabel->setStyleSheet(QString("color: %1;").arg(hintColor.name()));
    mainLayout->addWidget(hintLabel);
    
    // 按钮区域
    QHBoxLayout *buttonLayout = new QHBoxLayout();
    buttonLayout->addStretch();
    
    ElaPushButton *cancelBtn = new ElaPushButton("取消", dialog);
    cancelBtn->setFixedWidth(100);
    connect(cancelBtn, &ElaPushButton::clicked, dialog, &QDialog::close);
    buttonLayout->addWidget(cancelBtn);
    
    ElaPushButton *okBtn = new ElaPushButton("确定", dialog);
    okBtn->setFixedWidth(100);
    // 确定按钮的处理逻辑
    connect(okBtn, &ElaPushButton::clicked, [this, dialog, checkBoxes, newSeqEdit, allSteps]() {
        // 获取选中的行
        QList<int> selectedRows;
        for (int i = 0; i < checkBoxes.size(); i++) {
            if (checkBoxes[i]->isChecked()) {
                selectedRows.append(i);
            }
        }
        
        if (selectedRows.isEmpty()) {
            QMessageBox::warning(this, "提示", "请至少选择一个操作步骤！");
            return;
        }
        
        // 解析新顺序号
        QString newSeqText = newSeqEdit->text().trimmed();
        if (newSeqText.isEmpty()) {
            QMessageBox::warning(this, "提示", "请输入新的顺序号！");
            return;
        }
        
        QList<int> newSequences;
        // 支持多种格式：单个数字、范围（1-3）、逗号分隔（1,3,5）
        QStringList parts = newSeqText.split(',');
        for (const QString &part : parts) {
            QString trimmedPart = part.trimmed();
            if (trimmedPart.contains('-')) {
                // 范围格式：1-3
                QStringList rangeParts = trimmedPart.split('-');
                if (rangeParts.size() == 2) {
                    bool ok1, ok2;
                    int start = rangeParts[0].trimmed().toInt(&ok1);
                    int end = rangeParts[1].trimmed().toInt(&ok2);
                    if (ok1 && ok2 && start <= end) {
                        for (int i = start; i <= end; i++) {
                            newSequences.append(i);
                        }
                    }
                }
            } else {
                // 单个数字
                bool ok;
                int seq = trimmedPart.toInt(&ok);
                if (ok && seq > 0) {
                    newSequences.append(seq);
                }
            }
        }
        
        if (newSequences.size() != selectedRows.size()) {
            QMessageBox::warning(this, "提示", 
                QString("新顺序号的数量（%1）必须与选中的步骤数量（%2）相同！")
                .arg(newSequences.size()).arg(selectedRows.size()));
            return;
        }
        
        // 检查顺序号是否在有效范围内
        int maxSeq = currentTicket->steps.size();
        for (int seq : newSequences) {
            if (seq < 1 || seq > maxSeq) {
                QMessageBox::warning(this, "提示", 
                    QString("顺序号必须在 1 到 %1 之间！").arg(maxSeq));
                return;
            }
        }
        
        // 检查是否有重复的顺序号
        QSet<int> seqSet;
        for (int seq : newSequences) {
            if (seqSet.contains(seq)) {
                QMessageBox::warning(this, "提示", "新顺序号不能重复！");
                return;
            }
            seqSet.insert(seq);
        }
        
        // 执行替换：将选中的步骤移动到新顺序
        // 先保存要替换的步骤数据（selectedRows中的索引直接对应allSteps的索引）
        QList<OperationStep> stepsToMove;
        QList<int> globalIndices;
        for (int row : selectedRows) {
            if (row >= 0 && row < allSteps.size()) {
                stepsToMove.append(allSteps[row]);
                globalIndices.append(row);  // 直接使用row作为全局索引
            }
        }
        
        // 创建新顺序到步骤的映射
        QMap<int, OperationStep> newStepMap;
        for (int i = 0; i < newSequences.size(); i++) {
            newStepMap[newSequences[i] - 1] = stepsToMove[i];  // 顺序号从1开始，索引从0开始
        }
        
        // 创建临时列表，排除要移动的步骤
        QList<OperationStep> tempSteps;
        for (int i = 0; i < currentTicket->steps.size(); i++) {
            if (!globalIndices.contains(i)) {
                tempSteps.append(currentTicket->steps[i]);
            }
        }
        
        // 在新位置插入步骤
        QList<int> sortedNewSeqs = newSequences;
        std::sort(sortedNewSeqs.begin(), sortedNewSeqs.end());
        
        for (int seq : sortedNewSeqs) {
            int insertIndex = seq - 1;  // 转换为0-based索引
            if (insertIndex >= tempSteps.size()) {
                tempSteps.append(newStepMap[seq - 1]);
            } else {
                tempSteps.insert(insertIndex, newStepMap[seq - 1]);
            }
        }
        
        // 更新步骤列表
        currentTicket->steps = tempSteps;
        
        // 重新编号所有步骤
        for (int i = 0; i < currentTicket->steps.size(); i++) {
            currentTicket->steps[i].sequence = i + 1;
        }
        
        // 刷新表格显示
        updateStepsTable();
        
        // 保存到文件（如果有操作任务）
        if (!currentTicket->operationTask.isEmpty()) {
            saveStepsToFile();
        }
        
        QMessageBox::information(this, "成功", "操作步骤顺序已成功替换！");
        
        // 关闭对话框
        dialog->close();
    });
    buttonLayout->addWidget(okBtn);
    
    mainLayout->addLayout(buttonLayout);
    
    // 非模态显示对话框，不阻塞主界面
    dialog->show();
}

void MainWindow::onRestoreStepClicked(){
    if (deletedSteps.isEmpty()) {
        QMessageBox::information(this, "提示", "没有可恢复的操作步骤！");
        return;
    }
    int batchSize = 1;
    bool fromBatch = false;
    if (!deletedBatchSizes.isEmpty()) {
        batchSize = deletedBatchSizes.takeLast();
        fromBatch = true;
    }
    if (batchSize <= 0 || deletedSteps.size() < batchSize || deletedStepIndices.size() < batchSize) {
        if (fromBatch && batchSize > 0) deletedBatchSizes.append(batchSize);
        return;
    }
    QList<OperationStep> batchSteps;
    QList<int> batchIndices;
    for (int i = 0; i < batchSize; i++) {
        batchSteps.append(deletedSteps.takeLast());
        batchIndices.append(deletedStepIndices.takeLast());
    }
    // 按原位置升序插入，先插小索引再插大索引
    QList<QPair<int, OperationStep>> toInsert;
    for (int i = 0; i < batchSteps.size(); i++)
        toInsert.append(qMakePair(batchIndices[i], batchSteps[i]));
    std::sort(toInsert.begin(), toInsert.end(), [](const QPair<int, OperationStep> &a, const QPair<int, OperationStep> &b) { return a.first < b.first; });
    for (const auto &p : toInsert)
        currentTicket->steps.insert(p.first, p.second);
    for (int i = 0; i < currentTicket->steps.size(); i++)
        currentTicket->steps[i].sequence = i + 1;
    updateStepsTable();
    int firstIndex = toInsert.first().first;
    int restorePage = (firstIndex / 14) + 1;
    if (restorePage != currentPage) {
        currentPage = restorePage;
        updateStepsTable();
    }
    if (stepsTable && stepsTable->selectionModel()) {
        QItemSelection selection;
        for (const auto &p : toInsert) {
            int globalIdx = p.first;
            if ((globalIdx / 14) + 1 != currentPage)
                continue;
            int row = globalIdx % 14;
            QModelIndex left = stepsTable->model()->index(row, 0);
            QModelIndex right = stepsTable->model()->index(row, stepsTable->columnCount() - 1);
            selection.select(left, right);
        }
        stepsTable->selectionModel()->select(selection, QItemSelectionModel::Select | QItemSelectionModel::Rows);
        int restoreRow = firstIndex % 14;
        stepsTable->setCurrentCell(restoreRow, 1);
    }
    if (!currentTicket->operationTask.isEmpty()) {
        saveStepsToFile();
        QMessageBox::information(this, "恢复成功", batchSize > 1 ? QString("已恢复 %1 个操作项目并保存到文件！").arg(batchSize) : QStringLiteral("操作项目已恢复并保存到文件！"));
    } else {
        QMessageBox::information(this, "恢复成功", batchSize > 1 ? QString("已恢复 %1 个操作项目！").arg(batchSize) : QStringLiteral("操作项目已恢复！"));
    }
}


void MainWindow::onDeleteStepClicked()
{
    QList<OperationStep> pageSteps = currentTicket->getStepsForPage(currentPage);
    QSet<int> selectedRows;
    if (stepsTable->selectionModel()) {
        for (const QModelIndex &idx : stepsTable->selectionModel()->selectedIndexes()) {
            if (idx.column() >= 0)
                selectedRows.insert(idx.row());
        }
    }
    if (selectedRows.isEmpty()) {
        int currentRow = stepsTable->currentRow();
        if (currentRow >= 0 && currentRow < pageSteps.size())
            selectedRows.insert(currentRow);
    }
    QList<int> globalIndices;
    for (int row : selectedRows) {
        if (row < 0 || row >= pageSteps.size())
            continue;
        if (pageSteps[row].description.isEmpty())
            continue;
        int globalIndex = (currentPage - 1) * 14 + row;
        if (globalIndex < currentTicket->steps.size())
            globalIndices.append(globalIndex);
    }
    if (globalIndices.isEmpty()) {
        QMessageBox::warning(this, "提示", "请先选择要删除的操作步骤（可按住 Ctrl 多选），且选中的行须有操作内容！");
        return;
    }
    std::sort(globalIndices.begin(), globalIndices.end(), std::greater<int>());
    QString confirmMsg = globalIndices.size() > 1
        ? QString("确定要删除选中的 %1 个操作项目吗？").arg(globalIndices.size())
        : QString("确定要删除序号 %1 的操作项目吗？\n\n%2")
            .arg(currentTicket->steps[globalIndices.first()].sequence)
            .arg(currentTicket->steps[globalIndices.first()].description);
    int ret = QMessageBox::question(this, "确认删除", confirmMsg, QMessageBox::Yes | QMessageBox::No);
    if (ret != QMessageBox::Yes)
        return;
    for (int globalIndex : globalIndices) {
        deletedSteps.append(currentTicket->steps[globalIndex]);
        deletedStepIndices.append(globalIndex);
        currentTicket->steps.removeAt(globalIndex);
    }
    deletedBatchSizes.append(globalIndices.size());
    for (int i = 0; i < currentTicket->steps.size(); i++)
        currentTicket->steps[i].sequence = i + 1;
    updateStepsTable();
    if (!currentTicket->operationTask.isEmpty()) {
        saveStepsToFile();
        QMessageBox::information(this, "删除成功", globalIndices.size() > 1 ? QString("已删除 %1 个操作项目并保存到文件！").arg(globalIndices.size()) : QStringLiteral("操作项目已删除并保存到文件！"));
    } else {
        QMessageBox::information(this, "删除成功", globalIndices.size() > 1 ? QString("已删除 %1 个操作项目！").arg(globalIndices.size()) : QStringLiteral("操作项目已删除！"));
    }
}

void MainWindow::onPrevPageClicked()
{
    if (currentPage > 1) {
        currentPage--;
        updateStepsTable();
    }
}

void MainWindow::onNextPageClicked()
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
            // 选中第一行，准备编辑
            if (stepsTable) {
                stepsTable->selectRow(0);
                stepsTable->setCurrentCell(0, 1);
            }
            return;
        }
    }
    
    // 常规翻页逻辑
    int totalPages = currentTicket->getTotalPages();
    if (totalPages == 0) {
        totalPages = 1;
    }
    if (currentPage < totalPages) {
        currentPage++;
        updateStepsTable();
    }
}
