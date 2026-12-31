#pragma once

#include "Connector.h"
#include "ShapeItem.h"

#include <QColor>
#include <QSizeF>
#include <QVector>

// 单页文档模型。items 的顺序即 Z 序：越靠后越在上层。
class Page
{
public:
    Page() = default;
    ~Page();

    QString name{QStringLiteral("页面 1")};
    QSizeF size{1050.0, 1500.0};
    QColor background{Qt::white};
    double gridSize = 20.0;
    bool gridVisible = true;
    bool snapToGrid = true;
    double snapThreshold = 5.0;

    QVector<ShapeItem *> items;       // Z 序：越靠后越在上层
    QVector<Connector *> connectors;  // 统一绘制在图元下方
    QVector<double> guidesH;          // 水平参考线（世界 y）
    QVector<double> guidesV;          // 垂直参考线（世界 x）

    void add(ShapeItem *item);
    void remove(ShapeItem *item);
    void clear();

    void addConnector(Connector *connector);
    void removeConnector(Connector *connector);

    // 撤销栈用：从文档中摘除但保留对象（不删除、不级联）
    ShapeItem *takeItem(ShapeItem *item);
    void insertItemAt(int index, ShapeItem *item);
    Connector *takeConnector(Connector *connector);
    void insertConnectorAt(int index, Connector *connector);
    int connectorIndexOf(const Connector *connector) const;
    QVector<Connector *> connectorsOf(const QString &itemId) const;
    void setItemOrder(const QVector<ShapeItem *> &order);

    // 用另一个页面替换当前内容（接管其对象所有权）
    void replaceWith(Page &other);
    ShapeItem *itemById(const QString &id) const;
    Connector *hitTestConnector(const QPointF &worldPoint, double tolerance) const;

    int indexOf(const ShapeItem *item) const;
    ShapeItem *hitTest(const QPointF &worldPoint, double tolerance) const;
    QVector<ShapeItem *> itemsIntersecting(const QRectF &worldRect) const;

    void raiseOne(ShapeItem *item);
    void lowerOne(ShapeItem *item);
    void bringToFront(ShapeItem *item);
    void sendToBack(ShapeItem *item);

    // 网格吸附：距离网格线在阈值内时吸附
    bool hasSnap() const { return snapToGrid && gridSize > 0.5; }
    double snapped(double value) const;
    QPoint snapped(const QPointF &point) const;
    QRectF snappedRect(const QRectF &rect) const;
};
