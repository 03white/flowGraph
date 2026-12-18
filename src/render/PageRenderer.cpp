#include "PageRenderer.h"

#include "core/Page.h"

#include <QPainter>

namespace render {

void drawPage(QPainter &painter, const Page &page, bool withBackground)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    const QRectF pageRect(QPointF(0, 0), page.size);
    if (withBackground && page.background.alpha() > 0)
        painter.fillRect(pageRect, page.background);

    // 与编辑区一致：连接线在图元下方
    for (Connector *connector : page.connectors)
        connector->paint(&painter, page);
    for (ShapeItem *item : page.items)
        item->paint(&painter);

    painter.restore();
}

} // namespace render
