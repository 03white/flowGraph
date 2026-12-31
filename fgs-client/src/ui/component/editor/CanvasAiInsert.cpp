#include "CanvasCommon.h"

bool Canvas::insertFlowchart(const flowchart::Spec &spec, QString *error, bool animate)
{
    if (spec.nodes.isEmpty()) {
        if (error)
            *error = QStringLiteral("流程图没有节点");
        return false;
    }
    if (m_editingItem)
        commitTextEditing();

    // 先按内容自然尺寸排版；空白页按内容自适应页面尺寸并居中，已有内容的页面
    // 将新流程图放置在现有内容下方（水平居中对齐），必要时扩展页面。
    const QSizeF currentSize = page().size;
    const bool pageWasEmpty = page().items.isEmpty() && page().connectors.isEmpty();
    flowchart::Layout layout = flowchart::layoutSpec(spec, QSizeF(0, 0));
    QRectF contentBounds;
    for (const flowchart::PositionedNode &node : layout.nodes) {
        contentBounds = contentBounds.isNull() ? node.rect : contentBounds.united(node.rect);
    }
    QSizeF targetSize = currentSize;
    double offsetX = 0.0;
    double offsetY = 0.0;
    if (pageWasEmpty) {
        const double minWidth = spec.leftToRight ? 980.0 : 760.0;
        const double minHeight = spec.leftToRight ? 560.0 : 620.0;
        targetSize = QSizeF(qMax(layout.requiredSize.width(), minWidth),
                            qMax(layout.requiredSize.height(), minHeight));
        offsetX = (targetSize.width() - layout.requiredSize.width()) / 2.0;
        offsetY = (targetSize.height() - layout.requiredSize.height()) / 2.0;
    } else {
        QRectF existingBounds;
        for (ShapeItem *existing : page().items) {
            const QRectF bounds = existing->boundingRect();
            existingBounds = existingBounds.isNull() ? bounds : existingBounds.united(bounds);
        }
        if (!existingBounds.isNull() && !contentBounds.isNull()) {
            const double gap = 80.0;
            const double desiredX = qMax(60.0, existingBounds.center().x() - contentBounds.width() / 2.0);
            const double desiredY = qMax(60.0, existingBounds.bottom() + gap);
            offsetX = desiredX - contentBounds.left();
            offsetY = desiredY - contentBounds.top();
            const double requiredW = qMax(layout.requiredSize.width(),
                                          desiredX + contentBounds.width() + 60.0);
            const double requiredH = qMax(layout.requiredSize.height(),
                                          desiredY + contentBounds.height() + 60.0);
            targetSize = QSizeF(qMax(currentSize.width(), requiredW),
                                qMax(currentSize.height(), requiredH));
        } else {
            targetSize = QSizeF(qMax(currentSize.width(), layout.requiredSize.width()),
                                qMax(currentSize.height(), layout.requiredSize.height()));
            offsetX = (targetSize.width() - layout.requiredSize.width()) / 2.0;
            offsetY = (targetSize.height() - layout.requiredSize.height()) / 2.0;
        }
    }
    const bool sizeChanged = targetSize != currentSize;
    if (sizeChanged) {
        if (pageWasEmpty) {
            resetPageSize(targetSize);
        } else {
            // 已有内容的页面不调用 resetPageSize（会清空撤销栈），直接扩展页面尺寸
            page().size = targetSize;
            updateScrollBars();
            emit pagesChanged();
        }
    }
    for (flowchart::PositionedNode &node : layout.nodes)
        node.rect.translate(offsetX, offsetY);

    QHash<QString, ShapeItem *> itemById;
    QVector<ShapeItem *> shapes;
    shapes.reserve(layout.nodes.size());
    for (const flowchart::PositionedNode &positioned : layout.nodes) {
        auto *item = new ShapeItem(positioned.kind, positioned.rect);
        const QString type = positioned.node.type;
        ShapeStyle style = item->style;
        style.shadow = false;
        style.lineWidth = 1.5;
        style.textColor = QColor(0x1F, 0x23, 0x29);
        style.textAlign = Qt::AlignCenter;
        QFont textFont = font();
        textFont.setPixelSize(14);
        style.textFont = textFont;
        style.textSize = 14;
        if (type == QLatin1String("start-end")) {
            style.fill = QColor(0xEA, 0xF2, 0xFF);
            style.stroke = QColor(0x4A, 0x7A, 0xF0);
            style.radius = positioned.rect.height() / 2.0;
        } else if (type == QLatin1String("decision")) {
            style.fill = QColor(0xFF, 0xF7, 0xE6);
            style.stroke = QColor(0xF0, 0xA0, 0x20);
            style.radius = 4.0;
        } else if (type == QLatin1String("io")) {
            style.fill = QColor(0xEA, 0xF7, 0xEF);
            style.stroke = QColor(0x2B, 0xA4, 0x71);
            style.radius = 4.0;
        } else if (type == QLatin1String("document")) {
            style.fill = QColor(0xF3, 0xEE, 0xFF);
            style.stroke = QColor(0x7B, 0x61, 0xFF);
            style.radius = 6.0;
        } else if (type == QLatin1String("database")) {
            style.fill = QColor(0xEA, 0xF4, 0xFF);
            style.stroke = QColor(0x3B, 0x7D, 0xD8);
            style.radius = 6.0;
        } else if (type == QLatin1String("ellipse")) {
            style.fill = QColor(0xF5, 0xF6, 0xF8);
            style.stroke = QColor(0x86, 0x90, 0x9C);
            style.radius = 12.0;
        } else {
            style.fill = QColor(0xFF, 0xFF, 0xFF);
            style.stroke = QColor(0xC9, 0xCD, 0xD4);
            style.radius = 8.0;
        }
        item->style = style;
        item->setText(positioned.node.label);
        itemById.insert(positioned.node.id, item);
        shapes.append(item);
    }

    QVector<Connector *> connectors;
    connectors.reserve(layout.edges.size());
    for (const flowchart::PositionedEdge &positioned : layout.edges) {
        ShapeItem *from = itemById.value(positioned.edge.from);
        ShapeItem *to = itemById.value(positioned.edge.to);
        if (!from || !to)
            continue;
        auto *connector = new Connector();
        connector->id = Connector::makeId();
        connector->from.itemId = from->id;
        connector->from.anchor = positioned.fromAnchor;
        connector->to.itemId = to->id;
        connector->to.anchor = positioned.toAnchor;
        connector->style.stroke = QColor(0x6B, 0x77, 0x8C);
        connector->style.lineWidth = 1.5;
        connector->style.lineStyle = Qt::SolidLine;
        connector->startArrow = int(ArrowStyle::None);
        connector->endArrow = int(ArrowStyle::Solid);
        connector->route = int(RouteStyle::Orthogonal);
        connector->label = positioned.edge.label;
        connector->labelBg = QColor(0xFF, 0xFF, 0xFF, 230);
        connectors.append(connector);
    }

    m_stack.push(new AddItemsCommand(&page(), shapes, connectors));

    m_selection.clear();
    if (!animate) {
        for (ShapeItem *shape : shapes)
            m_selection.insert(shape);
    }
    m_selectedConnector = nullptr;

    if (pageWasEmpty && !spec.title.trimmed().isEmpty())
        page().name = spec.title.trimmed().left(32);
    if (sizeChanged) {
        updateScrollBars();
        emit pagesChanged();
    }
    notifyCounts();
    setModified(true);
    if (animate)
        startAiReveal(shapes, connectors);
    emit notification(QStringLiteral("已插入 AI 流程图：%1 个节点，%2 条连线")
                          .arg(shapes.size())
                          .arg(connectors.size()));
    return true;
}

aiactions::Destruction Canvas::assessAiDestruction(const aiactions::Plan &plan) const
{
    QSet<QString> shapeIds;
    QSet<QString> connectorIds;
    for (const ShapeItem *item : page().items) {
        if (item)
            shapeIds.insert(item->id);
    }
    for (const Connector *connector : page().connectors) {
        if (connector)
            connectorIds.insert(connector->id);
    }
    return aiactions::assessDestruction(plan, shapeIds, connectorIds);
}

QString Canvas::aiCanvasContextJson() const
{
    auto colorStr = [](const QColor &c) {
        if (!c.isValid() || c.alpha() == 0)
            return QStringLiteral("none");
        return c.name(QColor::HexRgb);
    };
    QJsonObject root;
    const Page &p = page();
    QJsonObject pageObj;
    pageObj.insert(QStringLiteral("width"), p.size.width());
    pageObj.insert(QStringLiteral("height"), p.size.height());
    pageObj.insert(QStringLiteral("background"), colorStr(p.background));
    root.insert(QStringLiteral("page"), pageObj);

    QJsonArray shapes;
    for (const ShapeItem *item : p.items) {
        if (!item || item->hidden)
            continue;
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), item->id);
        obj.insert(QStringLiteral("shape"), shapes::typeName(item->kind));
        obj.insert(QStringLiteral("label"), item->text);
        obj.insert(QStringLiteral("x"), item->rect.x());
        obj.insert(QStringLiteral("y"), item->rect.y());
        obj.insert(QStringLiteral("width"), item->rect.width());
        obj.insert(QStringLiteral("height"), item->rect.height());
        if (std::abs(item->rotation) > 0.01)
            obj.insert(QStringLiteral("rotation"), item->rotation);
        obj.insert(QStringLiteral("fill"), item->style.filled ? colorStr(item->style.fill)
                                                              : QStringLiteral("none"));
        obj.insert(QStringLiteral("stroke"), colorStr(item->style.stroke));
        obj.insert(QStringLiteral("lineWidth"), item->style.lineWidth);
        obj.insert(QStringLiteral("radius"), item->style.radius);
        obj.insert(QStringLiteral("textColor"), colorStr(item->style.textColor));
        obj.insert(QStringLiteral("fontSize"), item->style.textSize);
        shapes.append(obj);
    }
    root.insert(QStringLiteral("shapes"), shapes);

    QJsonArray connectors;
    for (const Connector *connector : p.connectors) {
        if (!connector)
            continue;
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), connector->id);
        obj.insert(QStringLiteral("from"), connector->from.itemId);
        obj.insert(QStringLiteral("to"), connector->to.itemId);
        obj.insert(QStringLiteral("fromAnchor"), connector->from.anchor);
        obj.insert(QStringLiteral("toAnchor"), connector->to.anchor);
        obj.insert(QStringLiteral("label"), connector->label);
        obj.insert(QStringLiteral("route"), aiactions::routeName(connector->route));
        obj.insert(QStringLiteral("lineStyle"), aiactions::lineStyleName(connector->style.lineStyle));
        obj.insert(QStringLiteral("lineWidth"), connector->style.lineWidth);
        obj.insert(QStringLiteral("stroke"), colorStr(connector->style.stroke));
        obj.insert(QStringLiteral("startArrow"), aiactions::arrowName(connector->startArrow));
        obj.insert(QStringLiteral("endArrow"), aiactions::arrowName(connector->endArrow));
        connectors.append(obj);
    }
    root.insert(QStringLiteral("connectors"), connectors);
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact));
}

void Canvas::startAiReveal(const QVector<ShapeItem *> &shapes, const QVector<Connector *> &connectors)
{
    if (shapes.isEmpty() && connectors.isEmpty())
        return;
    m_aiShapeReveal.clear();
    m_aiConnectorReveal.clear();
    m_aiRevealClock.restart();
    qint64 cursor = 0;
    const qint64 shapeStagger = shapes.isEmpty() ? 0 : qBound<qint64>(qint64(28), qint64(1100) / shapes.size(), qint64(110));
    for (int i = 0; i < shapes.size(); ++i) {
        AiReveal reveal;
        reveal.startMs = cursor;
        reveal.duration = 420;
        m_aiShapeReveal.insert(shapes.at(i), reveal);
        cursor += shapeStagger;
    }
    cursor += 120;
    const qint64 connectorStagger = connectors.isEmpty() ? 0 : qBound<qint64>(qint64(24), qint64(900) / connectors.size(), qint64(90));
    for (int i = 0; i < connectors.size(); ++i) {
        AiReveal reveal;
        reveal.startMs = cursor;
        reveal.duration = (connectors.at(i)->route == int(RouteStyle::Straight)) ? 360 : 520;
        m_aiConnectorReveal.insert(connectors.at(i), reveal);
        cursor += connectorStagger;
    }
    m_aiRevealEndMs = cursor + 260;
    if (m_aiRevealTimer)
        m_aiRevealTimer->start();
    viewport()->update();
}

void Canvas::clearAiReveal()
{
    if (m_aiRevealTimer)
        m_aiRevealTimer->stop();
    m_aiShapeReveal.clear();
    m_aiConnectorReveal.clear();
    m_aiRevealClock.invalidate();
    m_aiRevealEndMs = 0;
    viewport()->update();
}
