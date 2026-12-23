#pragma once

#include "core/Shapes.h"

#include <QColor>
#include <QPen>
#include <QPixmap>
#include <QString>

// 全部图标由 QPainter 现场绘制，不依赖图片资源，深浅色/尺寸可调。
namespace icons {

const QColor kInk = QColor(0x4E, 0x59, 0x69);
const QColor kAccent = QColor(0x36, 0x68, 0xD8);

QPixmap shape(shapes::Kind kind, int size = 24, const QColor &color = kInk,
              qreal stroke = 1.4);

// name 见 IconFactory.cpp 中的分支：undo / redo / brush / beautify /
// align-left / align-center-h / align-right / align-top / align-middle-v /
// align-bottom / layer-up / layer-down / layer-top / layer-bottom /
// distribute-h / distribute-v / group / ungroup / grid / fit / property /
// text-color / line-color
QPixmap glyph(const QString &name, int size = 18, const QColor &color = kInk);

QPixmap lineWidth(int width, int size = 18, const QColor &color = kInk);
QPixmap lineStyle(Qt::PenStyle style, int size = 18, const QColor &color = kInk);

// 0 = 无, 1 = 实心箭头, 2 = 空心箭头, 3 = 圆点
QPixmap arrowStyle(int style, int size = 18, const QColor &color = kInk);

} // namespace icons
