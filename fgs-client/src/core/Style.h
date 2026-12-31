#pragma once

#include <QColor>
#include <QFont>

// 图形样式：填充、描边、线宽、线型、圆角、阴影、文字。
struct ShapeStyle
{
    QColor fill{0xFF, 0xFF, 0xFF};
    QColor stroke{0x4E, 0x59, 0x69};
    double lineWidth = 1.0;
    Qt::PenStyle lineStyle = Qt::SolidLine;
    bool filled = true;
    double radius = 12.0;
    bool shadow = false;

    // 文本
    QColor textColor{0x1F, 0x23, 0x29};
    QFont textFont;
    int textSize = 13;
    Qt::Alignment textAlign = Qt::AlignCenter;
};
