#include "CanvasCommon.h"

void Canvas::paintEvent(QPaintEvent *event)
{
    QPainter p(viewport());
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing
                     | QPainter::SmoothPixmapTransform, true);
    p.fillRect(event->rect(), kCanvasBg);

    const QRectF pageRect = pageRectInView();
    const QRectF viewportRect = QRectF(viewport()->rect());

    p.save();
    p.setClipRect(event->rect());

    if (pageRect.intersects(viewportRect.adjusted(-20, -20, 20, 20))) {
        // 页面纸张阴影：低透明度多层柔和投影，避免过重的灰黑边
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0x1F, 0x23, 0x29, 3));
        for (int i = 7; i >= 1; --i) {
            const QRectF r = pageRect.adjusted(-i * 0.8, -i * 0.8 + 1.0,
                                               i * 0.8, i * 0.8 + 2.0);
            p.drawRoundedRect(r, 3.5, 3.5);
        }

        p.setBrush(page().background);
        p.setPen(Qt::NoPen);
        p.drawRect(pageRect);

        if (page().gridVisible)
            drawGrid(p, pageRect);
    }

    paintItems(p);

    if (pageRect.intersects(viewportRect.adjusted(-20, -20, 20, 20))) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(kPageBorder, 1));
        p.drawRect(pageRect);
    }

    p.restore();

    paintHoverAnchors(p);
    paintConnectorSelection(p);
    paintSelection(p);
    paintRubberBand(p);
    paintDrawPreview(p);
    paintConnectorDraft(p);
    paintGuides(p);
}


void Canvas::drawGrid(QPainter &painter, const QRectF &pageRect)
{
    const double step = page().gridSize * m_zoom;
    if (step < kGridMinPixels)
        return;

    painter.save();
    painter.setClipRect(pageRect);

    QPen minor(kGridColor);
    minor.setWidth(1);
    minor.setCosmetic(true);
    QPen major(kGridMajorColor);
    major.setWidth(1);
    major.setCosmetic(true);

    const int cols = int(std::ceil(page().size.width() / page().gridSize));
    const int rows = int(std::ceil(page().size.height() / page().gridSize));
    const QRectF vis = QRectF(viewport()->rect()).intersected(pageRect);

    for (int i = 1; i < cols; ++i) {
        const double x = pageRect.left() + i * step;
        if (x < vis.left() || x > vis.right())
            continue;
        painter.setPen(i % kGridMajorStep == 0 ? major : minor);
        const double px = std::round(x) + 0.5;
        painter.drawLine(QLineF(px, vis.top(), px, vis.bottom()));
    }
    for (int j = 1; j < rows; ++j) {
        const double y = pageRect.top() + j * step;
        if (y < vis.top() || y > vis.bottom())
            continue;
        painter.setPen(j % kGridMajorStep == 0 ? major : minor);
        const double py = std::round(y) + 0.5;
        painter.drawLine(QLineF(vis.left(), py, vis.right(), py));
    }

    painter.restore();
}

void Canvas::paintItems(QPainter &painter)
{
    if (page().items.isEmpty() && page().connectors.isEmpty())
        return;

    const ViewTransform vt = viewTransform();
    const QRectF visibleWorld = vt.toWorld().mapRect(QRectF(viewport()->rect()));

    painter.save();
    painter.setTransform(vt.toView(), true);

    const qint64 revealNow = m_aiRevealClock.isValid() ? m_aiRevealClock.elapsed() : -1;
    const bool flowAnim = m_flowAnimEnabled && m_flowAnimClock.isValid();
    const qreal flowPhase =
        flowAnim ? qreal(m_flowAnimClock.elapsed() % 1800) / 1800.0 : 0.0;

    // 连接线统一绘制在图元下方
    for (int ci = 0; ci < page().connectors.size(); ++ci) {
        Connector *connector = page().connectors.at(ci);
        if (!connector->boundingRect(page()).intersects(visibleWorld))
            continue;
        if (revealNow >= 0 && m_aiConnectorReveal.contains(connector)) {
            const AiReveal reveal = m_aiConnectorReveal.value(connector);
            if (revealNow < reveal.startMs)
                continue;
            const qreal raw = reveal.duration > 0
                                  ? qBound(0.0, qreal(revealNow - reveal.startMs) / reveal.duration, 1.0)
                                  : 1.0;
            if (raw < 1.0) {
                const qreal eased = 1.0 - std::pow(1.0 - raw, 3.0);
                paintAiConnectorProgress(painter, connector, eased);
                continue;
            }
        }
        connector->paint(&painter, page());
        if (flowAnim)
            paintConnectorFlow(painter, connector, flowPhase, ci);
    }

    for (int si = 0; si < page().items.size(); ++si) {
        ShapeItem *item = page().items.at(si);
        if (item->hidden)
            continue;
        if (!item->boundingRect().intersects(visibleWorld))
            continue;
        if (revealNow >= 0 && m_aiShapeReveal.contains(item)) {
            const AiReveal reveal = m_aiShapeReveal.value(item);
            if (revealNow < reveal.startMs)
                continue;
            const qreal raw = reveal.duration > 0
                                  ? qBound(0.0, qreal(revealNow - reveal.startMs) / reveal.duration, 1.0)
                                  : 1.0;
            if (raw < 1.0) {
                const qreal eased = 1.0 - std::pow(1.0 - raw, 3.0);
                painter.save();
                painter.setOpacity(eased);
                const QPointF center = item->rect.center();
                const qreal scale = 0.80 + 0.20 * eased;
                painter.translate(center);
                painter.scale(scale, scale);
                painter.translate(-center);
                item->paint(&painter, false);
                painter.restore();
                continue;
            }
        }
        item->paint(&painter, item != m_editingItem);
    }

    // 超出页面范围的图元用橙色虚线边界提示，但保留显示不裁剪
    const QRectF pageBounds(QPointF(0, 0), page().size);
    for (ShapeItem *item : page().items) {
        if (item->hidden)
            continue;
        const QRectF b = item->boundingRect();
        if (pageBounds.contains(b))
            continue;
        QPen hintPen(QColor(0xE6, 0x7E, 0x25, 190), 1.2 / m_zoom);
        hintPen.setStyle(Qt::DashLine);
        painter.setPen(hintPen);
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(b.adjusted(-2 / m_zoom, -2 / m_zoom, 2 / m_zoom, 2 / m_zoom));
    }
    painter.restore();
}

void Canvas::paintSelection(QPainter &painter)
{
    if (m_selection.isEmpty())
        return;

    const ViewTransform vt = viewTransform();
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    ShapeItem *item = singleSelection();
    if (item) {
        QPolygonF viewOutline;
        for (const QPointF &p : item->outline())
            viewOutline << vt.mapToView(p);

        QPen outlinePen(kAccent, 1.4);
        outlinePen.setStyle(Qt::DashLine); // UX-02：选中框使用虚线
        painter.setPen(outlinePen);
        painter.setBrush(Qt::NoBrush);
        painter.drawPolygon(viewOutline);

        const QPointF rotateView = vt.mapToView(rotateHandleWorld(item));
        const QPointF topCenter = vt.mapToView(
            item->localToWorld().map(QPointF(item->rect.center().x(), item->rect.top())));
        painter.setPen(QPen(kAccent, 1.2));
        painter.drawLine(topCenter, rotateView);
        painter.setBrush(Qt::white);
        painter.drawEllipse(rotateView, 4.5, 4.5);

        const QVector<QPointF> handles = handlePointsWorld(item);
        for (const QPointF &world : handles) {
            const QPointF view = vt.mapToView(world);
            const QRectF box(view.x() - kHandleSize / 2, view.y() - kHandleSize / 2,
                             kHandleSize, kHandleSize);
            painter.setPen(QPen(kAccent, 1.2));
            painter.setBrush(Qt::white);
            painter.drawRect(box);
        }

        // 选中图形四边外侧的“＋”快捷生成按钮
        if (!item->locked) {
            const QVector<QPointF> pluses = plusButtonViewPoints(item);
            for (const QPointF &view : pluses) {
                painter.setPen(QPen(kAccent, 1.2));
                painter.setBrush(Qt::white);
                painter.drawEllipse(view, 7.0, 7.0);
                painter.setPen(QPen(kAccent, 1.6));
                painter.drawLine(QPointF(view.x() - 3.5, view.y()), QPointF(view.x() + 3.5, view.y()));
                painter.drawLine(QPointF(view.x(), view.y() - 3.5), QPointF(view.x(), view.y() + 3.5));
            }
        }
    } else {
        QRectF bounds;
        for (ShapeItem *selected : m_selection)
            bounds = bounds.isNull() ? selected->boundingRect() : bounds.united(selected->boundingRect());

        QPen pen(kAccent, 1.2);
        pen.setStyle(Qt::DashLine);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(QRectF(vt.mapToView(bounds.topLeft()),
                                QSizeF(bounds.width() * m_zoom, bounds.height() * m_zoom)));
    }

    painter.restore();
}

void Canvas::paintRubberBand(QPainter &painter)
{
    if (m_mode != Mode::RubberBand || m_rubberRect.isNull())
        return;

    const ViewTransform vt = viewTransform();
    const QRectF viewRect = QRectF(vt.mapToView(m_rubberRect.topLeft()),
                                   QSizeF(m_rubberRect.width() * m_zoom, m_rubberRect.height() * m_zoom));

    QPen pen(kAccent, 1.0);
    pen.setStyle(Qt::DashLine);
    painter.setPen(pen);
    painter.setBrush(QColor(0x36, 0x68, 0xD8, 24));
    painter.drawRect(viewRect);
}

void Canvas::paintDrawPreview(QPainter &painter)
{
    if (m_mode != Mode::Drawing)
        return;

    const ViewTransform vt = viewTransform();
    QRectF world = m_drawPreview.normalized();
    if (world.width() < 2 || world.height() < 2)
        world = QRectF(m_drawStart, QSizeF(0, 0));

    QPen pen(kAccent, 1.0);
    pen.setStyle(Qt::DashLine);
    painter.setPen(pen);
    painter.setBrush(QColor(0x36, 0x68, 0xD8, 18));
    painter.drawRect(QRectF(vt.mapToView(world.topLeft()),
                            QSizeF(world.width() * m_zoom, world.height() * m_zoom)));
}

// ---------------------------------------------------------------- 选择

void Canvas::paintConnectorSelection(QPainter &painter)
{
    if (!m_selectedConnector)
        return;

    const ViewTransform vt = viewTransform();
    const QPointF a = vt.mapToView(m_selectedConnector->startPoint(page()));
    const QPointF b = vt.mapToView(m_selectedConnector->endPoint(page()));

    QColor halo = kAccent;
    halo.setAlpha(60);
    QPen pen(halo, 5.0);
    pen.setStyle(Qt::DashLine);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter.save();
    painter.setTransform(vt.toView(), true);
    painter.setPen(pen);
    painter.drawPath(m_selectedConnector->path(page()));
    painter.restore();

    painter.setPen(QPen(kAccent, 1.6));
    painter.setBrush(Qt::white);
    painter.drawEllipse(a, 3.6, 3.6);
    painter.drawEllipse(b, 3.6, 3.6);

    if (m_selectedConnector->route == int(RouteStyle::Orthogonal)) {
        const QPointF mid = m_selectedConnector->labelAnchor(page());
        const QPointF viewMid = vt.mapToView(mid);
        painter.setPen(QPen(kAccent, 1.4));
        painter.setBrush(Qt::white);
        painter.drawRect(QRectF(viewMid.x() - 4, viewMid.y() - 4, 8, 8));
    }
}

void Canvas::paintHoverAnchors(QPainter &painter)
{
    if (m_mode != Mode::Idle || !m_hoverItem)
        return;
    if (!page().items.contains(m_hoverItem) || m_hoverItem->hidden || m_hoverItem->locked)
        return;
    if (m_tool != Tool::Select && m_tool != Tool::DrawConnector)
        return;

    const ViewTransform vt = viewTransform();
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    for (int i = 0; i < 4; ++i) {
        const QPointF view = vt.mapToView(m_hoverItem->anchor(i));
        const bool active = i == m_hoverAnchor;
        if (active) {
            painter.setPen(QPen(Qt::white, 1.0));
            painter.setBrush(kAccent);
            painter.drawEllipse(view, 6.0, 6.0);
            painter.setPen(Qt::NoPen);
            painter.setBrush(Qt::white);
            painter.drawEllipse(view, 2.0, 2.0);
        } else {
            painter.setPen(QPen(kAccent, 1.4));
            painter.setBrush(Qt::white);
            painter.drawEllipse(view, 3.5, 3.5);
        }
    }
    painter.restore();
}

void Canvas::paintConnectorDraft(QPainter &painter)
{
    if (m_mode != Mode::DrawingConnector)
        return;

    const ViewTransform vt = viewTransform();
    const QPointF startWorld = m_connFromItem ? m_connFromItem->anchor(m_connFromAnchor)
                                              : m_connFromFree;
    const QPointF endWorld = (m_connHoverItem && m_connHoverAnchor >= 0)
                                 ? m_connHoverItem->anchor(m_connHoverAnchor)
                                 : m_connCurrent;

    // 实时预览使用与正式连接线相同的正交路由算法
    Connector draft;
    if (m_connFromItem && m_connFromAnchor >= 0) {
        draft.from.itemId = m_connFromItem->id;
        draft.from.anchor = m_connFromAnchor;
    } else {
        draft.from.freePos = m_connFromFree;
    }
    if (m_connHoverItem && m_connHoverAnchor >= 0) {
        draft.to.itemId = m_connHoverItem->id;
        draft.to.anchor = m_connHoverAnchor;
    } else {
        draft.to.freePos = m_connCurrent;
    }
    draft.route = int(RouteStyle::Orthogonal);
    draft.style.stroke = kAccent;
    draft.style.lineWidth = 1.4;
    draft.style.lineStyle = Qt::DashLine;
    draft.startArrow = 0;
    draft.endArrow = 0;

    painter.save();
    QPen draftPen(kAccent, 1.4);
    draftPen.setCosmetic(true);
    draftPen.setStyle(Qt::DashLine);
    painter.setPen(draftPen);
    painter.setBrush(Qt::NoBrush);
    painter.setTransform(vt.toView(), true);
    painter.drawPath(draft.path(page()));
    painter.restore();

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(QPen(kAccent, 1.2));
    painter.setBrush(Qt::white);
    painter.drawEllipse(vt.mapToView(startWorld), 3.4, 3.4);
    painter.setBrush(kAccent);
    painter.drawEllipse(vt.mapToView(endWorld), 3.0, 3.0);

    if (m_connHoverItem) {
        for (int i = 0; i < 4; ++i) {
            const QPointF view = vt.mapToView(m_connHoverItem->anchor(i));
            const bool active = i == m_connHoverAnchor;
            painter.setPen(QPen(kAccent, 1.2));
            painter.setBrush(active ? QBrush(kAccent) : QBrush(Qt::white));
            painter.drawEllipse(view, active ? 5.0 : 3.4, active ? 5.0 : 3.4);
        }
    }
    painter.restore();
}

void Canvas::paintConnectorFlow(QPainter &painter, const Connector *connector, qreal phase,
                                int index)
{
    if (!connector)
        return;
    const QPainterPath routePath = connector->path(page());
    if (routePath.length() < 8.0)
        return;
    const qreal stagger = std::fmod(double(index) * 0.17, 1.0);
    const qreal radius = std::max(3.2, connector->style.lineWidth * 1.9);
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    for (int k = 0; k < 2; ++k) {
        const qreal t = std::fmod(phase + stagger + qreal(k) * 0.5, 1.0);
        const qreal fade = qBound(0.0, std::min(t / 0.10, (1.0 - t) / 0.10), 1.0);
        if (fade <= 0.01)
            continue;
        const QPointF pt = routePath.pointAtPercent(0.03 + t * 0.94);
        painter.setOpacity(fade);
        painter.setBrush(QColor(0x22, 0xC5, 0x5E));
        painter.drawEllipse(pt, radius, radius);
    }
    painter.restore();
}

void Canvas::paintAiConnectorProgress(QPainter &painter, Connector *connector, qreal progress)
{
    if (!connector)
        return;
    const QPainterPath fullPath = connector->path(page());
    if (fullPath.elementCount() < 2) {
        connector->paint(&painter, page());
        return;
    }
    const qreal p = qBound(0.0, progress, 1.0);
    QPainterPath partial;
    partial.moveTo(fullPath.pointAtPercent(0.0));
    const int samples = qMax(2, int(std::ceil(80.0 * p)));
    for (int i = 1; i <= samples; ++i)
        partial.lineTo(fullPath.pointAtPercent(p * qreal(i) / samples));
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    QPen glow(QColor(0x4A, 0x7A, 0xF0, 70), connector->style.lineWidth + 5.0);
    glow.setCapStyle(Qt::RoundCap);
    glow.setJoinStyle(Qt::RoundJoin);
    painter.setPen(glow);
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(partial);

    QPen pen(connector->style.stroke, connector->style.lineWidth);
    pen.setStyle(connector->style.lineStyle);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter.setPen(pen);
    painter.drawPath(partial);

    if (p < 1.0) {
        const QPointF tip = fullPath.pointAtPercent(p);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0x36, 0x68, 0xD8, 90));
        painter.drawEllipse(tip, 8.0, 8.0);
        painter.setBrush(QColor(0x36, 0x68, 0xD8));
        painter.drawEllipse(tip, 3.5, 3.5);
    }
    painter.restore();
}

void Canvas::paintGuides(QPainter &painter)
{
    const ViewTransform vt = viewTransform();
    painter.save();

    // 用户从标尺拖出的参考线
    QPen guidePen(QColor(0x14, 0xC9, 0xC9, 200), 1.0);
    guidePen.setStyle(Qt::DashLine);
    painter.setPen(guidePen);
    for (double x : page().guidesV) {
        const qreal vx = vt.mapToView(QPointF(x, 0)).x();
        painter.drawLine(QPointF(vx, 0), QPointF(vx, viewport()->height()));
    }
    for (double y : page().guidesH) {
        const qreal vy = vt.mapToView(QPointF(0, y)).y();
        painter.drawLine(QPointF(0, vy), QPointF(viewport()->width(), vy));
    }
    if (m_draftGuideValid) {
        QPen draftPen(QColor(0x36, 0x68, 0xD8), 1.2, Qt::SolidLine);
        painter.setPen(draftPen);
        if (m_draftGuideHorizontal) {
            const qreal vy = vt.mapToView(QPointF(0, m_draftGuidePos)).y();
            painter.drawLine(QPointF(0, vy), QPointF(viewport()->width(), vy));
        } else {
            const qreal vx = vt.mapToView(QPointF(m_draftGuidePos, 0)).x();
            painter.drawLine(QPointF(vx, 0), QPointF(vx, viewport()->height()));
        }
    }

    if (m_guideXValid || m_guideYValid) {
        QPen pen(QColor(0x36, 0x68, 0xD8, 170), 1.0);
        pen.setStyle(Qt::DashLine);
        painter.setPen(pen);
        if (m_guideXValid) {
            const qreal x = vt.mapToView(QPointF(m_guideX, 0)).x();
            painter.drawLine(QPointF(x, 0), QPointF(x, viewport()->height()));
        }
        if (m_guideYValid) {
            const qreal y = vt.mapToView(QPointF(0, m_guideY)).y();
            painter.drawLine(QPointF(0, y), QPointF(viewport()->width(), y));
        }
    }
    painter.restore();
}
