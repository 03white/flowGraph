#include "CanvasCommon.h"

QVector<QPointF> Canvas::handlePointsWorld(const ShapeItem *item) const
{
    const QRectF r = item->rect;
    const QTransform t = item->localToWorld();
    QVector<QPointF> points;
    points.reserve(8);
    points << t.map(r.topLeft())
           << t.map(QPointF(r.center().x(), r.top()))
           << t.map(r.topRight())
           << t.map(QPointF(r.right(), r.center().y()))
           << t.map(r.bottomRight())
           << t.map(QPointF(r.center().x(), r.bottom()))
           << t.map(r.bottomLeft())
           << t.map(QPointF(r.left(), r.center().y()));
    return points;
}

QVector<QPointF> Canvas::plusButtonViewPoints(const ShapeItem *item) const
{
    QVector<QPointF> points;
    if (!item)
        return points;
    const ViewTransform vt = viewTransform();
    points.reserve(4);
    for (int i = 0; i < 4; ++i) {
        const QPointF world = item->anchor(i) + item->anchorDirection(i) * (18.0 / m_zoom);
        points << vt.mapToView(world);
    }
    return points;
}

void Canvas::quickAddAdjacent(ShapeItem *item, int anchor)
{
    if (!item || item->locked)
        return;
    const double gap = 60.0;
    const QRectF r = item->rect;
    QRectF nr = r;
    if (anchor == 0)
        nr.moveCenter(QPointF(r.center().x(), r.top() - gap - r.height() / 2.0));
    else if (anchor == 1)
        nr.moveCenter(QPointF(r.right() + gap + r.width() / 2.0, r.center().y()));
    else if (anchor == 2)
        nr.moveCenter(QPointF(r.center().x(), r.bottom() + gap + r.height() / 2.0));
    else
        nr.moveCenter(QPointF(r.left() - gap - r.width() / 2.0, r.center().y()));

    auto *copy = new ShapeItem(item->kind, nr);
    copy->style = item->style;
    copy->rotation = item->rotation;

    auto *connector = new Connector();
    connector->from.itemId = item->id;
    connector->from.anchor = anchor;
    connector->to.itemId = copy->id;
    connector->to.anchor = (anchor + 2) % 4;
    connector->style.stroke = QColor(0x4E, 0x59, 0x69);
    connector->style.lineWidth = m_connWidth;
    connector->style.lineStyle = m_connLineStyle;
    connector->startArrow = m_connStartArrow;
    connector->endArrow = m_connEndArrow;

    m_stack.push(new AddItemsCommand(&page(), {copy}, {connector}));
    setSelection({copy});
    emit notification(QStringLiteral("已在相邻方向生成同类图形"));
    notifyCounts();
}

QPointF Canvas::rotateHandleWorld(const ShapeItem *item) const
{
    const QRectF r = item->rect;
    const QPointF local(r.center().x(), r.top() - kRotateOffset / m_zoom);
    return item->localToWorld().map(local);
}

ShapeItem *Canvas::singleSelection() const
{
    return m_selection.size() == 1 ? *m_selection.constBegin() : nullptr;
}

int Canvas::hitHandle(const QPointF &viewPoint) const
{
    ShapeItem *item = singleSelection();
    if (!item)
        return -1;

    const ViewTransform vt = viewTransform();
    const QVector<QPointF> handles = handlePointsWorld(item);
    for (int i = 0; i < handles.size(); ++i) {
        if (QLineF(vt.mapToView(handles.at(i)), viewPoint).length() <= kHandleHitRadius)
            return i;
    }
    if (QLineF(vt.mapToView(rotateHandleWorld(item)), viewPoint).length() <= kHandleHitRadius + 1)
        return 8;
    return -1;
}

void Canvas::selectOnly(ShapeItem *item)
{
    QSet<ShapeItem *> selection;
    if (item)
        selection.insert(item);
    setSelection(selection);
}

void Canvas::toggleSelected(ShapeItem *item)
{
    QSet<ShapeItem *> selection = m_selection;
    if (selection.contains(item))
        selection.remove(item);
    else
        selection.insert(item);
    setSelection(selection);
}

QSet<ShapeItem *> Canvas::withGroups(const QSet<ShapeItem *> &selection) const
{
    QSet<ShapeItem *> result = selection;
    QSet<QString> groups;
    for (ShapeItem *item : selection) {
        if (item && !item->groupId.isEmpty())
            groups.insert(item->groupId);
    }
    if (groups.isEmpty())
        return result;
    for (ShapeItem *item : page().items) {
        if (!item->hidden && groups.contains(item->groupId))
            result.insert(item);
    }
    return result;
}

void Canvas::setSelection(const QSet<ShapeItem *> &selection)
{
    const bool hadConnector = m_selectedConnector != nullptr;
    const QSet<ShapeItem *> expanded = withGroups(selection);
    const bool changed = expanded != m_selection || hadConnector;
    m_selection = expanded;
    if (!expanded.isEmpty())
        m_selectedConnector = nullptr;
    if (changed) {
        emit selectionChanged(selectionCount());
        emit inspectorChanged();
    }
    viewport()->update();
}

void Canvas::selectConnector(Connector *connector)
{
    const bool changed = !m_selection.isEmpty() || m_selectedConnector != connector;
    m_selection.clear();
    m_selectedConnector = connector;
    if (changed) {
        emit selectionChanged(selectionCount());
        emit inspectorChanged();
    }
    viewport()->update();
}

int Canvas::nearestAnchor(const ShapeItem *item, const QPointF &worldPoint) const
{
    int best = 0;
    double bestDistance = std::numeric_limits<double>::max();
    for (int i = 0; i < 4; ++i) {
        const double d = QLineF(worldPoint, item->anchor(i)).length();
        if (d < bestDistance) {
            bestDistance = d;
            best = i;
        }
    }
    return best;
}

int Canvas::anchorAtView(const ShapeItem *item, const QPointF &viewPoint) const
{
    if (!item)
        return -1;
    const ViewTransform vt = viewTransform();
    int best = -1;
    double bestDistance = kAnchorHoverRadius + 0.001;
    for (int i = 0; i < 4; ++i) {
        const double d = QLineF(vt.mapToView(item->anchor(i)), viewPoint).length();
        if (d <= bestDistance) {
            bestDistance = d;
            best = i;
        }
    }
    return best;
}

void Canvas::updateHoverAt(const QPointF &viewPoint, const QPointF &world)
{
    if (m_mode != Mode::Idle || m_panning || m_tool == Tool::DrawShape) {
        clearHover();
        return;
    }
    ShapeItem *candidate = page().hitTest(world, 3.0 / m_zoom);
    ShapeItem *newItem = nullptr;
    int newAnchor = -1;
    if (candidate && !candidate->hidden && !candidate->locked) {
        newItem = candidate;
        newAnchor = anchorAtView(candidate, viewPoint);
    }
    if (newItem != m_hoverItem || newAnchor != m_hoverAnchor) {
        m_hoverItem = newItem;
        m_hoverAnchor = newAnchor;
        viewport()->update();
    }
}

void Canvas::clearHover()
{
    if (!m_hoverItem && m_hoverAnchor < 0)
        return;
    m_hoverItem = nullptr;
    m_hoverAnchor = -1;
    viewport()->update();
}

bool Canvas::findConnectorTarget(const QPointF &world, ShapeItem **item, int *anchor) const
{
    if (item)
        *item = nullptr;
    if (anchor)
        *anchor = -1;

    const double snapWorld = kAnchorSnapRadius / m_zoom;
    double bestDistance = snapWorld + 0.001;
    ShapeItem *bestItem = nullptr;
    int bestAnchor = -1;

    // 1. 优先吸附到屏幕距离阈值内最近的锚点
    for (int i = page().items.size() - 1; i >= 0; --i) {
        ShapeItem *candidate = page().items.at(i);
        if (candidate->hidden || candidate == m_connFromItem)
            continue;
        for (int a = 0; a < 4; ++a) {
            const double d = QLineF(world, candidate->anchor(a)).length();
            if (d <= bestDistance) {
                bestDistance = d;
                bestItem = candidate;
                bestAnchor = a;
            }
        }
    }
    if (bestItem) {
        if (item)
            *item = bestItem;
        if (anchor)
            *anchor = bestAnchor;
        return true;
    }

    // 2. 未命中锚点范围时，若位于/靠近某图形则取该图形离鼠标最近的锚点
    ShapeItem *nearShape = page().hitTest(world, 10.0 / m_zoom);
    if (nearShape && !nearShape->hidden && nearShape != m_connFromItem) {
        if (item)
            *item = nearShape;
        if (anchor)
            *anchor = nearestAnchor(nearShape, world);
        return true;
    }
    return false;
}

void Canvas::startConnectorFromAnchor(ShapeItem *item, int anchor, const QPointF &world)
{
    if (!item || anchor < 0)
        return;
    clearHover();
    m_mode = Mode::DrawingConnector;
    m_connDraft = true;
    m_connFromItem = item;
    m_connFromAnchor = anchor;
    m_connFromFree = world;
    m_connHoverItem = nullptr;
    m_connHoverAnchor = -1;
    m_connCurrent = world;
    viewport()->setCursor(Qt::CrossCursor);
    viewport()->update();
}

void Canvas::selectItem(ShapeItem *item)
{
    selectOnly(item);
}

void Canvas::selectFirstConnector()
{
    if (!page().connectors.isEmpty())
        selectConnector(page().connectors.first());
}

void Canvas::selectAll()
{
    QSet<ShapeItem *> all;
    for (ShapeItem *item : page().items)
        all.insert(item);
    setSelection(all);
}

void Canvas::updateHoverCursor(const QPointF &viewPoint)
{
    const int handle = hitHandle(viewPoint);
    if (handle == 8) {
        viewport()->setCursor(Qt::CrossCursor);
        return;
    }
    if (handle >= 0) {
        static const Qt::CursorShape shapes[8] = {
            Qt::SizeFDiagCursor, Qt::SizeVerCursor, Qt::SizeBDiagCursor, Qt::SizeHorCursor,
            Qt::SizeFDiagCursor, Qt::SizeVerCursor, Qt::SizeBDiagCursor, Qt::SizeHorCursor};
        viewport()->setCursor(shapes[handle]);
        return;
    }
    // 鼠标靠近可吸附锚点时变为十字形，可直接拉出连接线
    if (m_hoverAnchor >= 0) {
        viewport()->setCursor(Qt::CrossCursor);
        return;
    }
    if (m_tool == Tool::DrawShape) {
        viewport()->setCursor(Qt::CrossCursor);
        return;
    }
    viewport()->setCursor(Qt::ArrowCursor);
}
