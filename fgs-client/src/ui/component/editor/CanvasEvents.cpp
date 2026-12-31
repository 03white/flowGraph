#include "CanvasCommon.h"

void Canvas::resizeEvent(QResizeEvent *event)
{
    if (m_editingItem)
        commitTextEditing();
    QAbstractScrollArea::resizeEvent(event);
    const QSize vp = viewport()->size();
    if (!vp.isEmpty()) {
        if (!m_viewInitialized) {
            centerPage();
        } else if (!m_lastViewportSize.isEmpty() && vp != m_lastViewportSize) {
            m_viewOffset += QPointF((vp.width() - m_lastViewportSize.width()) / 2.0,
                                    (vp.height() - m_lastViewportSize.height()) / 2.0);
            m_lastViewportSize = vp;
            updateScrollBars();
            viewport()->update();
        } else {
            m_lastViewportSize = vp;
            updateScrollBars();
        }
    }
}

void Canvas::wheelEvent(QWheelEvent *event)
{
    if (m_editingItem)
        commitTextEditing();

    if (event->modifiers() & (Qt::ControlModifier | Qt::MetaModifier)) {
        const double factor = std::pow(kWheelZoomFactor, event->angleDelta().y());
        setZoom(m_zoom * factor, event->position());
        event->accept();
        return;
    }

    const QPoint pixel = event->pixelDelta();
    if (!pixel.isNull()) {
        panBy(QPointF(pixel.x(), pixel.y()));
        event->accept();
        return;
    }

    const QPoint angle = event->angleDelta();
    if (event->modifiers() & Qt::ShiftModifier) {
        const int delta = angle.y() != 0 ? angle.y() : angle.x();
        panBy(QPointF(delta, 0.0));
    } else {
        panBy(QPointF(angle.x(), angle.y()));
    }

    event->accept();
}

void Canvas::mousePressEvent(QMouseEvent *event)
{
    const bool panRequested = event->button() == Qt::MiddleButton
                              || (event->button() == Qt::LeftButton && m_spaceDown);
    if (panRequested) {
        if (m_editingItem)
            commitTextEditing();
        clearHover();
        m_panning = true;
        m_panLastPos = event->position();
        viewport()->setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }

    if (event->button() == Qt::RightButton) {
        m_rightPressed = true;
        m_rightDragged = false;
        m_suppressContextMenu = false;
        m_rightPressPos = event->position();
        m_panLastPos = event->position();
        event->accept();
        return;
    }

    if (event->button() != Qt::LeftButton) {
        QAbstractScrollArea::mousePressEvent(event);
        return;
    }

    setFocus(Qt::MouseFocusReason);

    const ViewTransform vt = viewTransform();
    const QPointF viewPoint = event->position();
    const QPointF world = vt.mapToWorld(viewPoint);

    // 绘制模式
    if (m_tool == Tool::DrawShape) {
        m_mode = Mode::Drawing;
        m_drawStart = world;
        m_drawPreview = QRectF(world, QSizeF(0, 0));
        event->accept();
        return;
    }

    // 连线模式：从图形锚点拖到另一个图形
    if (m_tool == Tool::DrawConnector) {
        clearHover();
        m_mode = Mode::DrawingConnector;
        m_connDraft = true;
        m_connCurrent = world;
        m_connHoverItem = nullptr;
        m_connHoverAnchor = -1;
        if (ShapeItem *source = page().hitTest(world, 3.0 / m_zoom)) {
            m_connFromItem = source;
            m_connFromAnchor = nearestAnchor(source, world);
        } else {
            m_connFromItem = nullptr;
            m_connFromAnchor = -1;
            m_connFromFree = world;
        }
        viewport()->update();
        event->accept();
        return;
    }

    // 控制点优先
    const int handle = hitHandle(viewPoint);
    if (handle >= 0) {
        ShapeItem *item = singleSelection();
        beginTransformCapture();
        m_primaryStartRect = item->rect;
        m_startCenter = item->rect.center();
        m_startRotation = item->rotation;
        m_pressWorld = world;
        if (handle == 8) {
            m_mode = Mode::Rotating;
            m_pressAngle = std::atan2(world.y() - m_startCenter.y(),
                                      world.x() - m_startCenter.x())
                           * 180.0 / M_PI;
        } else {
            m_mode = Mode::Resizing;
            m_activeHandle = handle;
        }
        event->accept();
        return;
    }

    // 点击选中图形四边的“＋”按钮：在该方向生成相邻同类图形并连线
    if (m_tool == Tool::Select && m_selection.size() == 1) {
        if (ShapeItem *single = singleSelection()) {
            if (!single->locked) {
                const QVector<QPointF> pluses = plusButtonViewPoints(single);
                for (int i = 0; i < pluses.size(); ++i) {
                    if (QLineF(pluses.at(i), viewPoint).length() <= 9.0) {
                        quickAddAdjacent(single, i);
                        event->accept();
                        return;
                    }
                }
            }
        }
    }

    // 悬停锚点直接拖出连接线（无需先点“连线”工具）
    if ((m_tool == Tool::Select || m_tool == Tool::DrawConnector) && m_hoverItem
        && m_hoverAnchor >= 0 && !m_hoverItem->hidden && !m_hoverItem->locked
        && !(event->modifiers() & (Qt::ControlModifier | Qt::MetaModifier))) {
        ShapeItem *source = m_hoverItem;
        const int anchor = m_hoverAnchor;
        startConnectorFromAnchor(source, anchor, world);
        event->accept();
        return;
    }

    // 选中正交折线时，拖动中段可调整拐点偏移
    if (m_selectedConnector
        && m_selectedConnector->route == int(RouteStyle::Orthogonal)) {
        const QPointF s = m_selectedConnector->startPoint(page());
        const QPointF e = m_selectedConnector->endPoint(page());
        const double dx = e.x() - s.x();
        const double dy = e.y() - s.y();
        const bool horizontalFirst = m_selectedConnector->from.attached()
                                         ? (m_selectedConnector->from.anchor == 1
                                            || m_selectedConnector->from.anchor == 3)
                                         : std::abs(dx) >= std::abs(dy);
        bool nearMiddle = false;
        if (std::abs(dx) >= 0.5 && std::abs(dy) >= 0.5) {
            const double tol = 8.0 / m_zoom;
            if (horizontalFirst) {
                const double midX = s.x() + dx / 2.0 + m_selectedConnector->bendOffset;
                nearMiddle = std::abs(world.x() - midX) <= tol
                             && world.y() >= std::min(s.y(), e.y()) - tol
                             && world.y() <= std::max(s.y(), e.y()) + tol;
            } else {
                const double midY = s.y() + dy / 2.0 + m_selectedConnector->bendOffset;
                nearMiddle = std::abs(world.y() - midY) <= tol
                             && world.x() >= std::min(s.x(), e.x()) - tol
                             && world.x() <= std::max(s.x(), e.x()) + tol;
            }
        }
        if (nearMiddle) {
            m_mode = Mode::AdjustBend;
            m_pressWorld = world;
            m_bendStartOffset = m_selectedConnector->bendOffset;
            m_bendLookBefore = SetConnectorStyleCommand::capture(m_selectedConnector);
            event->accept();
            return;
        }
    }

    // 命中图元
    ShapeItem *hit = page().hitTest(world, 3.0 / m_zoom);
    if (hit) {
        const bool additive = event->modifiers() & (Qt::ControlModifier | Qt::MetaModifier);
        if (additive)
            toggleSelected(hit);
        else if (!m_selection.contains(hit))
            selectOnly(hit);

        if (hit->locked) {
            event->accept();
            return;
        }

        beginTransformCapture();
        m_mode = Mode::Moving;
        m_pressWorld = world;
        m_startRects.clear();
        for (ShapeItem *item : m_selection) {
            if (!item->locked)
                m_startRects.insert(item, item->rect);
        }
        m_primaryStartRect = hit->rect;
        event->accept();
        return;
    }

    // 未命中图元时再检查连接线
    if (Connector *connector = page().hitTestConnector(world, 6.0 / m_zoom)) {
        selectConnector(connector);
        event->accept();
        return;
    }

    // 空白处：框选
    if (!(event->modifiers() & (Qt::ControlModifier | Qt::MetaModifier)))
        setSelection({});
    m_mode = Mode::RubberBand;
    m_rubberStart = world;
    m_rubberRect = QRectF(world, QSizeF(0, 0));
    event->accept();
}

void Canvas::mouseMoveEvent(QMouseEvent *event)
{
    if (m_panning) {
        const QPointF delta = event->position() - m_panLastPos;
        m_panLastPos = event->position();
        panBy(delta);
        event->accept();
        return;
    }

    if (m_rightPressed && (event->buttons() & Qt::RightButton)) {
        const QPointF pos = event->position();
        if (!m_rightDragged && (pos - m_rightPressPos).manhattanLength() >= 4.0) {
            if (m_editingItem)
                commitTextEditing();
            clearHover();
            m_rightDragged = true;
            m_suppressContextMenu = true;
            viewport()->setCursor(Qt::ClosedHandCursor);
        }
        if (m_rightDragged) {
            const QPointF delta = pos - m_panLastPos;
            m_panLastPos = pos;
            panBy(delta);
            event->accept();
            return;
        }
    }

    const ViewTransform vt = viewTransform();
    const QPointF world = vt.mapToWorld(event->position());

    switch (m_mode) {
    case Mode::Drawing:
        m_drawPreview = QRectF(m_drawStart, world).normalized();
        viewport()->update();
        break;

    case Mode::DrawingConnector: {
        m_connCurrent = world;
        ShapeItem *targetItem = nullptr;
        int targetAnchor = -1;
        if (findConnectorTarget(world, &targetItem, &targetAnchor)) {
            m_connHoverItem = targetItem;
            m_connHoverAnchor = targetAnchor;
        } else {
            m_connHoverItem = nullptr;
            m_connHoverAnchor = -1;
        }
        viewport()->update();
        break;
    }

    case Mode::Moving: {
        QPointF delta = world - m_pressWorld;
        m_guideXValid = false;
        m_guideYValid = false;

        if (!(event->modifiers() & Qt::AltModifier)) {
            const QRectF moved = m_primaryStartRect.translated(delta);
            const double threshold = 5.0 / m_zoom;

            // 智能辅助线：拖动框的左/中/右、上/中/下 吸附到其他图元的对应线
            auto findSnap = [&](bool horizontal, double *adjust, double *guide) -> bool {
                double movedVals[3];
                if (horizontal) {
                    movedVals[0] = moved.left();
                    movedVals[1] = moved.center().x();
                    movedVals[2] = moved.right();
                } else {
                    movedVals[0] = moved.top();
                    movedVals[1] = moved.center().y();
                    movedVals[2] = moved.bottom();
                }

                bool found = false;
                double best = threshold;
                for (ShapeItem *other : page().items) {
                    if (m_selection.contains(other))
                        continue;
                    const QRectF r = other->rect;
                    double otherVals[3];
                    if (horizontal) {
                        otherVals[0] = r.left();
                        otherVals[1] = r.center().x();
                        otherVals[2] = r.right();
                    } else {
                        otherVals[0] = r.top();
                        otherVals[1] = r.center().y();
                        otherVals[2] = r.bottom();
                    }
                    for (double mv : movedVals) {
                        for (double ov : otherVals) {
                            const double diff = ov - mv;
                            if (std::abs(diff) < best) {
                                best = std::abs(diff);
                                *adjust = diff;
                                *guide = ov;
                                found = true;
                            }
                        }
                    }
                }
                return found;
            };

            double adjustX = 0, adjustY = 0, guideX = 0, guideY = 0;
            if (findSnap(true, &adjustX, &guideX)) {
                delta.rx() += adjustX;
                m_guideX = guideX;
                m_guideXValid = true;
            } else if (page().hasSnap()) {
                const double snappedLeft = page().snapped(moved.left());
                delta.rx() += snappedLeft - moved.left();
            }

            if (findSnap(false, &adjustY, &guideY)) {
                delta.ry() += adjustY;
                m_guideY = guideY;
                m_guideYValid = true;
            } else if (page().hasSnap()) {
                const double snappedTop = page().snapped(moved.top());
                delta.ry() += snappedTop - moved.top();
            }
        }

        for (auto it = m_startRects.constBegin(); it != m_startRects.constEnd(); ++it)
            it.key()->rect = it.value().translated(delta);
        viewport()->update();
        break;
    }

    case Mode::Resizing: {
        ShapeItem *item = singleSelection();
        if (!item)
            break;

        // 把鼠标位置换算到"以起始中心为基准、未旋转"的局部坐标
        QTransform inverse;
        inverse.translate(m_startCenter.x(), m_startCenter.y());
        inverse.rotate(-m_startRotation);
        inverse.translate(-m_startCenter.x(), -m_startCenter.y());
        const QPointF local = inverse.map(world);

        QRectF r = m_primaryStartRect;
        switch (m_activeHandle) {
        case 0: r.setTopLeft(local); break;
        case 1: r.setTop(local.y()); break;
        case 2: r.setTopRight(local); break;
        case 3: r.setRight(local.x()); break;
        case 4: r.setBottomRight(local); break;
        case 5: r.setBottom(local.y()); break;
        case 6: r.setBottomLeft(local); break;
        case 7: r.setLeft(local.x()); break;
        default: break;
        }

        r = r.normalized();
        if (r.width() < kMinItemSize)
            r.setWidth(kMinItemSize);
        if (r.height() < kMinItemSize)
            r.setHeight(kMinItemSize);

        if (!(event->modifiers() & Qt::AltModifier))
            r = page().snappedRect(r);

        item->rect = r;
        viewport()->update();
        break;
    }

    case Mode::Rotating: {
        ShapeItem *item = singleSelection();
        if (!item)
            break;
        double angle = std::atan2(world.y() - m_startCenter.y(),
                                  world.x() - m_startCenter.x())
                       * 180.0 / M_PI;
        if (!(event->modifiers() & Qt::AltModifier))
            angle = std::round(angle / 15.0) * 15.0;
        item->rotation = std::fmod(m_startRotation + angle - m_pressAngle + 360.0, 360.0);
        viewport()->update();
        break;
    }

    case Mode::RubberBand:
        m_rubberRect = QRectF(m_rubberStart, world).normalized();
        viewport()->update();
        break;

    case Mode::DragGuideH:
        m_draftGuidePos = world.y();
        viewport()->update();
        break;

    case Mode::DragGuideV:
        m_draftGuidePos = world.x();
        viewport()->update();
        break;

    case Mode::AdjustBend: {
        if (!m_selectedConnector)
            break;
        const QPointF s = m_selectedConnector->startPoint(page());
        const QPointF e = m_selectedConnector->endPoint(page());
        const double dx = e.x() - s.x();
        const double dy = e.y() - s.y();
        const bool horizontalFirst = m_selectedConnector->from.attached()
                                         ? (m_selectedConnector->from.anchor == 1
                                            || m_selectedConnector->from.anchor == 3)
                                         : std::abs(dx) >= std::abs(dy);
        const QPointF delta = world - m_pressWorld;
        m_selectedConnector->bendOffset = m_bendStartOffset
                                          + (horizontalFirst ? delta.x() : delta.y());
        viewport()->update();
        break;
    }

    case Mode::Idle:
        updateHoverAt(event->position(), world);
        updateHoverCursor(event->position());
        break;
    }

    event->accept();
}

void Canvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::RightButton && m_rightPressed) {
        const bool dragged = m_rightDragged;
        m_rightPressed = false;
        m_rightDragged = false;
        if (dragged) {
            m_suppressContextMenu = true;
            viewport()->setCursor(m_spaceDown ? Qt::OpenHandCursor : Qt::ArrowCursor);
        }
        event->accept();
        return;
    }

    if (m_panning) {
        m_panning = false;
        viewport()->setCursor(m_spaceDown ? Qt::OpenHandCursor : Qt::ArrowCursor);
        event->accept();
        return;
    }

    if (m_mode == Mode::Drawing) {
        QRectF rect = m_drawPreview.normalized();
        if (rect.width() < 8 || rect.height() < 8) {
            const QSizeF size = defaultSize(m_drawKind);
            rect = QRectF(m_drawStart - QPointF(size.width() / 2, size.height() / 2), size);
        }
        rect = page().snappedRect(rect);

        auto *item = new ShapeItem(m_drawKind, rect);
        applyTextDefaults(item);
        m_stack.push(new AddItemsCommand(&page(), {item}, {}));
        setSelection({item});
        m_tool = Tool::Select;
        m_mode = Mode::Idle;
        m_drawPreview = QRectF();
        viewport()->setCursor(Qt::ArrowCursor);
        emit notification(QStringLiteral("已添加「%1」").arg(shapes::label(m_drawKind)));
        notifyCounts();
        event->accept();
        return;
    }

    if (m_mode == Mode::DrawingConnector) {
        finishConnector(viewTransform().mapToWorld(event->position()));
        event->accept();
        return;
    }

    if (m_mode == Mode::RubberBand) {
        const QVector<ShapeItem *> hits = page().itemsIntersecting(m_rubberRect);
        QSet<ShapeItem *> selection = (event->modifiers()
                                       & (Qt::ControlModifier | Qt::MetaModifier))
                                          ? m_selection
                                          : QSet<ShapeItem *>();
        for (ShapeItem *item : hits)
            selection.insert(item);
        setSelection(selection);
    }

    if (m_mode == Mode::Moving || m_mode == Mode::Resizing || m_mode == Mode::Rotating)
        pushTransformCommand();
    if (m_mode == Mode::AdjustBend && m_selectedConnector) {
        const auto after = SetConnectorStyleCommand::capture(m_selectedConnector);
        if (std::abs(after.bendOffset - m_bendLookBefore.bendOffset) > 0.01)
            m_stack.push(new SetConnectorStyleCommand(m_selectedConnector, m_bendLookBefore,
                                                      after));
        emit inspectorChanged();
    }
    if (m_mode == Mode::DragGuideH || m_mode == Mode::DragGuideV) {
        const bool horizontal = m_mode == Mode::DragGuideH;
        const double pos = horizontal ? m_draftGuidePos : m_draftGuidePos;
        if (horizontal)
            page().guidesH.append(pos);
        else
            page().guidesV.append(pos);
        m_draftGuideValid = false;
        setModified(true);
        emit inspectorChanged();
    }

    m_guideXValid = false;
    m_guideYValid = false;
    m_mode = Mode::Idle;
    m_activeHandle = -1;
    m_rubberRect = QRectF();
    m_startRects.clear();
    viewport()->update();
    event->accept();
}

void Canvas::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QAbstractScrollArea::mouseDoubleClickEvent(event);
        return;
    }

    const QPointF world = viewTransform().mapToWorld(event->position());
    if (ShapeItem *item = page().hitTest(world, 3.0 / m_zoom)) {
        if (item->locked) {
            emit notification(QStringLiteral("图元已锁定，无法编辑"));
            event->accept();
            return;
        }
        selectOnly(item);
        beginTextEditing(item);
        event->accept();
        return;
    }
    QAbstractScrollArea::mouseDoubleClickEvent(event);
}

void Canvas::leaveEvent(QEvent *event)
{
    clearHover();
    if (m_mode == Mode::Idle)
        viewport()->setCursor(m_tool == Tool::DrawShape ? Qt::CrossCursor : Qt::ArrowCursor);
    QAbstractScrollArea::leaveEvent(event);
}

void Canvas::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasFormat(QStringLiteral("application/x-flowgraph-shape")))
        event->acceptProposedAction();
}

void Canvas::dragMoveEvent(QDragMoveEvent *event)
{
    if (event->mimeData()->hasFormat(QStringLiteral("application/x-flowgraph-shape")))
        event->acceptProposedAction();
}

void Canvas::dropEvent(QDropEvent *event)
{
    event->acceptProposedAction();
}

void Canvas::finishConnector(const QPointF &worldPoint)
{
    Q_UNUSED(worldPoint)

    if (!m_connFromItem || !m_connHoverItem) {
        emit notification(QStringLiteral("连接线需要从一个图形连到另一个图形"));
    } else {
        auto *connector = new Connector();
        connector->from.itemId = m_connFromItem->id;
        connector->from.anchor = m_connFromAnchor;
        connector->to.itemId = m_connHoverItem->id;
        connector->to.anchor = m_connHoverAnchor;
        connector->style.stroke = QColor(0x4E, 0x59, 0x69);
        connector->style.lineWidth = m_connWidth;
        connector->style.lineStyle = m_connLineStyle;
        connector->startArrow = m_connStartArrow;
        connector->endArrow = m_connEndArrow;
        m_stack.push(new AddItemsCommand(&page(), {}, {connector}));
        selectConnector(connector);
        emit notification(QStringLiteral("已添加连接线（%1 → %2）")
                              .arg(m_connFromItem->id.left(4), m_connHoverItem->id.left(4)));
    }

    m_connDraft = false;
    m_connFromItem = nullptr;
    m_connHoverItem = nullptr;
    m_connHoverAnchor = -1;
    m_tool = Tool::Select;
    m_mode = Mode::Idle;
    viewport()->setCursor(Qt::ArrowCursor);
    viewport()->update();
}
