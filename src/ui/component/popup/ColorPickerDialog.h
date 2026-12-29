#pragma once

#include "ui/component/popup/Dialog.h"

#include <QColor>

class QLineEdit;
class QLabel;
class QCheckBox;

// 颜色选择对话框：系统色板 + 最近使用 + Hex 输入 + 无填充（透明）。
class ColorPickerDialog : public Dialog
{
    Q_OBJECT

public:
    ColorPickerDialog(const QString &title, const QColor &initial,
                      bool allowTransparent, QWidget *parent = nullptr);

    QColor selectedColor() const { return m_color; }
    bool isTransparent() const;

    static QColor getColor(QWidget *parent, const QString &title, const QColor &initial,
                           bool allowTransparent = false, bool *transparent = nullptr);

    static QStringList recentColors();
    static void rememberColor(const QColor &color);

private:
    void setCurrent(const QColor &color, bool transparent = false);
    void updatePreview();
    void acceptFromHex();

    QColor m_color;
    bool m_transparent = false;
    bool m_allowTransparent = false;
    QLineEdit *m_hexEdit = nullptr;
    QLabel *m_preview = nullptr;
    QCheckBox *m_transparentCheck = nullptr;
};
