#include "Connector.h"

#include "Page.h"
#include "ShapeItem.h"

#include <QFontMetricsF>
#include <QLineF>
#include <QPainter>
#include <QPainterPathStroker>
#include <QPolygonF>
#include <QUuid>

#include <algorithm>
#include <cmath>

namespace {

QPointF normalized(const QPointF &v)
{
    const double len = std::hypot(v.x(), v.y());
    return len > 1e-6 ? v / len : QPointF(1, 0);
}

QPointF attachedDirection(const ConnectorEnd &end, const Page &page, const QPointF &towards)
{
    if (end.attached()) {
        if (ShapeItem *item = page.itemById(end.itemId))
            return item->anchorDirection(end.anchor);
    }
    return normalized(towards);
}

bool segmentCrossesRect(const QPointF &a, const QPointF &b, const QRectF &rect)
{
    if (rect.isEmpty())
        return false;
    if (std::abs(a.x() - b.x()) < 0.01) {
        // 竖直线段：x 在矩形内部且 y 区间与矩形相交
        if (a.x() <= rect.left() || a.x() >= rect.right())
            return false;
        const double y1 = std::min(a.y(), b.y());
        const double y2 = std::max(a.y(), b.y());
        return y2 > rect.top() + 0.01 && y1 < rect.bottom() - 0.01;
    }
    if (std::abs(a.y() - b.y()) < 0.01) {
        // 水平线段：y 在矩形内部且 x 区间与矩形相交
        if (a.y() <= rect.top() || a.y() >= rect.bottom())
            return false;
        const double x1 = std::min(a.x(), b.x());
        const double x2 = std::max(a.x(), b.x());
        return x2 > rect.left() + 0.01 && x1 < rect.right() - 0.01;
    }
    // 非轴对齐线段（不应出现）：退化为连线矩形包围盒相交判断
    return QRectF(a, b).normalized().intersects(rect);
}

QVector<QPointF> simplifyOrthogonalPolyline(QVector<QPointF> points)
{
    // 合并重复点
    QVector<QPointF> unique;
    for (const QPointF &p : points) {
        if (unique.isEmpty()
            || std::hypot(p.x() - unique.last().x(), p.y() - unique.last().y()) > 0.5)
            unique.append(p);
    }
    // 迭代移除共线中间点，并保持相邻点不重复
    bool changed = true;
    while (changed && unique.size() > 2) {
        changed = false;
        QVector<QPointF> next;
        next.append(unique.first());
        for (int i = 1; i < unique.size(); ++i) {
            const QPointF &b = unique.at(i);
            if (std::hypot(b.x() - next.last().x(), b.y() - next.last().y()) <= 0.5) {
                changed = true;
                continue;
            }
            if (i + 1 < unique.size()) {
                const QPointF &a = next.last();
                const QPointF &c = unique.at(i + 1);
                const bool sameX = std::abs(a.x() - b.x()) < 0.5
                                   && std::abs(b.x() - c.x()) < 0.5;
                const bool sameY = std::abs(a.y() - b.y()) < 0.5
                                   && std::abs(b.y() - c.y()) < 0.5;
                if (sameX || sameY) {
                    changed = true;
                    continue;
                }
            }
            next.append(b);
        }
        unique = next;
    }
    return unique;
}

double scoreOrthogonalPolyline(const QVector<QPointF> &points, const QRectF &sourceRect,
                               const QRectF &targetRect)
{
    if (points.size() < 2)
        return 1e12;
    int collisions = 0;
    int bends = 0;
    double length = 0.0;
    QPointF lastDir;
    for (int i = 0; i + 1 < points.size(); ++i) {
        const QPointF a = points.at(i);
        const QPointF b = points.at(i + 1);
        if (segmentCrossesRect(a, b, sourceRect))
            ++collisions;
        if (segmentCrossesRect(a, b, targetRect))
            ++collisions;
        const QPointF d = b - a;
        length += std::hypot(d.x(), d.y());
        const QPointF dir(std::abs(d.x()) >= std::abs(d.y()) ? (d.x() >= 0 ? 1 : -1) : 0,
                          std::abs(d.y()) > std::abs(d.x()) ? (d.y() >= 0 ? 1 : -1) : 0);
        if (i > 0 && dir != lastDir)
            ++bends;
        lastDir = dir;
    }
    return collisions * 1e6 + bends * 100.0 + length;
}

} // namespace

QString Connector::makeId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QPointF Connector::startPoint(const Page &page) const
{
    if (from.attached()) {
        if (ShapeItem *item = page.itemById(from.itemId))
            return item->anchor(from.anchor);
    }
    return from.freePos;
}

QPointF Connector::endPoint(const Page &page) const
{
    if (to.attached()) {
        if (ShapeItem *item = page.itemById(to.itemId))
            return item->anchor(to.anchor);
    }
    return to.freePos;
}

QPointF Connector::startDirection(const Page &page) const
{
    const QPointF s = startPoint(page);
    const QPointF e = endPoint(page);
    if (route == int(RouteStyle::Curve))
        return attachedDirection(from, page, e - s);
    if (route == int(RouteStyle::Orthogonal)) {
        if (from.attached())
            return attachedDirection(from, page, e - s);
        return QPointF(1, 0);
    }
    return normalized(s - e); // 箭头基座朝线段内部
}

QPointF Connector::endDirection(const Page &page) const
{
    const QPointF s = startPoint(page);
    const QPointF e = endPoint(page);
    if (route == int(RouteStyle::Curve))
        return attachedDirection(to, page, s - e);
    if (route == int(RouteStyle::Orthogonal)) {
        if (to.attached())
            return attachedDirection(to, page, s - e);
        return QPointF(-1, 0);
    }
    return normalized(e - s);
}

QPainterPath Connector::path(const Page &page) const
{
    const QPointF s = startPoint(page);
    const QPointF e = endPoint(page);
    QPainterPath p;
    p.moveTo(s);
    const RouteStyle r = static_cast<RouteStyle>(route);
    if (r == RouteStyle::Orthogonal) {
        const double dx = e.x() - s.x();
        const double dy = e.y() - s.y();
        const double distance = std::hypot(dx, dy);
        if (distance < 1.0) {
            p.lineTo(e);
        } else {
            const QPointF ds = attachedDirection(from, page, e - s);
            const QPointF de = attachedDirection(to, page, s - e);
            const double stub = std::min(18.0, distance * 0.25);
            const QPointF p1 = s + ds * stub;
            const QPointF p2 = e + de * stub;
            const bool startH = std::abs(ds.x()) >= std::abs(ds.y());
            const bool endH = std::abs(de.x()) >= std::abs(de.y());

            const ShapeItem *fromItem = from.attached() ? page.itemById(from.itemId) : nullptr;
            const ShapeItem *toItem = to.attached() ? page.itemById(to.itemId) : nullptr;
            const QRectF sourceRect = fromItem
                                          ? fromItem->boundingRect().adjusted(2, 2, -2, -2)
                                          : QRectF();
            const QRectF targetRect = toItem
                                          ? toItem->boundingRect().adjusted(2, 2, -2, -2)
                                          : QRectF();

            QVector<QVector<QPointF>> candidates;
            const double top = std::min({s.y(), e.y(), p1.y(), p2.y()}) - stub * 2.0;
            const double bottom = std::max({s.y(), e.y(), p1.y(), p2.y()}) + stub * 2.0;
            const double left = std::min({s.x(), e.x(), p1.x(), p2.x()}) - stub * 2.0;
            const double right = std::max({s.x(), e.x(), p1.x(), p2.x()}) + stub * 2.0;

            if (startH && endH) {
                QVector<double> mids;
                if (ds.x() * de.x() <= 0)
                    mids << (p1.x() + p2.x()) / 2.0;
                const double outerRight = std::max({s.x(), e.x(), p1.x(), p2.x()}) + stub;
                const double outerLeft = std::min({s.x(), e.x(), p1.x(), p2.x()}) - stub;
                if (ds.x() > 0)
                    mids << outerRight << outerLeft;
                else
                    mids << outerLeft << outerRight;
                for (double mid : mids) {
                    mid += bendOffset;
                    candidates.append({s, p1, QPointF(mid, p1.y()), QPointF(mid, p2.y()), p2, e});
                }
                candidates.append({s, p1, QPointF(p1.x(), top), QPointF(p2.x(), top), p2, e});
                candidates.append({s, p1, QPointF(p1.x(), bottom), QPointF(p2.x(), bottom), p2, e});
            } else if (!startH && !endH) {
                QVector<double> mids;
                if (ds.y() * de.y() <= 0)
                    mids << (p1.y() + p2.y()) / 2.0;
                const double outerBottom = std::max({s.y(), e.y(), p1.y(), p2.y()}) + stub;
                const double outerTop = std::min({s.y(), e.y(), p1.y(), p2.y()}) - stub;
                if (ds.y() > 0)
                    mids << outerBottom << outerTop;
                else
                    mids << outerTop << outerBottom;
                for (double mid : mids) {
                    mid += bendOffset;
                    candidates.append({s, p1, QPointF(p1.x(), mid), QPointF(p2.x(), mid), p2, e});
                }
                candidates.append({s, p1, QPointF(left, p1.y()), QPointF(left, p2.y()), p2, e});
                candidates.append({s, p1, QPointF(right, p1.y()), QPointF(right, p2.y()), p2, e});
            } else if (startH) {
                // 起点水平出、终点垂直入
                candidates.append({s, p1, QPointF(p2.x(), p1.y()), p2, e});
                candidates.append({s, p1, QPointF(p1.x(), p2.y()), p2, e});
                candidates.append({s, p1, QPointF(p1.x(), top), QPointF(p2.x(), top), p2, e});
                candidates.append({s, p1, QPointF(p1.x(), bottom), QPointF(p2.x(), bottom), p2, e});
            } else {
                // 起点垂直出、终点水平入
                candidates.append({s, p1, QPointF(p2.x(), p1.y()), p2, e});
                candidates.append({s, p1, QPointF(p1.x(), p2.y()), p2, e});
                candidates.append({s, p1, QPointF(left, p1.y()), QPointF(left, p2.y()), p2, e});
                candidates.append({s, p1, QPointF(right, p1.y()), QPointF(right, p2.y()), p2, e});
            }

            QVector<QPointF> best;
            double bestScore = 1e18;
            for (const auto &candidate : candidates) {
                const QVector<QPointF> clean = simplifyOrthogonalPolyline(candidate);
                const double score = scoreOrthogonalPolyline(clean, sourceRect, targetRect);
                if (score < bestScore) {
                    bestScore = score;
                    best = clean;
                }
            }
            if (best.size() >= 2) {
                for (int i = 1; i < best.size(); ++i)
                    p.lineTo(best.at(i));
            } else {
                p.lineTo(e);
            }
        }
    } else if (r == RouteStyle::Curve) {
        const double distance = std::hypot(e.x() - s.x(), e.y() - s.y());
        const double strength = std::max(40.0, std::min(220.0, distance * 0.45));
        const QPointF d1 = attachedDirection(from, page, e - s);
        const QPointF d2 = attachedDirection(to, page, s - e);
        const QPointF c1 = s + d1 * strength;
        const QPointF c2 = e + d2 * strength;
        p.cubicTo(c1, c2, e);
    } else {
        p.lineTo(e);
    }
    return p;
}

void Connector::drawArrow(QPainter *painter, const QPointF &tip, const QPointF &dir,
                          ArrowStyle arrow, double lineWidth, const QColor &color)
{
    if (arrow == ArrowStyle::None)
        return;

    const double size = std::max(9.0, lineWidth * 4.5);
    const QPointF unit = dir / std::max(1e-6, std::hypot(dir.x(), dir.y()));
    const QPointF base = tip - unit * size;
    const QPointF normal(-unit.y(), unit.x());

    if (arrow == ArrowStyle::Dot) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(color);
        painter->drawEllipse(tip, size * 0.38, size * 0.38);
        return;
    }

    QPolygonF head;
    head << tip << base + normal * size * 0.5 << base - normal * size * 0.5;

    if (arrow == ArrowStyle::Solid) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(color);
    } else {
        QPen pen(color, std::max(1.0, lineWidth * 0.9));
        pen.setJoinStyle(Qt::RoundJoin);
        painter->setPen(pen);
        painter->setBrush(Qt::white);
    }
    painter->drawPolygon(head);
}

void Connector::paint(QPainter *painter, const Page &page) const
{
    const QPainterPath routePath = path(page);
    const QPointF s = startPoint(page);
    const QPointF e = endPoint(page);
    if (routePath.elementCount() < 2)
        return;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    QPen pen(style.stroke, style.lineWidth);
    pen.setStyle(style.lineStyle);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter->setPen(pen);
    painter->setBrush(Qt::NoBrush);
    painter->drawPath(routePath);

    QPointF endDir;
    QPointF startDir;
    if (static_cast<RouteStyle>(route) == RouteStyle::Straight) {
        endDir = e - s;
        startDir = s - e;
    } else {
        endDir = endDirection(page);
        if (route == int(RouteStyle::Curve)) {
            // 箭头沿终点切线方向：从终点指向控制点反方向
            const QPointF prev = routePath.pointAtPercent(0.98);
            endDir = e - prev;
        } else {
            endDir = e - routePath.pointAtPercent(0.97);
        }
        startDir = s - routePath.pointAtPercent(0.03);
        if (route == int(RouteStyle::Curve)) {
            startDir = s - routePath.pointAtPercent(0.02);
            endDir = e - routePath.pointAtPercent(0.98);
        }
    }

    drawArrow(painter, e, endDir, static_cast<ArrowStyle>(endArrow),
              style.lineWidth, style.stroke);
    drawArrow(painter, s, startDir, static_cast<ArrowStyle>(startArrow),
              style.lineWidth, style.stroke);

    // 连接线标签：中点显示，带背景底
    if (!label.isEmpty()) {
        const QPointF mid = labelAnchor(page);
        QFont font;
        font.setPixelSize(12);
        const QFontMetricsF fm(font);
        const QStringList lines = label.split(QLatin1Char('\n'));
        double maxWidth = 0;
        for (const QString &line : lines)
            maxWidth = std::max(maxWidth, fm.horizontalAdvance(line));
        const double lineHeight = fm.height();
        const double padX = 5.0;
        const double padY = 2.0;
        const double boxW = maxWidth + padX * 2;
        const double boxH = lineHeight * lines.size() + padY * 2;
        const QRectF box(mid.x() - boxW / 2.0, mid.y() - boxH / 2.0, boxW, boxH);

        painter->setPen(QPen(style.stroke.lighter(140), 0.8));
        painter->setBrush(labelBg);
        painter->drawRoundedRect(box, 4, 4);

        painter->setFont(font);
        painter->setPen(style.textColor);
        double y = box.top() + padY;
        for (const QString &line : lines) {
            painter->drawText(QRectF(box.left() + padX, y, maxWidth, lineHeight),
                              Qt::AlignCenter, line);
            y += lineHeight;
        }
    }

    painter->restore();
}

bool Connector::hitTest(const QPointF &worldPoint, double tolerance, const Page &page) const
{
    const QPainterPath routePath = path(page);
    const double effective = tolerance + style.lineWidth * 0.5 + 2.0;
    if (route == int(RouteStyle::Straight)) {
        const QPointF start = startPoint(page);
        const QPointF end = endPoint(page);
        const QPointF d = end - start;
        const double len2 = d.x() * d.x() + d.y() * d.y();
        if (len2 < 1e-6)
            return QLineF(worldPoint, start).length() <= effective;
        double t = QPointF::dotProduct(worldPoint - start, d) / len2;
        t = std::clamp(t, 0.0, 1.0);
        const QPointF projected = start + d * t;
        return QLineF(worldPoint, projected).length() <= effective;
    }
    QPainterPathStroker stroker;
    stroker.setWidth(std::max(4.0, effective * 2.0));
    return stroker.createStroke(routePath).contains(worldPoint);
}

QPointF Connector::labelAnchor(const Page &page) const
{
    const QPainterPath routePath = path(page);
    if (routePath.elementCount() < 2)
        return (startPoint(page) + endPoint(page)) / 2.0;
    return routePath.pointAtPercent(0.5);
}

QRectF Connector::boundingRect(const Page &page) const
{
    const QPointF start = startPoint(page);
    const QPointF end = endPoint(page);
    const double margin = std::max(14.0, style.lineWidth * 4.0);
    QRectF rect = QRectF(start, end).normalized().adjusted(-margin, -margin, margin, margin);
    if (route != int(RouteStyle::Straight)) {
        const QPainterPath routePath = path(page);
        rect = rect.united(routePath.controlPointRect().adjusted(-margin, -margin, margin, margin));
    }
    if (!label.isEmpty())
        rect = rect.united(QRectF(labelAnchor(page), QSizeF(1, 1)).adjusted(-80, -20, 80, 20));
    return rect;
}

Connector *Connector::clone() const
{
    auto *copy = new Connector();
    copy->from = from;
    copy->to = to;
    copy->style = style;
    copy->startArrow = startArrow;
    copy->endArrow = endArrow;
    copy->route = route;
    copy->bendOffset = bendOffset;
    copy->label = label;
    copy->labelBg = labelBg;
    return copy;
}
