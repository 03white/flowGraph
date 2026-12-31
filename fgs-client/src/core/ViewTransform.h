#pragma once

#include <QPointF>
#include <QTransform>

// 视口坐标 ↔ 世界坐标（页面像素坐标）的唯一换算入口。
//
//   view = world * zoom + offset
//
// 除缩放与无限画布自由平移外不支持视图旋转，因此用缩放因子与二维偏移即可完整描述视口状态。
struct ViewTransform
{
    double zoom = 1.0;
    QPointF offset;

    QTransform toView() const
    {
        QTransform t;
        t.translate(offset.x(), offset.y());
        t.scale(zoom, zoom);
        return t;
    }

    QTransform toWorld() const { return toView().inverted(); }

    QPointF mapToView(const QPointF &world) const { return toView().map(world); }
    QPointF mapToWorld(const QPointF &view) const { return toWorld().map(view); }
};
