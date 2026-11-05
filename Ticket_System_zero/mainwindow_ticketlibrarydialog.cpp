/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
/**
 * @file mainwindow_ticketlibrarydialog.cpp
 * @brief 票库浏览窗口（历史票 / 典型票）
 *
 * 设计要点：
 * - 一个列表窗口取代原来"弹窗套弹窗"的逐级选择；
 * - 历史票按"值"分目录（票库/历史票/<值>/*.xlsx），典型票平铺（票库/典型票/*.xlsx）；
 * - 列表显示"收藏 / 操作任务 / 值 / 保存时间"，支持按操作任务搜索、收藏置顶；
 * - 支持导入、删除（可多选）、重命名、打开所在文件夹、导出到桌面、收藏；
 * - 典型票导入时清空编号并套用默认时间（当作新建一张票）；
 * - 收藏状态保存在 票库/.ticket_library.json（只记录相对路径）。
 */

#include "mainwindow.h"
#include "logger/logger.h"

#include <QDialog>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTableWidget>
#include <QHeaderView>
#include <QAbstractItemView>
#include <QLineEdit>
#include <QItemSelectionModel>
#include <QFileInfo>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QInputDialog>
#include <QDesktopServices>
#include <QStandardPaths>
#include <QUrl>
#include <QApplication>
#include <QRegExp>
#include <QSet>
#include <algorithm>

#include "ElaPushButton.h"
#include "ElaLineEdit.h"
#include "ElaComboBox.h"
#include "ElaText.h"

#ifdef QXLSX_LIBRARY
#include "xlsxdocument.h"
#endif

namespace {

/** 票库中的一条记录 */
struct LibraryEntry {
    QString filePath;     //!< 绝对路径
    QString category;     //!< "历史票" 或 "典型票"
    QString value;        //!< 历史票所属的"值"，典型票为空
    QString taskName;     //!< 操作任务（优先取 Excel C8，取不到时用文件名）
    QDateTime savedAt;    //!< 保存时间（文件名时间戳优先，否则用文件修改时间）
    bool favorite = false;
};

/** 收藏索引文件名（放在票库根目录，不参与票的扫描） */
const char *kFavoriteFileName = ".ticket_library.json";

QString favoriteIndexPath(const QString &root)
{
    return QDir(root).filePath(QString::fromUtf8(kFavoriteFileName));
}

QSet<QString> loadFavorites(const QString &root)
{
    QSet<QString> favorites;
    QFile file(favoriteIndexPath(root));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return favorites;
    }
    const QJsonArray array = QJsonDocument::fromJson(file.readAll()).object().value("favorites").toArray();
    for (const QJsonValue &value : array) {
        favorites.insert(value.toString());
    }
    return favorites;
}

void saveFavorites(const QString &root, const QSet<QString> &favorites)
{
    QJsonArray array;
    QStringList sorted = favorites.values();
    sorted.sort();
    for (const QString &path : sorted) {
        array.append(path);
    }
    QJsonObject object;
    object["favorites"] = array;

    QFile file(favoriteIndexPath(root));
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(QJsonDocument(object).toJson(QJsonDocument::Indented));
    }
}

/** 从文件名末尾的 _yyyyMMdd_HHmmss 解析保存时间，解析不到时退回文件修改时间 */
QDateTime savedTimeOf(const QFileInfo &info)
{
    QRegExp rx("_(\\d{8}_\\d{6})\\.xlsx$", Qt::CaseInsensitive);
    if (rx.indexIn(info.fileName()) >= 0) {
        const QDateTime parsed = QDateTime::fromString(rx.cap(1), "yyyyMMdd_HHmmss");
        if (parsed.isValid()) {
            return parsed;
        }
    }
    return info.lastModified();
}

/** 读取 Excel 里的操作任务（C8）；失败返回空 */
QString taskNameOf(const QString &xlsxPath)
{
#ifdef QXLSX_LIBRARY
    QXlsx::Document document(xlsxPath);
    if (!document.load()) {
        return QString();
    }
    const QStringList sheets = document.sheetNames();
    if (sheets.isEmpty()) {
        return QString();
    }
    document.selectSheet(sheets.first());
    return document.read(QStringLiteral("C8")).toString().trimmed();
#else
    Q_UNUSED(xlsxPath);
    return QString();
#endif
}

/** 生成一条记录（读任务名、解析时间、判断收藏） */
LibraryEntry makeEntry(const QString &root, const QString &filePath, const QString &category,
                       const QString &value, const QSet<QString> &favorites)
{
    LibraryEntry entry;
    entry.filePath = filePath;
    entry.category = category;
    entry.value = value;

    const QFileInfo info(filePath);
    entry.savedAt = savedTimeOf(info);

    entry.taskName = taskNameOf(filePath);
    if (entry.taskName.isEmpty()) {
        entry.taskName = info.completeBaseName();
    }
    entry.favorite = favorites.contains(QDir(root).relativeFilePath(filePath));
    return entry;
}

/** 扫描历史票：票库/历史票/<值>/*.xlsx */
void scanHistory(const QString &root, QList<LibraryEntry> *entries, const QSet<QString> &favorites)
{
    QDir historyDir(QDir(root).filePath(QString::fromUtf8("历史票")));
    if (!historyDir.exists()) {
        return;
    }
    const QStringList values = historyDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &value : values) {
        QDir valueDir(historyDir.filePath(value));
        const QFileInfoList files = valueDir.entryInfoList(QStringList() << "*.xlsx", QDir::Files, QDir::Time);
        for (const QFileInfo &info : files) {
            entries->append(makeEntry(root, info.absoluteFilePath(), QString::fromUtf8("历史票"), value, favorites));
        }
    }
}

/** 扫描典型票：票库/典型票/*.xlsx */
void scanStandard(const QString &root, QList<LibraryEntry> *entries, const QSet<QString> &favorites)
{
    QDir standardDir(QDir(root).filePath(QString::fromUtf8("典型票")));
    if (!standardDir.exists()) {
        return;
    }
    const QFileInfoList files = standardDir.entryInfoList(QStringList() << "*.xlsx", QDir::Files, QDir::Time);
    for (const QFileInfo &info : files) {
        entries->append(makeEntry(root, info.absoluteFilePath(), QString::fromUtf8("典型票"), QString(), favorites));
    }
}

} // namespace

void MainWindow::showTicketLibraryDialog(const QString &initialCategory)
{
    const QString root = getTicketLibraryPath();
    if (!QDir(root).exists()) {
        QMessageBox::warning(this, QString::fromUtf8("票库不存在"),
                             QString::fromUtf8("票库目录不存在：\n%1").arg(root));
        return;
    }

    // 单实例：已经打开就置前
    if (QDialog *existing = findChild<QDialog *>("ticketLibraryDialog")) {
        existing->show();
        existing->raise();
        existing->activateWindow();
        return;
    }

    QDialog *dialog = new QDialog(this);
    dialog->setObjectName("ticketLibraryDialog");
    dialog->setWindowTitle(QString::fromUtf8("票库"));
    dialog->setMinimumSize(860, 560);

    QVBoxLayout *layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(8);

    QTabWidget *tabs = new QTabWidget(dialog);
    tabs->addTab(new QWidget(dialog), QString::fromUtf8("历史票"));
    tabs->addTab(new QWidget(dialog), QString::fromUtf8("典型票"));
    layout->addWidget(tabs);

    // ---- 过滤行：值（仅历史票）+ 搜索 ----
    QHBoxLayout *filterLayout = new QHBoxLayout();
    ElaText *valueLabel = new ElaText(QString::fromUtf8("值:"));
    valueLabel->setTextPixelSize(12);
    filterLayout->addWidget(valueLabel);

    ElaComboBox *valueCombo = new ElaComboBox(dialog);
    valueCombo->setMinimumWidth(140);
    valueCombo->addItem(QString::fromUtf8("全部值"));
    filterLayout->addWidget(valueCombo);

    ElaText *searchLabel = new ElaText(QString::fromUtf8("搜索:"));
    searchLabel->setTextPixelSize(12);
    filterLayout->addSpacing(12);
    filterLayout->addWidget(searchLabel);

    ElaLineEdit *searchEdit = new ElaLineEdit(dialog);
    searchEdit->setPlaceholderText(QString::fromUtf8("按操作任务搜索…"));
    searchEdit->setMinimumWidth(240);
    filterLayout->addWidget(searchEdit, 1);
    layout->addLayout(filterLayout);

    // ---- 列表 ----
    QTableWidget *table = new QTableWidget(dialog);
    table->setColumnCount(4);
    table->setHorizontalHeaderLabels(QStringList()
                                     << QString::fromUtf8("收藏")
                                     << QString::fromUtf8("操作任务")
                                     << QString::fromUtf8("值")
                                     << QString::fromUtf8("保存时间"));
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    table->setColumnWidth(0, 56);
    table->setColumnWidth(2, 110);
    table->setColumnWidth(3, 150);
    layout->addWidget(table, 1);

    ElaText *countLabel = new ElaText(QString::fromUtf8("共 0 张票"));
    countLabel->setTextPixelSize(11);
    layout->addWidget(countLabel);

    // ---- 操作按钮 ----
    QHBoxLayout *buttonLayout = new QHBoxLayout();
    ElaPushButton *importBtn = new ElaPushButton(QString::fromUtf8("导入所选"), dialog);
    ElaPushButton *favoriteBtn = new ElaPushButton(QString::fromUtf8("收藏/取消"), dialog);
    ElaPushButton *renameBtn = new ElaPushButton(QString::fromUtf8("重命名"), dialog);
    ElaPushButton *deleteBtn = new ElaPushButton(QString::fromUtf8("删除"), dialog);
    ElaPushButton *openFolderBtn = new ElaPushButton(QString::fromUtf8("打开文件夹"), dialog);
    ElaPushButton *exportBtn = new ElaPushButton(QString::fromUtf8("导出到桌面"), dialog);
    ElaPushButton *closeBtn = new ElaPushButton(QString::fromUtf8("关闭"), dialog);
    for (ElaPushButton *button : { importBtn, favoriteBtn, renameBtn, deleteBtn,
                                   openFolderBtn, exportBtn, closeBtn }) {
        button->setFixedHeight(32);
    }
    buttonLayout->addWidget(importBtn);
    buttonLayout->addWidget(favoriteBtn);
    buttonLayout->addWidget(renameBtn);
    buttonLayout->addWidget(deleteBtn);
    buttonLayout->addWidget(openFolderBtn);
    buttonLayout->addWidget(exportBtn);
    buttonLayout->addStretch();
    buttonLayout->addWidget(closeBtn);
    layout->addLayout(buttonLayout);

    // ---- 状态 ----
    QSet<QString> favorites = loadFavorites(root);
    QList<LibraryEntry> entries;      // 当前范围内（按 tab）的全部记录

    auto currentEntry = [&]() -> const LibraryEntry * {
        const int row = table->currentRow();
        if (row < 0 || row >= entries.size()) {
            return nullptr;
        }
        return &entries.at(row);
    };

    // 重新扫描 + 过滤 + 排序 + 填表
    auto refresh = [&]() {
        const bool historyTab = (tabs->currentIndex() == 0);
        valueCombo->setEnabled(historyTab);

        entries.clear();
        QApplication::setOverrideCursor(Qt::WaitCursor);
        if (historyTab) {
            scanHistory(root, &entries, favorites);
        } else {
            scanStandard(root, &entries, favorites);
        }
        QApplication::restoreOverrideCursor();

        // 值过滤（历史票）
        if (historyTab && valueCombo->currentIndex() > 0) {
            const QString value = valueCombo->currentText();
            QList<LibraryEntry> filtered;
            for (const LibraryEntry &entry : entries) {
                if (entry.value == value) {
                    filtered.append(entry);
                }
            }
            entries = filtered;
        }

        // 关键字过滤
        const QString keyword = searchEdit->text().trimmed();
        if (!keyword.isEmpty()) {
            QList<LibraryEntry> filtered;
            for (const LibraryEntry &entry : entries) {
                if (entry.taskName.contains(keyword, Qt::CaseInsensitive)) {
                    filtered.append(entry);
                }
            }
            entries = filtered;
        }

        // 收藏置顶，其次按保存时间倒序
        std::sort(entries.begin(), entries.end(), [](const LibraryEntry &a, const LibraryEntry &b) {
            if (a.favorite != b.favorite) {
                return a.favorite;
            }
            return a.savedAt > b.savedAt;
        });

        table->setRowCount(entries.size());
        for (int row = 0; row < entries.size(); ++row) {
            const LibraryEntry &entry = entries.at(row);
            QTableWidgetItem *favoriteItem = new QTableWidgetItem(entry.favorite ? QString::fromUtf8("★")
                                                                                : QString::fromUtf8("☆"));
            favoriteItem->setTextAlignment(Qt::AlignCenter);
            favoriteItem->setToolTip(QString::fromUtf8("点击“收藏/取消”可置顶"));
            favoriteItem->setFlags(favoriteItem->flags() & ~Qt::ItemIsEditable);

            QTableWidgetItem *taskItem = new QTableWidgetItem(entry.taskName);
            taskItem->setToolTip(entry.filePath);
            taskItem->setFlags(taskItem->flags() & ~Qt::ItemIsEditable);

            QTableWidgetItem *valueItem = new QTableWidgetItem(entry.value);
            valueItem->setTextAlignment(Qt::AlignCenter);
            valueItem->setFlags(valueItem->flags() & ~Qt::ItemIsEditable);

            QTableWidgetItem *timeItem = new QTableWidgetItem(
                entry.savedAt.isValid() ? entry.savedAt.toString("yyyy-MM-dd HH:mm") : QString());
            timeItem->setTextAlignment(Qt::AlignCenter);
            timeItem->setFlags(timeItem->flags() & ~Qt::ItemIsEditable);

            table->setItem(row, 0, favoriteItem);
            table->setItem(row, 1, taskItem);
            table->setItem(row, 2, valueItem);
            table->setItem(row, 3, timeItem);
        }

        countLabel->setText(QString::fromUtf8("共 %1 张票").arg(entries.size()));
    };

    // 历史票的"值"下拉：从目录读取
    {
        QDir historyDir(QDir(root).filePath(QString::fromUtf8("历史票")));
        const QStringList values = historyDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
        for (const QString &value : values) {
            valueCombo->addItem(value);
        }
    }

    // 重新加载（文件被删除/重命名后调用，值下拉也一并刷新）
    auto reloadAll = [&]() {
        favorites = loadFavorites(root);
        QDir historyDir(QDir(root).filePath(QString::fromUtf8("历史票")));
        const QStringList values = historyDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
        const QString currentValue = valueCombo->currentText();
        valueCombo->blockSignals(true);
        valueCombo->clear();
        valueCombo->addItem(QString::fromUtf8("全部值"));
        valueCombo->addItems(values);
        const int index = valueCombo->findText(currentValue);
        valueCombo->setCurrentIndex(index >= 0 ? index : 0);
        valueCombo->blockSignals(false);
        refresh();
    };

    auto importCurrent = [&]() {
        const LibraryEntry *entry = currentEntry();
        if (!entry) {
            QMessageBox::information(dialog, QString::fromUtf8("提示"), QString::fromUtf8("请先选择一张票。"));
            return;
        }
        const QString path = entry->filePath;
        const bool asTemplate = (entry->category == QString::fromUtf8("典型票"));
        dialog->close();
        importTicketFromFile(path, false, asTemplate);
    };

    connect(importBtn, &ElaPushButton::clicked, dialog, importCurrent);
    connect(table, &QTableWidget::cellDoubleClicked, dialog, [importCurrent](int, int) { importCurrent(); });

    connect(favoriteBtn, &ElaPushButton::clicked, dialog, [&]() {
        const LibraryEntry *entry = currentEntry();
        if (!entry) {
            return;
        }
        const QString relative = QDir(root).relativeFilePath(entry->filePath);
        if (favorites.contains(relative)) {
            favorites.remove(relative);
        } else {
            favorites.insert(relative);
        }
        saveFavorites(root, favorites);
        refresh();
    });

    connect(renameBtn, &ElaPushButton::clicked, dialog, [&]() {
        const LibraryEntry *entry = currentEntry();
        if (!entry) {
            return;
        }
        const QFileInfo info(entry->filePath);
        bool ok = false;
        const QString newName = QInputDialog::getText(
            dialog, QString::fromUtf8("重命名"),
            QString::fromUtf8("新的文件名（不含扩展名）："),
            QLineEdit::Normal, info.completeBaseName(), &ok).trimmed();
        if (!ok || newName.isEmpty() || newName == info.completeBaseName()) {
            return;
        }

        const QString newPath = info.absolutePath() + "/" + newName + ".xlsx";
        if (QFile::exists(newPath)) {
            QMessageBox::warning(dialog, QString::fromUtf8("重命名失败"),
                                 QString::fromUtf8("已存在同名文件：\n%1").arg(newPath));
            return;
        }
        if (!QFile::rename(entry->filePath, newPath)) {
            QMessageBox::warning(dialog, QString::fromUtf8("重命名失败"),
                                 QString::fromUtf8("无法重命名文件，请检查文件是否被占用。"));
            return;
        }

        // 收藏索引里同步更新路径
        const QString oldRelative = QDir(root).relativeFilePath(entry->filePath);
        if (favorites.remove(oldRelative)) {
            favorites.insert(QDir(root).relativeFilePath(newPath));
            saveFavorites(root, favorites);
        }
        refresh();
    });

    connect(deleteBtn, &ElaPushButton::clicked, dialog, [&]() {
        QList<int> rows;
        for (const QModelIndex &index : table->selectionModel()->selectedRows()) {
            rows.append(index.row());
        }
        if (rows.isEmpty()) {
            return;
        }
        const QString message = rows.size() > 1
            ? QString::fromUtf8("确定要删除选中的 %1 张票吗？\n文件会被直接删除，无法恢复。").arg(rows.size())
            : QString::fromUtf8("确定要删除这张票吗？\n%1\n文件会被直接删除，无法恢复。").arg(entries.at(rows.first()).filePath);
        if (QMessageBox::question(dialog, QString::fromUtf8("确认删除"), message,
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
            return;
        }

        int failed = 0;
        for (int row : rows) {
            if (row < 0 || row >= entries.size()) {
                continue;
            }
            const QString path = entries.at(row).filePath;
            const QString relative = QDir(root).relativeFilePath(path);
            if (QFile::remove(path)) {
                favorites.remove(relative);
            } else {
                ++failed;
            }
        }
        saveFavorites(root, favorites);
        if (failed > 0) {
            QMessageBox::warning(dialog, QString::fromUtf8("部分删除失败"),
                                 QString::fromUtf8("有 %1 个文件无法删除（可能被 Excel/WPS 占用）。").arg(failed));
        }
        reloadAll();
    });

    connect(openFolderBtn, &ElaPushButton::clicked, dialog, [&]() {
        const LibraryEntry *entry = currentEntry();
        if (!entry) {
            return;
        }
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(entry->filePath).absolutePath()));
    });

    connect(exportBtn, &ElaPushButton::clicked, dialog, [&]() {
        const LibraryEntry *entry = currentEntry();
        if (!entry) {
            return;
        }
        QString desktop = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
        if (desktop.isEmpty()) {
            desktop = QDir::homePath();
        }
        const QString target = QDir(desktop).filePath(QFileInfo(entry->filePath).fileName());
        if (QFile::exists(target)) {
            if (QMessageBox::question(dialog, QString::fromUtf8("文件已存在"),
                                      QString::fromUtf8("桌面已有同名文件，是否覆盖？"),
                                      QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) {
                return;
            }
            QFile::remove(target);
        }
        if (QFile::copy(entry->filePath, target)) {
            QMessageBox::information(dialog, QString::fromUtf8("导出成功"),
                                     QString::fromUtf8("已导出到：\n%1").arg(target));
        } else {
            QMessageBox::warning(dialog, QString::fromUtf8("导出失败"),
                                 QString::fromUtf8("无法复制文件，请检查桌面路径权限。"));
        }
    });

    connect(closeBtn, &ElaPushButton::clicked, dialog, &QDialog::close);
    connect(searchEdit, &QLineEdit::textChanged, dialog, [&refresh](const QString &) { refresh(); });
    connect(valueCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            dialog, [&refresh](int) { refresh(); });
    connect(tabs, &QTabWidget::currentChanged, dialog, [&refresh](int) { refresh(); });

    tabs->setCurrentIndex(initialCategory == QString::fromUtf8("典型票") ? 1 : 0);
    refresh();
    // 用 exec() 保持模态：对话框内的按钮回调引用了本函数的局部变量，
    // 只有阻塞在这里才能保证这些引用在对话框打开期间一直有效。
    dialog->exec();
    dialog->deleteLater();
}
