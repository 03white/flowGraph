#include "CanvasCommon.h"

bool Canvas::applyAiActions(const aiactions::Plan &plan, QString *error, bool animate)
{
    if (plan.actions.isEmpty()) {
        if (error)
            *error = QStringLiteral("没有可执行的画布指令");
        return false;
    }
    if (m_editingItem)
        commitTextEditing();
    clearAiReveal();
    const bool pageWasEmpty = page().items.isEmpty() && page().connectors.isEmpty();

    auto colorFromJson = [](const QJsonValue &value, const QColor &fallback, bool *explicitNone = nullptr) {
        if (explicitNone)
            *explicitNone = false;
        if (!value.isString())
            return fallback;
        const QString text = value.toString().trimmed();
        if (text.isEmpty())
            return fallback;
        if (text.compare(QLatin1String("none"), Qt::CaseInsensitive) == 0
            || text.compare(QLatin1String("transparent"), Qt::CaseInsensitive) == 0) {
            if (explicitNone)
                *explicitNone = true;
            return QColor(0, 0, 0, 0);
        }
        const QColor color(text);
        return color.isValid() ? color : fallback;
    };

    auto mutateShapeStyleFromJson = [&](ShapeStyle &style, const QJsonObject &obj) {
        if (obj.contains(QStringLiteral("fill"))) {
            bool none = false;
            const QColor c = colorFromJson(obj.value(QStringLiteral("fill")), style.fill, &none);
            if (none) {
                style.filled = false;
            } else {
                style.fill = c;
                style.filled = true;
            }
        }
        if (obj.contains(QStringLiteral("filled")))
            style.filled = obj.value(QStringLiteral("filled")).toBool(style.filled);
        if (obj.contains(QStringLiteral("stroke"))) {
            const QColor c = colorFromJson(obj.value(QStringLiteral("stroke")), style.stroke);
            style.stroke = c;
        }
        if (obj.contains(QStringLiteral("lineWidth")))
            style.lineWidth = std::clamp(obj.value(QStringLiteral("lineWidth")).toDouble(style.lineWidth),
                                         0.2, 20.0);
        if (obj.contains(QStringLiteral("lineStyle")))
            style.lineStyle = aiactions::lineStyleFromName(
                obj.value(QStringLiteral("lineStyle")).toString(), style.lineStyle);
        if (obj.contains(QStringLiteral("radius")))
            style.radius = std::clamp(obj.value(QStringLiteral("radius")).toDouble(style.radius),
                                      0.0, 200.0);
        if (obj.contains(QStringLiteral("shadow")))
            style.shadow = obj.value(QStringLiteral("shadow")).toBool(style.shadow);
        if (obj.contains(QStringLiteral("textColor")))
            style.textColor = colorFromJson(obj.value(QStringLiteral("textColor")), style.textColor);
        else if (obj.contains(QStringLiteral("fontColor")))
            style.textColor = colorFromJson(obj.value(QStringLiteral("fontColor")), style.textColor);
        if (obj.contains(QStringLiteral("fontSize"))) {
            const int size = std::clamp(obj.value(QStringLiteral("fontSize")).toInt(style.textSize),
                                        6, 96);
            style.textSize = size;
            if (!style.textFont.family().isEmpty())
                style.textFont.setPixelSize(size);
        }
        if (obj.contains(QStringLiteral("bold")))
            style.textFont.setBold(obj.value(QStringLiteral("bold")).toBool(false));
        if (obj.contains(QStringLiteral("italic")))
            style.textFont.setItalic(obj.value(QStringLiteral("italic")).toBool(false));
        if (obj.contains(QStringLiteral("textAlign"))) {
            const QString align = obj.value(QStringLiteral("textAlign")).toString().toLower();
            if (align == QLatin1String("left"))
                style.textAlign = Qt::AlignLeft | Qt::AlignVCenter;
            else if (align == QLatin1String("right"))
                style.textAlign = Qt::AlignRight | Qt::AlignVCenter;
            else
                style.textAlign = Qt::AlignCenter;
        }
    };

    auto applyRectFields = [](const QJsonObject &obj, QRectF &rect) {
        double x = rect.x();
        double y = rect.y();
        double w = rect.width();
        double h = rect.height();
        if (obj.contains(QStringLiteral("x")))
            x = obj.value(QStringLiteral("x")).toDouble(x);
        if (obj.contains(QStringLiteral("y")))
            y = obj.value(QStringLiteral("y")).toDouble(y);
        if (obj.contains(QStringLiteral("width")))
            w = std::max(kMinItemSize, obj.value(QStringLiteral("width")).toDouble(w));
        if (obj.contains(QStringLiteral("height")))
            h = std::max(kMinItemSize, obj.value(QStringLiteral("height")).toDouble(h));
        rect = QRectF(x, y, w, h);
    };

    QVector<Command *> commands;
    QVector<ShapeItem *> newShapes;
    QVector<Connector *> newConnectors;
    QVector<ShapeItem *> autoShapes;
    QHash<QString, ShapeItem *> localShapes;
    QHash<QString, Connector *> localConnectors;
    QSet<ShapeItem *> touchedShapes;
    Connector *touchedConnector = nullptr;
    bool pageExpanded = false;
    bool hasClearAction = false;

    for (ShapeItem *item : page().items)
        localShapes.insert(item->id, item);
    for (Connector *connector : page().connectors)
        localConnectors.insert(connector->id, connector);

    auto applyCommandNow = [&](Command *command) {
        if (!command)
            return;
        command->redo();
        commands.append(command);
    };

    auto makeDefaultStyle = [&](ShapeStyle &style) {
        style.shadow = false;
        style.lineWidth = std::max(style.lineWidth, 1.4);
        style.textAlign = Qt::AlignCenter;
        QFont textFont = font();
        textFont.setPixelSize(14);
        style.textFont = textFont;
        style.textSize = 14;
    };

    // 第一遍：创建所有 add_shape，先完成自动摆放，供后续 add_connector 计算锚点
    int localCounter = 0;
    for (const aiactions::Action &action : plan.actions) {
        if (action.op != aiactions::Op::AddShape)
            continue;
        const QJsonObject &obj = action.data;
        QString shapeName = obj.value(QStringLiteral("shape")).toString();
        if (shapeName.isEmpty())
            shapeName = obj.value(QStringLiteral("type")).toString();
        const shapes::Kind kind = aiactions::shapeKindFromName(shapeName);
        QSizeF size = defaultSize(kind);
        if (obj.contains(QStringLiteral("width")))
            size.setWidth(std::max(kMinItemSize, obj.value(QStringLiteral("width")).toDouble(size.width())));
        if (obj.contains(QStringLiteral("height")))
            size.setHeight(std::max(kMinItemSize, obj.value(QStringLiteral("height")).toDouble(size.height())));
        if (kind == shapes::Kind::Ellipse && !obj.contains(QStringLiteral("width"))
            && !obj.contains(QStringLiteral("height"))) {
            size = QSizeF(140, 140);
        }
        auto *item = new ShapeItem(kind, QRectF(QPointF(0, 0), size));
        QString label = obj.value(QStringLiteral("label")).toString();
        if (label.isEmpty())
            label = obj.value(QStringLiteral("text")).toString();
        if (label.isEmpty() && kind == shapes::Kind::Ellipse)
            label = QStringLiteral("圆");
        item->setText(label);
        ShapeStyle style = item->style;
        makeDefaultStyle(style);
        if (kind == shapes::Kind::Rect || kind == shapes::Kind::RoundRect)
            style.fill = QColor(0xFF, 0xFF, 0xFF);
        mutateShapeStyleFromJson(style, obj);
        item->style = style;
        if (obj.contains(QStringLiteral("rotation")))
            item->rotation = obj.value(QStringLiteral("rotation")).toDouble(0.0);

        const bool hasPos = obj.contains(QStringLiteral("x")) && obj.contains(QStringLiteral("y"));
        if (hasPos)
            item->rect.moveTopLeft(QPointF(obj.value(QStringLiteral("x")).toDouble(),
                                           obj.value(QStringLiteral("y")).toDouble()));
        else
            autoShapes.append(item);

        QString localId = action.id;
        if (localId.isEmpty())
            localId = QStringLiteral("ai_%1").arg(++localCounter);
        localShapes.insert(localId, item);
        newShapes.append(item);
    }

    if (!autoShapes.isEmpty()) {
        QRectF existingBounds;
        for (ShapeItem *existing : page().items) {
            if (existing->hidden)
                continue;
            const QRectF b = existing->boundingRect();
            existingBounds = existingBounds.isNull() ? b : existingBounds.united(b);
        }
        const double pageW = page().size.width();
        const double pageH = page().size.height();
        const double gap = 60.0;
        double rowWidth = gap * double(std::max(0, int(autoShapes.size()) - 1));
        double maxHeight = 0.0;
        for (ShapeItem *item : autoShapes) {
            rowWidth += item->rect.width();
            maxHeight = std::max(maxHeight, item->rect.height());
        }
        const double startX = rowWidth <= pageW - 80.0
                                  ? std::max(40.0, (pageW - rowWidth) / 2.0)
                                  : 60.0;
        double y = existingBounds.isNull()
                       ? std::max(60.0, (pageH - maxHeight) / 2.0)
                       : existingBounds.bottom() + 80.0;
        double x = startX;
        double rowHeight = 0.0;
        for (ShapeItem *item : autoShapes) {
            if (x > startX && x + item->rect.width() > pageW - 60.0) {
                x = startX;
                y += rowHeight + gap;
                rowHeight = 0.0;
            }
            item->rect.moveTopLeft(QPointF(x, y));
            x += item->rect.width() + gap;
            rowHeight = std::max(rowHeight, item->rect.height());
        }
    }

    auto autoAnchorsFor = [](const ShapeItem *from, const ShapeItem *to, int *fromAnchor, int *toAnchor) {
        const QPointF delta = to->rect.center() - from->rect.center();
        if (std::abs(delta.x()) > std::abs(delta.y()) * 1.05) {
            *fromAnchor = delta.x() >= 0 ? 1 : 3;
            *toAnchor = delta.x() >= 0 ? 3 : 1;
        } else if (delta.y() >= 0) {
            *fromAnchor = 2;
            *toAnchor = 0;
        } else {
            *fromAnchor = 0;
            *toAnchor = 2;
        }
    };

    auto mutateConnectorFromJson = [&](SetConnectorStyleCommand::Look &look, const QJsonObject &obj) {
        if (obj.contains(QStringLiteral("route")))
            look.route = aiactions::routeFromName(obj.value(QStringLiteral("route")).toString(), look.route);
        if (obj.contains(QStringLiteral("lineWidth")))
            look.style.lineWidth = std::clamp(obj.value(QStringLiteral("lineWidth")).toDouble(look.style.lineWidth),
                                              0.2, 20.0);
        if (obj.contains(QStringLiteral("lineStyle")))
            look.style.lineStyle = aiactions::lineStyleFromName(
                obj.value(QStringLiteral("lineStyle")).toString(), look.style.lineStyle);
        if (obj.contains(QStringLiteral("stroke")))
            look.style.stroke = colorFromJson(obj.value(QStringLiteral("stroke")), look.style.stroke);
        if (obj.contains(QStringLiteral("color")))
            look.style.stroke = colorFromJson(obj.value(QStringLiteral("color")), look.style.stroke);
        if (obj.contains(QStringLiteral("startArrow")))
            look.startArrow = aiactions::arrowFromName(obj.value(QStringLiteral("startArrow")).toString(),
                                                       look.startArrow);
        if (obj.contains(QStringLiteral("endArrow")))
            look.endArrow = aiactions::arrowFromName(obj.value(QStringLiteral("endArrow")).toString(),
                                                     look.endArrow);
        if (obj.contains(QStringLiteral("label")) || obj.contains(QStringLiteral("text")))
            look.label = obj.contains(QStringLiteral("label"))
                             ? obj.value(QStringLiteral("label")).toString()
                             : obj.value(QStringLiteral("text")).toString();
        if (obj.contains(QStringLiteral("labelBg")))
            look.labelBg = colorFromJson(obj.value(QStringLiteral("labelBg")), look.labelBg);
        if (obj.contains(QStringLiteral("bendOffset")))
            look.bendOffset = obj.value(QStringLiteral("bendOffset")).toDouble(look.bendOffset);
    };

    // 第二遍：按指令顺序处理更新/删除/连线/清空
    for (const aiactions::Action &action : plan.actions) {
        const QJsonObject &obj = action.data;
        switch (action.op) {
        case aiactions::Op::AddShape:
            break;
        case aiactions::Op::UpdateShape: {
            ShapeItem *item = localShapes.value(action.id, nullptr);
            if (!item)
                break;
            if (newShapes.contains(item)) {
                ShapeStyle style = item->style;
                mutateShapeStyleFromJson(style, obj);
                item->style = style;
                if (obj.contains(QStringLiteral("label")) || obj.contains(QStringLiteral("text"))) {
                    const QString label = obj.contains(QStringLiteral("label"))
                                              ? obj.value(QStringLiteral("label")).toString()
                                              : obj.value(QStringLiteral("text")).toString();
                    item->setText(label);
                }
                QRectF rect = item->rect;
                applyRectFields(obj, rect);
                item->rect = rect;
                if (obj.contains(QStringLiteral("rotation")))
                    item->rotation = obj.value(QStringLiteral("rotation")).toDouble(item->rotation);
            } else {
                ShapeStyle beforeStyle = item->style;
                ShapeStyle afterStyle = beforeStyle;
                mutateShapeStyleFromJson(afterStyle, obj);
                const bool styleKeys = obj.contains(QStringLiteral("fill"))
                                       || obj.contains(QStringLiteral("filled"))
                                       || obj.contains(QStringLiteral("stroke"))
                                       || obj.contains(QStringLiteral("lineWidth"))
                                       || obj.contains(QStringLiteral("lineStyle"))
                                       || obj.contains(QStringLiteral("radius"))
                                       || obj.contains(QStringLiteral("shadow"))
                                       || obj.contains(QStringLiteral("textColor"))
                                       || obj.contains(QStringLiteral("fontColor"))
                                       || obj.contains(QStringLiteral("fontSize"))
                                       || obj.contains(QStringLiteral("bold"))
                                       || obj.contains(QStringLiteral("italic"))
                                       || obj.contains(QStringLiteral("textAlign"));
                if (styleKeys)
                    applyCommandNow(new SetShapeStyleCommand({item}, {beforeStyle}, {afterStyle}));
                if (obj.contains(QStringLiteral("label")) || obj.contains(QStringLiteral("text"))) {
                    const QString label = obj.contains(QStringLiteral("label"))
                                              ? obj.value(QStringLiteral("label")).toString()
                                              : obj.value(QStringLiteral("text")).toString();
                    if (label != item->text)
                        applyCommandNow(new SetTextCommand(item, item->text, label));
                }
                const bool geometryKeys = obj.contains(QStringLiteral("x"))
                                          || obj.contains(QStringLiteral("y"))
                                          || obj.contains(QStringLiteral("width"))
                                          || obj.contains(QStringLiteral("height"))
                                          || obj.contains(QStringLiteral("rotation"));
                if (geometryKeys) {
                    const ItemGeometry before = captureGeometry(item);
                    QRectF rect = item->rect;
                    applyRectFields(obj, rect);
                    item->rect = rect;
                    if (obj.contains(QStringLiteral("rotation")))
                        item->rotation = obj.value(QStringLiteral("rotation")).toDouble(item->rotation);
                    const ItemGeometry after = captureGeometry(item);
                    if (!sameGeometry(before, after)) {
                        auto *cmd = new TransformCommand(&page(), {item}, {before}, {after}, false);
                        // 上面已直接修改，TransformCommand::redo 会再应用一次相同结果
                        applyCommandNow(cmd);
                    }
                }
            }
            touchedShapes.insert(item);
            break;
        }
        case aiactions::Op::AddConnector: {
            const QString fromId = obj.value(QStringLiteral("from")).toVariant().toString().trimmed();
            const QString toId = obj.value(QStringLiteral("to")).toVariant().toString().trimmed();
            ShapeItem *from = localShapes.value(fromId, nullptr);
            ShapeItem *to = localShapes.value(toId, nullptr);
            if (!from || !to || from == to)
                break;
            auto *connector = new Connector();
            connector->id = Connector::makeId();
            connector->from.itemId = from->id;
            connector->to.itemId = to->id;
            int fromAnchor = -1;
            int toAnchor = -1;
            autoAnchorsFor(from, to, &fromAnchor, &toAnchor);
            connector->from.anchor = aiactions::anchorFromName(
                obj.value(QStringLiteral("fromAnchor")).toVariant().toString(), fromAnchor);
            connector->to.anchor = aiactions::anchorFromName(
                obj.value(QStringLiteral("toAnchor")).toVariant().toString(), toAnchor);
            connector->style.stroke = QColor(0x4E, 0x59, 0x69);
            connector->style.lineWidth = 1.5;
            connector->style.lineStyle = Qt::SolidLine;
            connector->style.textColor = QColor(0x1F, 0x23, 0x29);
            connector->startArrow = int(ArrowStyle::None);
            connector->endArrow = int(ArrowStyle::Solid);
            connector->route = int(RouteStyle::Orthogonal);
            connector->label = obj.value(QStringLiteral("label")).toString();
            SetConnectorStyleCommand::Look look = SetConnectorStyleCommand::capture(connector);
            mutateConnectorFromJson(look, obj);
            connector->style = look.style;
            connector->startArrow = look.startArrow;
            connector->endArrow = look.endArrow;
            connector->route = look.route;
            connector->bendOffset = look.bendOffset;
            connector->label = look.label;
            connector->labelBg = look.labelBg;
            QString localId = action.id;
            if (localId.isEmpty())
                localId = QStringLiteral("ai_conn_%1").arg(++localCounter);
            localConnectors.insert(localId, connector);
            newConnectors.append(connector);
            break;
        }
        case aiactions::Op::UpdateConnector: {
            Connector *connector = localConnectors.value(action.id, nullptr);
            if (!connector)
                break;
            if (newConnectors.contains(connector)) {
                SetConnectorStyleCommand::Look look = SetConnectorStyleCommand::capture(connector);
                mutateConnectorFromJson(look, obj);
                connector->style = look.style;
                connector->startArrow = look.startArrow;
                connector->endArrow = look.endArrow;
                connector->route = look.route;
                connector->bendOffset = look.bendOffset;
                connector->label = look.label;
                connector->labelBg = look.labelBg;
            } else {
                const auto before = SetConnectorStyleCommand::capture(connector);
                auto after = before;
                mutateConnectorFromJson(after, obj);
                applyCommandNow(new SetConnectorStyleCommand(connector, before, after));
            }
            touchedConnector = connector;
            break;
        }
        case aiactions::Op::Delete: {
            ShapeItem *shape = localShapes.value(action.id, nullptr);
            Connector *connector = localConnectors.value(action.id, nullptr);
            if (shape) {
                if (newShapes.contains(shape)) {
                    newShapes.removeAll(shape);
                    for (auto it = localShapes.begin(); it != localShapes.end();) {
                        if (it.value() == shape)
                            it = localShapes.erase(it);
                        else
                            ++it;
                    }
                    delete shape;
                    break;
                }
                QVector<ShapeItem *> delShapes{shape};
                QVector<Connector *> delConnectors;
                for (Connector *c : page().connectors) {
                    if (c->from.itemId == shape->id || c->to.itemId == shape->id)
                        delConnectors.append(c);
                }
                applyCommandNow(new RemoveItemsCommand(&page(), delShapes, delConnectors));
                localShapes.remove(shape->id);
                for (auto it = localShapes.begin(); it != localShapes.end();) {
                    if (it.value() == shape)
                        it = localShapes.erase(it);
                    else
                        ++it;
                }
                for (Connector *c : delConnectors)
                    localConnectors.remove(c->id);
            } else if (connector) {
                if (newConnectors.contains(connector)) {
                    newConnectors.removeAll(connector);
                    for (auto it = localConnectors.begin(); it != localConnectors.end();) {
                        if (it.value() == connector)
                            it = localConnectors.erase(it);
                        else
                            ++it;
                    }
                    delete connector;
                    break;
                }
                applyCommandNow(new RemoveItemsCommand(&page(), {}, {connector}));
                localConnectors.remove(connector->id);
                for (auto it = localConnectors.begin(); it != localConnectors.end();) {
                    if (it.value() == connector)
                        it = localConnectors.erase(it);
                    else
                        ++it;
                }
            }
            break;
        }
        case aiactions::Op::Clear: {
            if (!page().items.isEmpty() || !page().connectors.isEmpty()) {
                applyCommandNow(new RemoveItemsCommand(&page(), page().items, page().connectors));
                hasClearAction = true;
                localShapes.clear();
                localConnectors.clear();
                for (ShapeItem *s : newShapes)
                    localShapes.insert(s->id, s);
                for (const aiactions::Action &a : plan.actions) {
                    Q_UNUSED(a)
                }
            }
            break;
        }
        }
    }

    if (!newShapes.isEmpty() || !newConnectors.isEmpty()) {
        auto *addCommand = new AddItemsCommand(&page(), newShapes, newConnectors);
        applyCommandNow(addCommand);
    }

    // 页面尺寸：空白页按新增内容自适应（避免默认竖版大页把图形缩得很小并居中）；
    // 已有内容的页面仅在放不下时扩展。
    if (!newShapes.isEmpty()) {
        QRectF bounds;
        for (ShapeItem *item : newShapes) {
            const QRectF b = item->boundingRect();
            bounds = bounds.isNull() ? b : bounds.united(b);
        }
        if (!bounds.isNull()) {
            if (pageWasEmpty && !hasClearAction) {
                const double targetW = std::max(760.0, bounds.width() + 120.0);
                const double targetH = std::max(620.0, bounds.height() + 120.0);
                const double dx = (targetW - bounds.width()) / 2.0 - bounds.left();
                const double dy = (targetH - bounds.height()) / 2.0 - bounds.top();
                page().size = QSizeF(targetW, targetH);
                for (ShapeItem *item : newShapes)
                    item->rect.translate(dx, dy);
                pageExpanded = true;
            } else {
                const QSizeF needed(std::max(page().size.width(), bounds.right() + 60.0),
                                    std::max(page().size.height(), bounds.bottom() + 60.0));
                if (needed.width() > page().size.width() + 0.5
                    || needed.height() > page().size.height() + 0.5) {
                    page().size = needed;
                    pageExpanded = true;
                }
            }
        }
    }

    if (commands.isEmpty()) {
        // 链接清理：没有新增图形时删除已创建但未使用的连接线/图形
        qDeleteAll(newShapes);
        qDeleteAll(newConnectors);
        if (error)
            *error = QStringLiteral("未找到可执行的画布目标（请检查图形/连线 ID）");
        return false;
    }

    m_stack.push(new CompositeCommand(commands, true,
                                     plan.title.isEmpty() ? QStringLiteral("AI 画布操作")
                                                          : plan.title));
    // AI 画布操作不保留蓝色选中框/端点手柄，避免遮挡绘制动画与修改后的样式
    m_selection.clear();
    m_selectedConnector = nullptr;

    if (pageExpanded) {
        updateScrollBars();
        emit pagesChanged();
    }
    notifyCounts();
    setModified(true);
    if (animate && (!newShapes.isEmpty() || !newConnectors.isEmpty()))
        startAiReveal(newShapes, newConnectors);

    int addedShapes = newShapes.size();
    int addedConnectors = newConnectors.size();
    if (addedShapes > 0 || addedConnectors > 0) {
        emit notification(QStringLiteral("AI 已绘制到画布：%1 个图形，%2 条连线")
                              .arg(addedShapes)
                              .arg(addedConnectors));
    } else {
        emit notification(QStringLiteral("AI 已更新画布"));
    }
    return true;
}
