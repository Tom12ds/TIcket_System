/**
 * 电力操作票管理系统 V1.0
 * 版权所有 (C) 2025 [著作权人名称]
 * 本文件为原创代码，受《中华人民共和国著作权法》保护。
 * 未经许可，不得复制、传播或用于商业用途。
 */
/**
 * @file equipmentinfodialog.h
 * @brief 设备信息编辑对话框头文件
 */

#ifndef EQUIPMENTINFODIALOG_H
#define EQUIPMENTINFODIALOG_H

#include <QDialog>
#include <QString>
#include <QStringList>
#include <QColor>
#include <QSize>

class QVBoxLayout;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QSpinBox;
class QPushButton;
class QScrollArea;
class QDialogButtonBox;
class ElaTheme;

class EquipmentInfoDialog : public QDialog
{
    Q_OBJECT

public:
    /**
     * @brief 构造函数
     * @param name 设备名称
     * @param info 设备描述信息
     * @param images 设备图片路径列表
     * @param color 设备颜色
     * @param size 设备尺寸
     * @param parent 父窗口
     */
    explicit EquipmentInfoDialog(const QString &name, const QString &info,
                               const QStringList &images, const QColor &color,
                               const QSize &size, QWidget *parent = nullptr);
    
    virtual ~EquipmentInfoDialog();

    // 获取用户修改后的数据
    QString getEquipmentName() const;
    QString getEquipmentInfo() const;
    QStringList getImagePaths() const;
    QColor getEquipmentColor() const;
    QSize getEquipmentSize() const;

private:
    // UI组件
    QLineEdit *m_nameEdit;
    QPlainTextEdit *m_infoEdit;
    QSpinBox *m_widthSpin;
    QSpinBox *m_heightSpin;
    QPushButton *m_colorBtn;
    QStringList m_currentImagePaths;
    QColor m_selectedColor;
    QLabel *m_imageCountLabel;
    QWidget *m_imageContainer;
    QVBoxLayout *m_imageContainerLayout;
    
    // 主题
    ElaTheme *m_theme;
    
    // 更新图片预览
    void updateImagePreview();
    
    // 初始化UI
    void setupUI(const QString &name, const QString &info,
                const QStringList &images, const QColor &color, const QSize &size);
};

#endif // EQUIPMENTINFODIALOG_H
