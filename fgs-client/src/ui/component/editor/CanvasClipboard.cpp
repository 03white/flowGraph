#include "CanvasCommon.h"

void Canvas::deleteSelection()
{
    QVector<ShapeItem *> shapes;
    QVector<Connector *> connectors;

    if (m_selectedConnector)
        connectors.append(m_selectedConnector);

    for (ShapeItem *item : page().items) {
        if (m_selection.contains(item) && !item->locked)
            shapes.append(item);
    }

    // 删除图形时连带删除挂在它上面的连接线
    for (ShapeItem *item : shapes) {
        for (Connector *connector : page().connectorsOf(item->id)) {
            if (!connectors.contains(connector))
                connectors.append(connector);
        }
    }

    if (shapes.isEmpty() && connectors.isEmpty()) {
        emit notification(QStringLiteral("请先选中可删除的图元（锁定的图元无法删除）"));
        return;
    }

    m_stack.push(new RemoveItemsCommand(&page(), shapes, connectors));
    clearHover();
    m_selection.clear();
    m_selectedConnector = nullptr;

    emit notification(QStringLiteral("已删除 %1 个对象").arg(shapes.size() + connectors.size()));
    notifyCounts();
}

void Canvas::copySelection()
{
    if (m_selection.isEmpty()) {
        if (m_selectedConnector)
            emit notification(QStringLiteral("连接线暂不支持复制"));
        return;
    }

    qDeleteAll(m_clipboard);
    m_clipboard.clear();
    qDeleteAll(m_clipboardConnectors);
    m_clipboardConnectors.clear();
    m_clipboardSourceIds.clear();

    QSet<QString> selectedIds;
    for (ShapeItem *item : page().items) {
        if (m_selection.contains(item)) {
            m_clipboard.append(item->clone());
            m_clipboardSourceIds.append(item->id);
            selectedIds.insert(item->id);
        }
    }
    for (Connector *connector : page().connectors) {
        if (selectedIds.contains(connector->from.itemId)
            && selectedIds.contains(connector->to.itemId)) {
            m_clipboardConnectors.append(connector->clone());
        }
    }
    emit notification(QStringLiteral("已复制 %1 个图元").arg(m_clipboard.size()));
}

void Canvas::cutSelection()
{
    if (m_selection.isEmpty())
        return;
    copySelection();
    deleteSelection();
}

void Canvas::pasteClipboard()
{
    if (m_clipboard.isEmpty()) {
        emit notification(QStringLiteral("剪贴板为空"));
        return;
    }

    QVector<ShapeItem *> pasted;
    pasted.reserve(m_clipboard.size());
    QHash<QString, QString> idMap;
    QHash<QString, QString> groupMap;
    for (int i = 0; i < m_clipboard.size(); ++i) {
        ShapeItem *item = m_clipboard.at(i)->clone();
        item->rect.translate(20, 20);
        item->locked = false;
        if (!item->groupId.isEmpty()) {
            if (!groupMap.contains(item->groupId))
                groupMap.insert(item->groupId,
                                QStringLiteral("g-") + ShapeItem::makeId());
            item->groupId = groupMap.value(item->groupId);
        }
        const QString oldId = i < m_clipboardSourceIds.size() ? m_clipboardSourceIds.at(i)
                                                              : QString();
        if (!oldId.isEmpty())
            idMap.insert(oldId, item->id);
        pasted.append(item);
    }

    QVector<Connector *> pastedConnectors;
    for (Connector *source : m_clipboardConnectors) {
        Connector *connector = source->clone();
        connector->id = Connector::makeId();
        if (connector->from.attached()) {
            if (!idMap.contains(connector->from.itemId))
                continue;
            connector->from.itemId = idMap.value(connector->from.itemId);
        } else {
            connector->from.freePos += QPointF(20, 20);
        }
        if (connector->to.attached()) {
            if (!idMap.contains(connector->to.itemId))
                continue;
            connector->to.itemId = idMap.value(connector->to.itemId);
        } else {
            connector->to.freePos += QPointF(20, 20);
        }
        pastedConnectors.append(connector);
    }

    m_stack.push(new AddItemsCommand(&page(), pasted, pastedConnectors));

    QSet<ShapeItem *> selection;
    for (ShapeItem *item : pasted)
        selection.insert(item);
    setSelection(selection);
    emit itemCountChanged(page().items.size());
    emit notification(QStringLiteral("已粘贴 %1 个图元").arg(pasted.size()));
    viewport()->update();
}

void Canvas::duplicateSelection()
{
    if (m_selection.isEmpty())
        return;

    QVector<ShapeItem *> copies;
    QHash<QString, QString> idMap;
    QHash<QString, QString> groupMap;
    QSet<QString> selectedIds;
    for (ShapeItem *source : page().items) {
        if (!m_selection.contains(source))
            continue;
        selectedIds.insert(source->id);
        ShapeItem *item = source->clone();
        item->rect.translate(20, 20);
        item->locked = false;
        if (!item->groupId.isEmpty()) {
            if (!groupMap.contains(item->groupId))
                groupMap.insert(item->groupId,
                                QStringLiteral("g-") + ShapeItem::makeId());
            item->groupId = groupMap.value(item->groupId);
        }
        idMap.insert(source->id, item->id);
        copies.append(item);
    }

    QVector<Connector *> copiesConnectors;
    for (Connector *source : page().connectors) {
        if (!selectedIds.contains(source->from.itemId)
            || !selectedIds.contains(source->to.itemId))
            continue;
        Connector *connector = source->clone();
        connector->id = Connector::makeId();
        connector->from.itemId = idMap.value(connector->from.itemId);
        connector->to.itemId = idMap.value(connector->to.itemId);
        copiesConnectors.append(connector);
    }

    m_stack.push(new AddItemsCommand(&page(), copies, copiesConnectors));

    QSet<ShapeItem *> selection;
    for (ShapeItem *item : copies)
        selection.insert(item);
    setSelection(selection);
    emit itemCountChanged(page().items.size());
    emit inspectorChanged();
    viewport()->update();
}

void Canvas::showAllHidden()
{
    QVector<ShapeItem *> items;
    QVector<ItemFlagsCommand::Flags> before, after;
    for (ShapeItem *item : page().items) {
        if (!item->hidden)
            continue;
        items.append(item);
        before.append({item->locked, true, item->groupId});
        after.append({item->locked, false, item->groupId});
    }
    if (items.isEmpty()) {
        emit notification(QStringLiteral("没有隐藏的图元"));
        return;
    }
    m_stack.push(new ItemFlagsCommand(items, before, after, QStringLiteral("显示全部隐藏图元")));
    notifyInspector();
}

void Canvas::raiseSelection()
{
    if (m_selection.isEmpty())
        return;
    const QVector<ShapeItem *> before = page().items;
    for (int i = page().items.size() - 1; i >= 0; --i) {
        if (m_selection.contains(page().items.at(i)))
            page().raiseOne(page().items.at(i));
    }
    if (page().items != before)
        m_stack.push(new OrderCommand(&page(), before, page().items));
    viewport()->update();
}

void Canvas::lowerSelection()
{
    if (m_selection.isEmpty())
        return;
    const QVector<ShapeItem *> before = page().items;
    for (ShapeItem *item : page().items) {
        if (m_selection.contains(item))
            page().lowerOne(item);
    }
    if (page().items != before)
        m_stack.push(new OrderCommand(&page(), before, page().items));
    viewport()->update();
}

void Canvas::bringSelectionToFront()
{
    if (m_selection.isEmpty())
        return;
    const QVector<ShapeItem *> before = page().items;
    for (ShapeItem *item : m_selection)
        page().bringToFront(item);
    if (page().items != before)
        m_stack.push(new OrderCommand(&page(), before, page().items));
    viewport()->update();
}

void Canvas::sendSelectionToBack()
{
    if (m_selection.isEmpty())
        return;
    const QVector<ShapeItem *> before = page().items;
    QVector<ShapeItem *> ordered;
    for (ShapeItem *item : page().items) {
        if (m_selection.contains(item))
            ordered.append(item);
    }
    for (ShapeItem *item : ordered)
        page().sendToBack(item);
    if (page().items != before)
        m_stack.push(new OrderCommand(&page(), before, page().items));
    viewport()->update();
}

void Canvas::nudgeSelection(const QPointF &delta)
{
    if (m_selection.isEmpty())
        return;

    QVector<ShapeItem *> items;
    for (ShapeItem *item : page().items) {
        if (m_selection.contains(item))
            items.append(item);
    }

    const QVector<ItemGeometry> before = captureGeometryOf(items);
    for (ShapeItem *item : items)
        item->rect.translate(delta);
    const QVector<ItemGeometry> after = captureGeometryOf(items);

    m_stack.push(new TransformCommand(&page(), items, before, after, true));
    viewport()->update();
}

// ---------------------------------------------------------------- 事件
