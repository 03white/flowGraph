#pragma once

#include "Style.h"

#include <QPainterPath>
#include <QPointF>
#include <QRectF>
#include <QString>

class Page;
class ShapeItem;
class QPainter;

// 箭头样式，取值与工具栏下拉框一致：0 无 / 1 实心 / 2 空心 / 3 圆点
enum class ArrowStyle { None = 0, Solid = 1, Hollow = 2, Dot = 3 };

// 连接线路径形态：直线 / 正交折线 / 曲线
enum class RouteStyle { Straight = 0, Orthogonal = 1, Curve = 2 };

// 连接线端点：优先跟随图元锚点，itemId 为空时使用自由坐标
struct ConnectorEnd
{
    QString itemId;
    int anchor = -1; // 0=上 1=右 2=下 3=左
    QPointF freePos;

    bool attached() const { return !itemId.isEmpty() && anchor >= 0; }
};

class Connector
{
public:
    Connector() = default;

    QString id;
    ConnectorEnd from;
    ConnectorEnd to;
    ShapeStyle style; // 复用 stroke / lineWidth / lineStyle
    int startArrow = int(ArrowStyle::None);
    int endArrow = int(ArrowStyle::Solid);
    int route = int(RouteStyle::Orthogonal); // 新建连接线默认正交折线（流程图常用路由）
    double bendOffset = 0.0; // 正交折线中段拖动偏移量（世界坐标）
    QString label;
    QColor labelBg{0xFF, 0xFF, 0xFF, 220};

    QPointF startPoint(const Page &page) const;
    QPointF endPoint(const Page &page) const;
    QPointF startDirection(const Page &page) const;
    QPointF endDirection(const Page &page) const;
    QPainterPath path(const Page &page) const;
    void paint(QPainter *painter, const Page &page) const;
    bool hitTest(const QPointF &worldPoint, double tolerance, const Page &page) const;
    QRectF boundingRect(const Page &page) const;
    QPointF labelAnchor(const Page &page) const;

    Connector *clone() const;

    static QString makeId();

private:
    static void drawArrow(QPainter *painter, const QPointF &tip, const QPointF &dir,
                          ArrowStyle arrow, double lineWidth, const QColor &color);
};
