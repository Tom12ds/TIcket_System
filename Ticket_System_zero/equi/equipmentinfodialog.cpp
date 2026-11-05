/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
/**
 * @file equipmentinfodialog.cpp
 * @brief 设备信息编辑对话框实现文件
 */

#include "equi/equipmentinfodialog.h"

#include "ElaTheme.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QSpinBox>
#include <QPushButton>
#include <QScrollArea>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QFileDialog>
#include <QDesktopServices>
#include <QUrl>
#include <QRegExp>
#include <QFileInfo>
#include <QPixmap>
#include <QColorDialog>
#include <QApplication>
#include <QDir>
#include <QMouseEvent>
#include <QEvent>

// 缩略图点击事件过滤器类
class ThumbnailClickFilter : public QObject
{
public:
    explicit ThumbnailClickFilter(QObject *parent = nullptr) : QObject(parent) {}

protected:
    bool eventFilter(QObject *obj, QEvent *event) override
    {
        if (event->type() == QEvent::MouseButtonPress) {
            QMouseEvent *mouseEvent = static_cast<QMouseEvent*>(event);
            if (mouseEvent->button() == Qt::LeftButton) {
                QLabel *label = qobject_cast<QLabel*>(obj);
                if (label) {
                    QString path = label->property("imagePath").toString();
                    if (!path.isEmpty() && QFile::exists(path)) {
                        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
                    }
                }
            }
            return true;
        }
        return QObject::eventFilter(obj, event);
    }
};

EquipmentInfoDialog::EquipmentInfoDialog(const QString &name, const QString &info,
                                       const QStringList &images, const QColor &color,
                                       const QSize &size, QWidget *parent)
    : QDialog(parent)
    , m_theme(ElaTheme::getInstance())
{
    setupUI(name, info, images, color, size);
}

EquipmentInfoDialog::~EquipmentInfoDialog()
{
}

void EquipmentInfoDialog::setupUI(const QString &name, const QString &info,
                                  const QStringList &images, const QColor &color,
                                  const QSize &size)
{
    setWindowTitle(QString::fromUtf8("设备信息"));
    setMinimumSize(520, 620);
    resize(520, 680);

    // 设置对话框主题背景色
    QColor windowBaseColor = ElaThemeColor(m_theme->getThemeMode(), WindowBase);
    QColor textColor = ElaThemeColor(m_theme->getThemeMode(), BasicText);
    QString dialogStyle = QString(
        "QDialog { background-color: %1; color: %2; }"
        "QLabel { color: %2; }"
        "QLineEdit { background-color: %1; color: %2; border: 1px solid #aaa; }"
        "QPlainTextEdit { background-color: %1; color: %2; border: 1px solid #aaa; }"
        "QSpinBox { background-color: %1; color: %2; border: 1px solid #aaa; }"
        "QScrollArea { background-color: %1; border: 1px solid #aaa; }"
        "QWidget { background-color: %1; color: %2; }"
    ).arg(windowBaseColor.name()).arg(textColor.name());
    setStyleSheet(dialogStyle);

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setSpacing(10);
    layout->setContentsMargins(20, 20, 20, 20);

    // 设备名称
    QHBoxLayout *nameLayout = new QHBoxLayout();
    QLabel *nameLbl = new QLabel(QString::fromUtf8("设备名称:"), this);
    nameLbl->setFixedWidth(70);
    m_nameEdit = new QLineEdit(name, this);
    m_nameEdit->setPlaceholderText(QString::fromUtf8("请输入设备名称"));
    nameLayout->addWidget(nameLbl);
    nameLayout->addWidget(m_nameEdit);
    layout->addLayout(nameLayout);

    // 设备描述
    QLabel *infoLbl = new QLabel(QString::fromUtf8("设备描述:"), this);
    layout->addWidget(infoLbl);
    m_infoEdit = new QPlainTextEdit(info, this);
    m_infoEdit->setPlaceholderText(QString::fromUtf8("请输入设备描述信息（型号、参数等）"));
    m_infoEdit->setMaximumHeight(120);
    layout->addWidget(m_infoEdit);

    // 设备尺寸
    QHBoxLayout *sizeLayout = new QHBoxLayout();
    QLabel *widthLbl = new QLabel(QString::fromUtf8("宽度:"), this);
    m_widthSpin = new QSpinBox(this);
    m_widthSpin->setRange(30, 500);
    m_widthSpin->setValue(size.width());
    QLabel *heightLbl = new QLabel(QString::fromUtf8("高度:"), this);
    m_heightSpin = new QSpinBox(this);
    m_heightSpin->setRange(30, 500);
    m_heightSpin->setValue(size.height());
    sizeLayout->addWidget(widthLbl);
    sizeLayout->addWidget(m_widthSpin);
    sizeLayout->addSpacing(20);
    sizeLayout->addWidget(heightLbl);
    sizeLayout->addWidget(m_heightSpin);
    sizeLayout->addStretch();
    layout->addLayout(sizeLayout);

    // 设备颜色
    QHBoxLayout *colorLayout = new QHBoxLayout();
    QLabel *colorLbl = new QLabel(QString::fromUtf8("方块颜色:"), this);
    colorLayout->addWidget(colorLbl);

    m_colorBtn = new QPushButton(this);
    m_colorBtn->setFixedSize(60, 28);
    m_selectedColor = color;
    QString colorStyle = QString("background-color: %1; border: 1px solid #aaa; border-radius: 4px;")
        .arg(color.name());
    m_colorBtn->setStyleSheet(colorStyle);
    m_colorBtn->setText(color.name());

    connect(m_colorBtn, &QPushButton::clicked, [this]() {
        QColor newColor = QColorDialog::getColor(m_selectedColor, this, QString::fromUtf8("选择设备颜色"));
        if (newColor.isValid()) {
            m_selectedColor = newColor;
            m_colorBtn->setStyleSheet(QString("background-color: %1; border: 1px solid #aaa; border-radius: 4px;")
                .arg(newColor.name()));
            m_colorBtn->setText(newColor.name());
        }
    });

    colorLayout->addWidget(m_colorBtn);
    colorLayout->addStretch();
    layout->addLayout(colorLayout);

    // 设备图片
    QLabel *imageLbl = new QLabel(QString::fromUtf8("设备图片:"), this);
    layout->addWidget(imageLbl);

    QHBoxLayout *imgBtnLayout = new QHBoxLayout();
    QPushButton *selectImgBtn = new QPushButton(QString::fromUtf8("添加图片"), this);
    QPushButton *viewImgBtn = new QPushButton(QString::fromUtf8("查看图片"), this);
    QPushButton *deleteImgBtn = new QPushButton(QString::fromUtf8("清空图片"), this);
    imgBtnLayout->addWidget(selectImgBtn);
    imgBtnLayout->addWidget(viewImgBtn);
    imgBtnLayout->addWidget(deleteImgBtn);
    imgBtnLayout->addStretch();
    layout->addLayout(imgBtnLayout);

    m_currentImagePaths = images;

    m_imageCountLabel = new QLabel(this);
    m_imageCountLabel->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_imageCountLabel);

    // 图片预览区域
    QScrollArea *imageScrollArea = new QScrollArea(this);
    imageScrollArea->setWidgetResizable(true);
    imageScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    imageScrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    imageScrollArea->setMinimumHeight(150);
    QColor scrollBgColor = ElaThemeColor(m_theme->getThemeMode(), WindowBase);
    imageScrollArea->setStyleSheet(QString("QScrollArea { border: 1px dashed #aaa; background-color: %1; border-radius: 4px; }").arg(scrollBgColor.name()));

    m_imageContainer = new QWidget(imageScrollArea);
    m_imageContainerLayout = new QVBoxLayout(m_imageContainer);
    m_imageContainerLayout->setSpacing(10);
    m_imageContainerLayout->setContentsMargins(10, 10, 10, 10);

    imageScrollArea->setWidget(m_imageContainer);
    layout->addWidget(imageScrollArea);

    // 连接图片按钮信号
    ThumbnailClickFilter *thumbFilter = new ThumbnailClickFilter(this);

    connect(selectImgBtn, &QPushButton::clicked, [this, thumbFilter]() {
        QStringList paths = QFileDialog::getOpenFileNames(this,
            QString::fromUtf8("选择设备图片（可多选）"), QString(),
            QString::fromUtf8("图片文件 (*.png *.jpg *.jpeg *.bmp *.gif)"));
        if (paths.isEmpty()) return;

        QString appDir = QApplication::applicationDirPath();
        QString imgDir = QDir(appDir).filePath("equipment_images");
        QDir().mkpath(imgDir);

        QString safeName = m_nameEdit->text().trimmed();
        safeName.replace(QRegExp("[\\\\/:*?\"<>|\\s]"), "_");
        if (safeName.isEmpty()) safeName = "device";

        for (int i = 0; i < paths.size(); i++) {
            QString path = paths[i];
            QFileInfo fi(path);
            QString destName = safeName + "_" + QString::number(m_currentImagePaths.size() + i + 1) + "_" + fi.fileName();
            QString destPath = QDir(imgDir).filePath(destName);

            if (QFile::exists(destPath)) QFile::remove(destPath);
            if (QFile::copy(path, destPath)) {
                m_currentImagePaths.append(destPath);
            }
        }
        updateImagePreview();
    });

    connect(viewImgBtn, &QPushButton::clicked, [this]() {
        if (m_currentImagePaths.isEmpty()) {
            QMessageBox::information(this, QString::fromUtf8("提示"), 
                QString::fromUtf8("没有图片可查看"));
            return;
        }
        
        for (const QString &path : m_currentImagePaths) {
            if (QFile::exists(path)) {
                QDesktopServices::openUrl(QUrl::fromLocalFile(path));
            }
        }
    });

    connect(deleteImgBtn, &QPushButton::clicked, [this]() {
        m_currentImagePaths.clear();
        updateImagePreview();
    });

    layout->addStretch();

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);

    updateImagePreview();
}

void EquipmentInfoDialog::updateImagePreview()
{
    // 清除旧的缩略图
    QLayoutItem *item;
    while ((item = m_imageContainerLayout->takeAt(0)) != nullptr) {
        delete item->widget();
        delete item;
    }

    if (m_currentImagePaths.isEmpty()) {
        QLabel *noImageLabel = new QLabel(QString::fromUtf8("暂无图片"), m_imageContainer);
        noImageLabel->setAlignment(Qt::AlignCenter);
        QString noImgColor = (m_theme->getThemeMode() == ElaThemeType::Dark) ? "#AAAAAA" : "#999999";
        noImageLabel->setStyleSheet(QString("color: %1;").arg(noImgColor));
        m_imageContainerLayout->addWidget(noImageLabel);
    } else {
        const int thumbWidth = 180;
        const int thumbHeight = 120;

        ThumbnailClickFilter *thumbFilter = new ThumbnailClickFilter(this);

        for (int i = 0; i < m_currentImagePaths.size(); i++) {
            const QString &path = m_currentImagePaths[i];

            QWidget *thumbWidget = new QWidget(m_imageContainer);
            thumbWidget->setFixedSize(thumbWidth + 10, thumbHeight + 25);
            QVBoxLayout *thumbLayout = new QVBoxLayout(thumbWidget);
            thumbLayout->setContentsMargins(5, 5, 5, 5);
            thumbLayout->setSpacing(5);

            QLabel *thumbLabel = new QLabel(thumbWidget);
            thumbLabel->setFixedSize(thumbWidth, thumbHeight);
            thumbLabel->setAlignment(Qt::AlignCenter);
            QString thumbBorderColor = (m_theme->getThemeMode() == ElaThemeType::Dark) ? "#555555" : "#dddddd";
            QString thumbBgColor = (m_theme->getThemeMode() == ElaThemeType::Dark) ? "#3C3C3C" : "#ffffff";
            thumbLabel->setStyleSheet(QString("QLabel { border: 1px solid %1; border-radius: 4px; background-color: %2; }").arg(thumbBorderColor).arg(thumbBgColor));
            thumbLabel->setCursor(Qt::PointingHandCursor);
            thumbLabel->installEventFilter(thumbFilter);

            if (QFile::exists(path)) {
                QPixmap pix(path);
                if (!pix.isNull()) {
                    thumbLabel->setPixmap(pix.scaled(thumbWidth, thumbHeight, Qt::KeepAspectRatio, Qt::SmoothTransformation));
                } else {
                    thumbLabel->setText(QString::fromUtf8("加载失败"));
                }
            } else {
                thumbLabel->setText(QString::fromUtf8("文件不存在"));
            }

            thumbLabel->setProperty("imagePath", path);

            QLabel *indexLabel = new QLabel(QString::fromUtf8("图片 %1").arg(i + 1), thumbWidget);
            indexLabel->setAlignment(Qt::AlignCenter);
            QString indexLabelColor = (m_theme->getThemeMode() == ElaThemeType::Dark) ? "#AAAAAA" : "#666666";
            indexLabel->setStyleSheet(QString("color: %1; font-size: 11px;").arg(indexLabelColor));

            thumbLayout->addWidget(thumbLabel);
            thumbLayout->addWidget(indexLabel);

            m_imageContainerLayout->addWidget(thumbWidget);
        }
    }

    m_imageContainerLayout->addStretch();
    m_imageCountLabel->setText(m_currentImagePaths.isEmpty() ? 
        QString::fromUtf8("暂无图片") : 
        QString::fromUtf8("共 %1 张图片，点击缩略图可查看大图").arg(m_currentImagePaths.count()));
}

QString EquipmentInfoDialog::getEquipmentName() const
{
    return m_nameEdit->text().trimmed();
}

QString EquipmentInfoDialog::getEquipmentInfo() const
{
    return m_infoEdit->toPlainText();
}

QStringList EquipmentInfoDialog::getImagePaths() const
{
    return m_currentImagePaths;
}

QColor EquipmentInfoDialog::getEquipmentColor() const
{
    return m_selectedColor;
}

QSize EquipmentInfoDialog::getEquipmentSize() const
{
    return QSize(m_widthSpin->value(), m_heightSpin->value());
}
