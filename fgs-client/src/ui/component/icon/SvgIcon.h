#pragma once

#include <QColor>
#include <QPixmap>
#include <QString>

// 线性 SVG 图标：读取 qrc SVG 并按状态色渲染（currentColor 替换）；
// 未链接 Qt6::Svg 时回退到 IconFactory 的手绘图标。
namespace svgicons {

QPixmap pixmap(const QString &name, int size, const QColor &color);
// 按指定高度等比渲染 SVG（用于渐变艺术字等非方形图标）
QPixmap pixmapFitHeight(const QString &name, int height);

// 统一图标状态色
inline QColor normalColor() { return QColor(0x4E, 0x59, 0x69); }
inline QColor hoverColor() { return QColor(0x1F, 0x23, 0x29); }
inline QColor activeColor() { return QColor(0x36, 0x68, 0xD8); }
inline QColor disabledColor() { return QColor(0xC5, 0xCA, 0xD3); }

} // namespace svgicons
