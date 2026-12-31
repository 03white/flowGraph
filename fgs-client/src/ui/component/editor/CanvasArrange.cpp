#include "CanvasCommon.h"

void Canvas::alignSelection(Qt::Alignment edge)
{
    if (m_selection.size() < 2) {
        emit notification(QStringLiteral("请选中至少两个图形"));
        return;
    }

    beginTransformCapture();
    QRectF bounds;
    for (ShapeItem *item : m_transformItems)
        bounds = bounds.isNull() ? item->rect : bounds.united(item->rect);

    for (ShapeItem *item : m_transformItems) {
        QRectF r = item->rect;
        if (edge == Qt::AlignLeft)
            r.moveLeft(bounds.left());
        else if (edge == Qt::AlignRight)
            r.moveRight(bounds.right());
        else if (edge == Qt::AlignHCenter)
            r.moveCenter(QPointF(bounds.center().x(), r.center().y()));
        else if (edge == Qt::AlignTop)
            r.moveTop(bounds.top());
        else if (edge == Qt::AlignBottom)
            r.moveBottom(bounds.bottom());
        else if (edge == Qt::AlignVCenter)
            r.moveCenter(QPointF(r.center().x(), bounds.center().y()));
        item->rect = r;
    }

    pushTransformCommand();
    viewport()->update();
}

void Canvas::distributeSelection(bool horizontal)
{
    if (m_selection.size() < 3) {
        emit notification(QStringLiteral("等间距需要至少三个图形"));
        return;
    }

    beginTransformCapture();
    QVector<ShapeItem *> ordered = m_transformItems;
    std::sort(ordered.begin(), ordered.end(), [horizontal](const ShapeItem *a,
                                                           const ShapeItem *b) {
        return horizontal ? a->rect.center().x() < b->rect.center().x()
                          : a->rect.center().y() < b->rect.center().y();
    });

    const ShapeItem *first = ordered.first();
    const ShapeItem *last = ordered.last();
    const double span = horizontal ? (last->rect.right() - first->rect.left())
                                   : (last->rect.bottom() - first->rect.top());
    double total = 0;
    for (const ShapeItem *item : ordered)
        total += horizontal ? item->rect.width() : item->rect.height();
    const double gap = (span - total) / (ordered.size() - 1);

    double cursor = horizontal ? first->rect.left() : first->rect.top();
    for (ShapeItem *item : ordered) {
        QRectF r = item->rect;
        if (horizontal) {
            r.moveLeft(cursor);
            cursor += r.width() + gap;
        } else {
            r.moveTop(cursor);
            cursor += r.height() + gap;
        }
        item->rect = r;
    }

    pushTransformCommand();
    viewport()->update();
}

void Canvas::equalizeSelection(bool width)
{
    if (m_selection.size() < 2) {
        emit notification(QStringLiteral("请选中至少两个图形"));
        return;
    }

    beginTransformCapture();
    const double target = width ? m_transformItems.first()->rect.width()
                                : m_transformItems.first()->rect.height();
    for (ShapeItem *item : m_transformItems) {
        QRectF r = item->rect;
        if (width)
            r.setWidth(target);
        else
            r.setHeight(target);
        item->rect = r;
    }

    pushTransformCommand();
    viewport()->update();
}

void Canvas::applyTheme(int theme)
{
    QVector<ShapeItem *> targets;
    for (ShapeItem *item : page().items) {
        if (m_selection.isEmpty() || m_selection.contains(item))
            targets.append(item);
    }
    if (targets.isEmpty()) {
        emit notification(QStringLiteral("当前页面没有图形"));
        return;
    }

    QVector<ShapeStyle> before;
    QVector<ShapeStyle> after;
    for (ShapeItem *item : targets) {
        before.append(item->style);
        ShapeStyle s = item->style;
        switch (theme) {
        case 1: // 商务
            s.fill = QColor(0xE8, 0xEE, 0xFB);
            s.stroke = QColor(0x36, 0x68, 0xD8);
            s.lineWidth = 1.5;
            s.lineStyle = Qt::SolidLine;
            s.radius = 8.0;
            s.shadow = true;
            s.textColor = QColor(0x1F, 0x2A, 0x4D);
            s.textSize = 13;
            s.textFont.setPixelSize(13);
            break;
        case 2: // 手绘
            s.fill = QColor(0xFF, 0xF8, 0xE1);
            s.stroke = QColor(0x8D, 0x6E, 0x63);
            s.lineWidth = 2.0;
            s.lineStyle = Qt::SolidLine;
            s.radius = 14.0;
            s.shadow = false;
            s.textColor = QColor(0x5D, 0x40, 0x37);
            s.textSize = 14;
            s.textFont.setPixelSize(14);
            break;
        default: // 简约
            s.fill = QColor(0xFF, 0xFF, 0xFF);
            s.stroke = QColor(0x4E, 0x59, 0x69);
            s.lineWidth = 1.0;
            s.lineStyle = Qt::SolidLine;
            s.radius = 4.0;
            s.shadow = false;
            s.textColor = QColor(0x1F, 0x23, 0x29);
            s.textSize = 13;
            s.textFont.setPixelSize(13);
            break;
        }
        after.append(s);
    }

    m_stack.push(new SetShapeStyleCommand(targets, before, after));
    viewport()->update();

    static const char *names[] = {"简约", "商务", "手绘"};
    emit notification(QStringLiteral("已应用「%1」主题")
                          .arg(QString::fromUtf8(names[std::clamp(theme, 0, 2)])));
}
