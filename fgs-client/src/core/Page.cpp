#include "Page.h"

#include <algorithm>
#include <cmath>

Page::~Page()
{
    qDeleteAll(items);
    items.clear();
    qDeleteAll(connectors);
    connectors.clear();
}

void Page::add(ShapeItem *item)
{
    if (item && !items.contains(item))
        items.append(item);
}

void Page::remove(ShapeItem *item)
{
    const int index = items.indexOf(item);
    if (index < 0)
        return;
    items.removeAt(index);

    // 删除图形时连带删除挂在它上面的连接线
    const QString id = item->id;
    for (int i = connectors.size() - 1; i >= 0; --i) {
        Connector *connector = connectors.at(i);
        if (connector->from.itemId == id || connector->to.itemId == id) {
            connectors.removeAt(i);
            delete connector;
        }
    }

    delete item;
}

void Page::clear()
{
    qDeleteAll(items);
    items.clear();
    qDeleteAll(connectors);
    connectors.clear();
}

void Page::addConnector(Connector *connector)
{
    if (connector && !connectors.contains(connector))
        connectors.append(connector);
}

void Page::removeConnector(Connector *connector)
{
    const int index = connectors.indexOf(connector);
    if (index < 0)
        return;
    connectors.removeAt(index);
    delete connector;
}

ShapeItem *Page::takeItem(ShapeItem *item)
{
    const int index = items.indexOf(item);
    if (index >= 0)
        items.removeAt(index);
    return item;
}

void Page::insertItemAt(int index, ShapeItem *item)
{
    if (!item)
        return;
    const int clamped = std::clamp(index, 0, int(items.size()));
    items.insert(clamped, item);
}

Connector *Page::takeConnector(Connector *connector)
{
    const int index = connectors.indexOf(connector);
    if (index >= 0)
        connectors.removeAt(index);
    return connector;
}

void Page::insertConnectorAt(int index, Connector *connector)
{
    if (!connector)
        return;
    const int clamped = std::clamp(index, 0, int(connectors.size()));
    connectors.insert(clamped, connector);
}

int Page::connectorIndexOf(const Connector *connector) const
{
    return connectors.indexOf(const_cast<Connector *>(connector));
}

QVector<Connector *> Page::connectorsOf(const QString &itemId) const
{
    QVector<Connector *> result;
    for (Connector *connector : connectors) {
        if (connector->from.itemId == itemId || connector->to.itemId == itemId)
            result.append(connector);
    }
    return result;
}

void Page::setItemOrder(const QVector<ShapeItem *> &order)
{
    items = order;
}

void Page::replaceWith(Page &other)
{
    if (&other == this)
        return;

    qDeleteAll(items);
    items.clear();
    qDeleteAll(connectors);
    connectors.clear();

    size = other.size;
    background = other.background;
    gridSize = other.gridSize;
    gridVisible = other.gridVisible;
    snapToGrid = other.snapToGrid;
    snapThreshold = other.snapThreshold;

    guidesH = other.guidesH;
    guidesV = other.guidesV;
    other.guidesH.clear();
    other.guidesV.clear();

    items = other.items;
    other.items.clear();
    connectors = other.connectors;
    other.connectors.clear();
}

ShapeItem *Page::itemById(const QString &id) const
{
    for (ShapeItem *item : items) {
        if (item->id == id)
            return item;
    }
    return nullptr;
}

Connector *Page::hitTestConnector(const QPointF &worldPoint, double tolerance) const
{
    for (int i = connectors.size() - 1; i >= 0; --i) {
        if (connectors.at(i)->hitTest(worldPoint, tolerance, *this))
            return connectors.at(i);
    }
    return nullptr;
}

int Page::indexOf(const ShapeItem *item) const
{
    for (int i = 0; i < items.size(); ++i) {
        if (items.at(i) == item)
            return i;
    }
    return -1;
}

ShapeItem *Page::hitTest(const QPointF &worldPoint, double tolerance) const
{
    // 从上往下找，先命中的是最上层图元；隐藏图元不参与命中
    for (int i = items.size() - 1; i >= 0; --i) {
        ShapeItem *item = items.at(i);
        if (!item->hidden && item->hitTest(worldPoint, tolerance))
            return item;
    }
    return nullptr;
}

QVector<ShapeItem *> Page::itemsIntersecting(const QRectF &worldRect) const
{
    QVector<ShapeItem *> result;
    const QRectF normalized = worldRect.normalized();
    for (ShapeItem *item : items) {
        if (!item->hidden && item->boundingRect().intersects(normalized))
            result.append(item);
    }
    return result;
}

void Page::raiseOne(ShapeItem *item)
{
    const int index = indexOf(item);
    if (index < 0 || index >= items.size() - 1)
        return;
    items.swapItemsAt(index, index + 1);
}

void Page::lowerOne(ShapeItem *item)
{
    const int index = indexOf(item);
    if (index <= 0)
        return;
    items.swapItemsAt(index, index - 1);
}

void Page::bringToFront(ShapeItem *item)
{
    const int index = indexOf(item);
    if (index < 0 || index == items.size() - 1)
        return;
    items.move(index, items.size() - 1);
}

void Page::sendToBack(ShapeItem *item)
{
    const int index = indexOf(item);
    if (index <= 0)
        return;
    items.move(index, 0);
}

double Page::snapped(double value) const
{
    if (!hasSnap())
        return value;
    const double nearest = std::round(value / gridSize) * gridSize;
    return std::abs(nearest - value) <= snapThreshold ? nearest : value;
}

QPoint Page::snapped(const QPointF &point) const
{
    return QPoint(snapped(point.x()), snapped(point.y()));
}

QRectF Page::snappedRect(const QRectF &rect) const
{
    if (!hasSnap())
        return rect;

    QRectF result = rect;
    const double left = snapped(rect.left());
    const double top = snapped(rect.top());
    const double right = snapped(rect.right());
    const double bottom = snapped(rect.bottom());

    result.setLeft(std::min(left, rect.right() - 1.0));
    result.setTop(std::min(top, rect.bottom() - 1.0));
    result.setRight(std::max(right, rect.left() + 1.0));
    result.setBottom(std::max(bottom, rect.top() + 1.0));
    return result;
}
