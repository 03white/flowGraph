#include "CanvasCommon.h"

QVector<ItemGeometry> Canvas::captureGeometryOf(const QVector<ShapeItem *> &items) const
{
    QVector<ItemGeometry> result;
    result.reserve(items.size());
    for (ShapeItem *item : items)
        result.append(captureGeometry(item));
    return result;
}

void Canvas::beginTransformCapture()
{
    m_transformItems.clear();
    for (ShapeItem *item : page().items) {
        if (m_selection.contains(item))
            m_transformItems.append(item);
    }
    m_transformBefore = captureGeometryOf(m_transformItems);
}

void Canvas::pushTransformCommand(bool mergeable)
{
    if (m_transformItems.isEmpty())
        return;

    const QVector<ItemGeometry> after = captureGeometryOf(m_transformItems);
    bool changed = false;
    for (int i = 0; i < after.size(); ++i) {
        if (!sameGeometry(m_transformBefore.at(i), after.at(i))) {
            changed = true;
            break;
        }
    }

    if (changed) {
        m_stack.push(new TransformCommand(&page(), m_transformItems,
                                         m_transformBefore, after, mergeable));
    }

    m_transformItems.clear();
    m_transformBefore.clear();
}

void Canvas::pruneSelection()
{
    QSet<ShapeItem *> valid;
    for (ShapeItem *item : m_selection) {
        if (page().items.contains(item))
            valid.insert(item);
    }
    m_selection = valid;

    if (m_selectedConnector && !page().connectors.contains(m_selectedConnector))
        m_selectedConnector = nullptr;

    notifyCounts();
}

void Canvas::applyToSelectedShapes(const std::function<void(ShapeStyle &)> &mutate)
{
    QVector<ShapeItem *> items;
    for (ShapeItem *item : page().items) {
        if (m_selection.contains(item) && !item->locked)
            items.append(item);
    }
    if (items.isEmpty())
        return;

    QVector<ShapeStyle> before;
    QVector<ShapeStyle> after;
    before.reserve(items.size());
    after.reserve(items.size());
    for (ShapeItem *item : items) {
        before.append(item->style);
        ShapeStyle style = item->style;
        mutate(style);
        after.append(style);
    }

    m_stack.push(new SetShapeStyleCommand(items, before, after));
    notifyInspector();
}

void Canvas::applyToSelectedConnector(
    const std::function<void(SetConnectorStyleCommand::Look &)> &mutate)
{
    if (!m_selectedConnector)
        return;
    const auto before = SetConnectorStyleCommand::capture(m_selectedConnector);
    auto after = before;
    mutate(after);
    m_stack.push(new SetConnectorStyleCommand(m_selectedConnector, before, after));
    notifyInspector();
}

QVector<ShapeItem *> Canvas::selectedShapes() const
{
    QVector<ShapeItem *> result;
    for (ShapeItem *item : page().items) {
        if (m_selection.contains(item))
            result.append(item);
    }
    return result;
}

void Canvas::setSelectedGeometry(const QRectF &rect)
{
    if (m_selection.isEmpty())
        return;
    QVector<ShapeItem *> items;
    for (ShapeItem *item : page().items) {
        if (m_selection.contains(item) && !item->locked)
            items.append(item);
    }
    if (items.isEmpty())
        return;
    const QVector<ItemGeometry> before = captureGeometryOf(items);
    if (items.size() == 1) {
        QRectF r = rect.normalized();
        if (r.width() < kMinItemSize)
            r.setWidth(kMinItemSize);
        if (r.height() < kMinItemSize)
            r.setHeight(kMinItemSize);
        items.first()->rect = r;
    } else {
        ShapeItem *primary = singleSelection();
        if (!primary)
            return;
        const QRectF oldRect = primary->rect;
        if (oldRect.width() <= 1e-6 || oldRect.height() <= 1e-6)
            return;
        const double dx = rect.left() - oldRect.left();
        const double dy = rect.top() - oldRect.top();
        const double sx = rect.width() / oldRect.width();
        const double sy = rect.height() / oldRect.height();
        for (ShapeItem *item : items) {
            QRectF r = item->rect;
            r.moveLeft(oldRect.left() + (r.left() - oldRect.left()) * sx + dx);
            r.moveTop(oldRect.top() + (r.top() - oldRect.top()) * sy + dy);
            r.setWidth(std::max(kMinItemSize, r.width() * sx));
            r.setHeight(std::max(kMinItemSize, r.height() * sy));
            item->rect = r;
        }
    }
    const QVector<ItemGeometry> after = captureGeometryOf(items);
    bool changed = false;
    for (int i = 0; i < after.size(); ++i) {
        if (!sameGeometry(before.at(i), after.at(i))) {
            changed = true;
            break;
        }
    }
    if (changed)
        m_stack.push(new TransformCommand(&page(), items, before, after));
    notifyInspector();
}

void Canvas::setSelectedRotation(double degrees)
{
    if (m_selection.isEmpty())
        return;
    QVector<ShapeItem *> items;
    for (ShapeItem *item : page().items) {
        if (m_selection.contains(item) && !item->locked)
            items.append(item);
    }
    if (items.isEmpty())
        return;
    const QVector<ItemGeometry> before = captureGeometryOf(items);
    double normalized = std::fmod(degrees, 360.0);
    if (normalized < 0)
        normalized += 360.0;
    for (ShapeItem *item : items)
        item->rotation = normalized;
    const QVector<ItemGeometry> after = captureGeometryOf(items);
    m_stack.push(new TransformCommand(&page(), items, before, after));
    notifyInspector();
}

void Canvas::setSelectedFill(const QColor &color)
{
    if (!color.isValid())
        return;
    applyToSelectedShapes([&color](ShapeStyle &style) {
        style.fill = color;
        style.filled = color.alpha() > 0;
    });
}

void Canvas::setSelectedStroke(const QColor &color)
{
    if (!color.isValid())
        return;
    applyToSelectedShapes([&color](ShapeStyle &style) { style.stroke = color; });
}

void Canvas::setSelectedShapeLineWidth(double width)
{
    applyToSelectedShapes([width](ShapeStyle &style) {
        style.lineWidth = std::clamp(width, 0.2, 40.0);
    });
}

void Canvas::setSelectedShapeLineStyle(Qt::PenStyle style)
{
    applyToSelectedShapes([style](ShapeStyle &s) { s.lineStyle = style; });
}

void Canvas::setSelectedFilled(bool filled)
{
    applyToSelectedShapes([filled](ShapeStyle &style) { style.filled = filled; });
}

void Canvas::setSelectedRadius(double radius)
{
    applyToSelectedShapes([radius](ShapeStyle &style) {
        style.radius = std::clamp(radius, 0.0, 200.0);
    });
}

void Canvas::setSelectedShadow(bool on)
{
    applyToSelectedShapes([on](ShapeStyle &style) { style.shadow = on; });
}

void Canvas::setSelectedLocked(bool locked)
{
    QVector<ShapeItem *> items = selectedShapes();
    if (items.isEmpty())
        return;
    QVector<ItemFlagsCommand::Flags> before, after;
    for (ShapeItem *item : items) {
        before.append({item->locked, item->hidden, item->groupId});
        after.append({locked, item->hidden, item->groupId});
    }
    m_stack.push(new ItemFlagsCommand(items, before, after,
                                      locked ? QStringLiteral("锁定图元")
                                             : QStringLiteral("解锁图元")));
    notifyInspector();
}

void Canvas::setSelectedHidden(bool hidden)
{
    QVector<ShapeItem *> items = selectedShapes();
    if (items.isEmpty())
        return;
    QVector<ItemFlagsCommand::Flags> before, after;
    for (ShapeItem *item : items) {
        before.append({item->locked, item->hidden, item->groupId});
        after.append({item->locked, hidden, item->groupId});
    }
    m_stack.push(new ItemFlagsCommand(items, before, after,
                                      hidden ? QStringLiteral("隐藏图元")
                                             : QStringLiteral("显示图元")));
    if (hidden) {
        m_selection.clear();
        emit selectionChanged(selectionCount());
    }
    notifyInspector();
}

void Canvas::groupSelection()
{
    QVector<ShapeItem *> items = selectedShapes();
    if (items.size() < 2) {
        emit notification(QStringLiteral("请选中至少两个图形再组合"));
        return;
    }
    const QString groupId = QStringLiteral("g-") + ShapeItem::makeId();
    QVector<ItemFlagsCommand::Flags> before, after;
    for (ShapeItem *item : items) {
        before.append({item->locked, item->hidden, item->groupId});
        after.append({item->locked, item->hidden, groupId});
    }
    m_stack.push(new ItemFlagsCommand(items, before, after, QStringLiteral("组合")));
    notifyInspector();
    emit notification(QStringLiteral("已组合 %1 个图形").arg(items.size()));
}

void Canvas::ungroupSelection()
{
    QVector<ShapeItem *> items = selectedShapes();
    bool any = false;
    for (ShapeItem *item : items) {
        if (!item->groupId.isEmpty()) {
            any = true;
            break;
        }
    }
    if (!any) {
        emit notification(QStringLiteral("请选中已组合的图形"));
        return;
    }
    QVector<ItemFlagsCommand::Flags> before, after;
    for (ShapeItem *item : items) {
        before.append({item->locked, item->hidden, item->groupId});
        after.append({item->locked, item->hidden, QString()});
    }
    m_stack.push(new ItemFlagsCommand(items, before, after, QStringLiteral("取消组合")));
    notifyInspector();
    emit notification(QStringLiteral("已取消组合"));
}

void Canvas::setSelectedTextContent(const QString &text)
{
    ShapeItem *item = singleSelection();
    if (!item || item->locked)
        return;
    if (item->text != text) {
        m_stack.push(new SetTextCommand(item, item->text, text));
        emit textCountChanged(textCharCount());
        notifyInspector();
    }
}

void Canvas::setConnectorStroke(const QColor &color)
{
    if (!color.isValid())
        return;
    applyToSelectedConnector([&color](SetConnectorStyleCommand::Look &look) {
        look.style.stroke = color;
    });
}

void Canvas::setConnectorRoute(int route)
{
    applyToSelectedConnector([route](SetConnectorStyleCommand::Look &look) {
        look.route = std::clamp(route, 0, 2);
    });
}

void Canvas::setConnectorLabel(const QString &label)
{
    applyToSelectedConnector([&label](SetConnectorStyleCommand::Look &look) {
        look.label = label;
    });
}

void Canvas::setConnectorLabelBg(const QColor &color)
{
    if (!color.isValid())
        return;
    applyToSelectedConnector([&color](SetConnectorStyleCommand::Look &look) {
        look.labelBg = color;
    });
}

void Canvas::undo()
{
    if (!m_stack.canUndo())
        return;
    clearAiReveal();
    clearHover();
    m_stack.undo();
    m_doc.setCurrentIndex(m_doc.currentIndex());
    pruneSelection();
    emit pagesChanged();
    emit currentPageChanged(m_doc.currentIndex());
    emit inspectorChanged();
    updateScrollBars();
    emit notification(QStringLiteral("已撤销"));
}

void Canvas::redo()
{
    if (!m_stack.canRedo())
        return;
    clearAiReveal();
    clearHover();
    m_stack.redo();
    m_doc.setCurrentIndex(m_doc.currentIndex());
    pruneSelection();
    emit pagesChanged();
    emit currentPageChanged(m_doc.currentIndex());
    emit inspectorChanged();
    updateScrollBars();
    emit notification(QStringLiteral("已重做"));
}

void Canvas::setCurrentPage(int index)
{
    if (index < 0 || index >= m_doc.pageCount() || index == m_doc.currentIndex())
        return;
    if (m_editingItem)
        commitTextEditing();
    clearHover();
    m_pageViews.insert(m_doc.currentIndex(), {m_zoom, m_viewOffset, m_viewInitialized});
    m_doc.setCurrentIndex(index);
    m_selection.clear();
    m_selectedConnector = nullptr;
    if (m_pageViews.contains(index) && m_pageViews.value(index).valid) {
        const PageViewState state = m_pageViews.value(index);
        m_zoom = state.zoom;
        m_viewOffset = state.viewOffset;
        m_viewInitialized = true;
        updateScrollBars();
        emit zoomChanged(m_zoom);
    } else {
        centerPage();
    }
    notifyCounts();
    emit currentPageChanged(m_doc.currentIndex());
    viewport()->update();
}

void Canvas::addPage()
{
    auto *p = new Page();
    p->name = m_doc.uniquePageName();
    // 新页继承当前页的页面设置
    p->size = page().size;
    p->background = page().background;
    p->gridSize = page().gridSize;
    p->gridVisible = page().gridVisible;
    p->snapToGrid = page().snapToGrid;

    const int index = m_doc.pageCount();
    m_stack.push(new AddPageCommand(&m_doc, p, index));
    m_doc.setCurrentIndex(index);

    m_selection.clear();
    m_selectedConnector = nullptr;
    updateScrollBars();
    notifyCounts();
    emit pagesChanged();
    emit currentPageChanged(index);
    emit notification(QStringLiteral("已新建页面「%1」").arg(p->name));
}

void Canvas::duplicateCurrentPage()
{
    if (m_editingItem)
        commitTextEditing();

    const QJsonObject json = DocumentIO::pageToJson(page());
    auto *copy = new Page();
    QString error;
    if (!DocumentIO::pageFromJson(json, copy, &error)) {
        delete copy;
        return;
    }
    copy->name = m_doc.uniquePageName();

    const int index = m_doc.pageCount();
    m_stack.push(new AddPageCommand(&m_doc, copy, index));
    m_doc.setCurrentIndex(index);

    m_selection.clear();
    m_selectedConnector = nullptr;
    updateScrollBars();
    notifyCounts();
    emit pagesChanged();
    emit currentPageChanged(index);
    emit notification(QStringLiteral("已复制为「%1」").arg(copy->name));
}

void Canvas::removePage(int index)
{
    if (m_doc.pageCount() <= 1) {
        emit notification(QStringLiteral("至少保留一个页面"));
        return;
    }
    if (index < 0 || index >= m_doc.pageCount())
        return;
    if (m_editingItem)
        commitTextEditing();

    m_stack.push(new RemovePageCommand(&m_doc, index));
    m_doc.setCurrentIndex(std::min(index, m_doc.pageCount() - 1));

    m_selection.clear();
    m_selectedConnector = nullptr;
    updateScrollBars();
    notifyCounts();
    emit pagesChanged();
    emit currentPageChanged(m_doc.currentIndex());
    emit notification(QStringLiteral("已删除页面"));
    setModified(true);
}

void Canvas::renamePage(int index, const QString &name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || m_doc.pageName(index) == trimmed)
        return;
    m_stack.push(new RenamePageCommand(&m_doc, index, m_doc.pageName(index), trimmed));
    emit pagesChanged();
    emit inspectorChanged();
    setModified(true);
}

void Canvas::movePage(int from, int to)
{
    if (from < 0 || to < 0 || from >= m_doc.pageCount() || to >= m_doc.pageCount()
        || from == to)
        return;
    m_stack.push(new MovePageCommand(&m_doc, from, to));
    emit pagesChanged();
    emit currentPageChanged(m_doc.currentIndex());
    emit inspectorChanged();
}

void Canvas::beginShapeTool(shapes::Kind kind)
{
    clearHover();
    m_tool = Tool::DrawShape;
    m_drawKind = kind;
    viewport()->setCursor(Qt::CrossCursor);
    emit notification(QStringLiteral("在画布上拖拽绘制「%1」").arg(shapes::label(kind)));
}

void Canvas::beginConnectorTool()
{
    m_tool = Tool::DrawConnector;
    viewport()->setCursor(Qt::CrossCursor);
    emit notification(QStringLiteral("从一个图形拖到另一个图形创建连接线"));
}

void Canvas::setConnectorLineWidth(double width)
{
    m_connWidth = width;
    applyToSelectedConnector([width](SetConnectorStyleCommand::Look &look) {
        look.style.lineWidth = std::clamp(width, 0.2, 40.0);
    });
}

void Canvas::setConnectorLineStyle(Qt::PenStyle style)
{
    m_connLineStyle = style;
    applyToSelectedConnector([style](SetConnectorStyleCommand::Look &look) {
        look.style.lineStyle = style;
    });
}

void Canvas::setConnectorArrows(int startStyle, int endStyle)
{
    m_connStartArrow = startStyle;
    m_connEndArrow = endStyle;
    applyToSelectedConnector([startStyle, endStyle](SetConnectorStyleCommand::Look &look) {
        look.startArrow = startStyle;
        look.endArrow = endStyle;
    });
}

void Canvas::cancelTool()
{
    clearHover();
    m_tool = Tool::Select;
    m_mode = Mode::Idle;
    m_drawPreview = QRectF();
    m_rubberRect = QRectF();
    m_connDraft = false;
    m_connFromItem = nullptr;
    m_connHoverItem = nullptr;
    m_connHoverAnchor = -1;
    viewport()->setCursor(Qt::ArrowCursor);
    viewport()->update();
}

// ---------------------------------------------------------------- 增删改
