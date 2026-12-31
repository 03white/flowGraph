#pragma once

#include "Shapes.h"
#include "Style.h"

#include <QPainterPath>
#include <QRectF>
#include <QString>
#include <QTransform>

#include <memory>

class QPainter;
class QTextDocument;

// 画布上的一个图形。
//
// 几何约定：rect 是未旋转的包围盒，rotation 是绕 rect 中心的旋转角（度）。
// 所有涉及旋转的计算统一走 localToWorld() / worldToLocal()，
// 命中测试、控制点、锚点都先换算到局部空间再算。
class ShapeItem
{
public:
    ShapeItem(shapes::Kind kind, const QRectF &rect);
    ~ShapeItem();

    static ShapeItem *create(shapes::Kind kind, const QPointF &topLeft, const QSizeF &size);

    QString id;
    shapes::Kind kind = shapes::Kind::Rect;
    QRectF rect;
    double rotation = 0.0;
    ShapeStyle style;
    QString text;

    // 组合 / 锁定 / 隐藏
    QString groupId;
    bool locked = false;
    bool hidden = false;

    // 自定义路径（Kind::Path），保存 SVG d 串与原始包围盒
    QString customPathData;
    QRectF customPathBounds;

    static QString makeId();

    void setCustomPath(const QString &d);
    void setText(const QString &value);

    bool fillable() const;
    bool isLinear() const; // 直线/折线只有描边

    QPainterPath localPath() const;          // 局部（未旋转）坐标
    QPainterPath worldPath() const;          // 世界坐标
    QTransform localToWorld() const;
    QTransform worldToLocal() const;

    // drawText=false 时只画图形，用于文本就地编辑时避免文字重影
    void paint(QPainter *painter, bool drawText = true) const;
    bool hitTest(const QPointF &worldPoint, double tolerance) const;
    QRectF boundingRect() const;             // 旋转后的外接矩形
    QPolygonF outline() const;               // 旋转后的四个角

    // 0=上 1=右 2=下 3=左（连接线锚点，需求约定 4 个）
    QPointF anchor(int index) const;
    // 锚点朝外的单位方向（世界坐标，已考虑旋转）
    QPointF anchorDirection(int index) const;

    ShapeItem *clone() const;

private:
    void ensureTextDocument() const;
    QString textSignature() const;

    mutable std::unique_ptr<QTextDocument> m_textDoc;
    mutable QString m_textSignature;

    mutable QPainterPath m_customPath;
    mutable QRectF m_customBounds;
    mutable bool m_customReady = false;
};
