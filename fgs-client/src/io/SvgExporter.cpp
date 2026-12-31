#include "SvgExporter.h"

#include "DocumentIO.h"
#include "core/Page.h"

#include <QFontMetricsF>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPainterPath>
#include <QSaveFile>
#include <QXmlStreamWriter>
#include <QtMath>

#include <algorithm>
#include <cmath>

namespace {

QString noteColor(const QColor &color)
{
    return color.name(QColor::HexRgb);
}

QString dashArray(Qt::PenStyle style, double width)
{
    if (style == Qt::DashLine)
        return QStringLiteral("%1 %2").arg(width * 4).arg(width * 3);
    if (style == Qt::DotLine)
        return QStringLiteral("%1 %2").arg(width).arg(width * 2);
    return QString();
}

QString pathData(const QPainterPath &path)
{
    QString data;
    for (int i = 0; i < path.elementCount(); ++i) {
        const QPainterPath::Element element = path.elementAt(i);
        switch (element.type) {
        case QPainterPath::MoveToElement:
            data += QStringLiteral("M %1 %2 ").arg(element.x).arg(element.y);
            break;
        case QPainterPath::LineToElement:
            data += QStringLiteral("L %1 %2 ").arg(element.x).arg(element.y);
            break;
        case QPainterPath::CurveToElement: {
            if (i + 2 >= path.elementCount())
                break;
            const QPainterPath::Element c2 = path.elementAt(i + 1);
            const QPainterPath::Element end = path.elementAt(i + 2);
            data += QStringLiteral("C %1 %2 %3 %4 %5 %6 ")
                        .arg(element.x).arg(element.y)
                        .arg(c2.x).arg(c2.y)
                        .arg(end.x).arg(end.y);
            i += 2;
            break;
        }
        default:
            break;
        }
    }
    return data.trimmed();
}

void writeStroke(QXmlStreamWriter &writer, const ShapeStyle &style)
{
    writer.writeAttribute(QStringLiteral("stroke"), noteColor(style.stroke));
    writer.writeAttribute(QStringLiteral("stroke-width"), QString::number(style.lineWidth));
    if (style.stroke.alpha() < 255)
        writer.writeAttribute(QStringLiteral("stroke-opacity"),
                              QString::number(style.stroke.alphaF()));
    const QString dash = dashArray(style.lineStyle, std::max(1.0, style.lineWidth));
    if (!dash.isEmpty())
        writer.writeAttribute(QStringLiteral("stroke-dasharray"), dash);
}

void writeArrow(QXmlStreamWriter &writer, const QPointF &tip, const QPointF &direction,
                int arrowStyle, double lineWidth, const QColor &color)
{
    if (arrowStyle <= 0)
        return;

    const double size = std::max(9.0, lineWidth * 4.5);
    const QPointF unit = direction / std::max(1e-6, std::hypot(direction.x(), direction.y()));
    const QPointF base = tip - unit * size;
    const QPointF normal(-unit.y(), unit.x());

    if (arrowStyle == 3) {
        writer.writeStartElement(QStringLiteral("circle"));
        writer.writeAttribute(QStringLiteral("cx"), QString::number(tip.x()));
        writer.writeAttribute(QStringLiteral("cy"), QString::number(tip.y()));
        writer.writeAttribute(QStringLiteral("r"), QString::number(size * 0.38));
        writer.writeAttribute(QStringLiteral("fill"), noteColor(color));
        writer.writeEndElement();
        return;
    }

    const QPointF a = base + normal * size * 0.5;
    const QPointF b = base - normal * size * 0.5;
    writer.writeStartElement(QStringLiteral("polygon"));
    writer.writeAttribute(QStringLiteral("points"),
                          QStringLiteral("%1,%2 %3,%4 %5,%6")
                              .arg(tip.x()).arg(tip.y())
                              .arg(a.x()).arg(a.y())
                              .arg(b.x()).arg(b.y()));
    writer.writeAttribute(QStringLiteral("fill"),
                          arrowStyle == 2 ? QStringLiteral("#FFFFFF") : noteColor(color));
    writer.writeAttribute(QStringLiteral("stroke"), noteColor(color));
    writer.writeAttribute(QStringLiteral("stroke-width"), QString::number(lineWidth));
    writer.writeEndElement();
}

void writeShape(QXmlStreamWriter &writer, const ShapeItem *item)
{
    writer.writeStartElement(QStringLiteral("g"));
    if (!qFuzzyIsNull(item->rotation)) {
        writer.writeAttribute(QStringLiteral("transform"),
                              QStringLiteral("rotate(%1 %2 %3)")
                                  .arg(item->rotation)
                                  .arg(item->rect.center().x())
                                  .arg(item->rect.center().y()));
    }

    if (item->kind != shapes::Kind::Text) {
        writer.writeStartElement(QStringLiteral("path"));
        writer.writeAttribute(QStringLiteral("d"), pathData(item->localPath()));
        if (item->fillable() && item->style.filled) {
            writer.writeAttribute(QStringLiteral("fill"), noteColor(item->style.fill));
            if (item->style.fill.alpha() < 255)
                writer.writeAttribute(QStringLiteral("fill-opacity"),
                                      QString::number(item->style.fill.alphaF()));
        } else {
            writer.writeAttribute(QStringLiteral("fill"), QStringLiteral("none"));
        }
        writeStroke(writer, item->style);
        writer.writeEndElement();
    }

    if (!item->text.isEmpty()) {
        const QRectF rect = item->rect;
        const double size = item->style.textFont.pixelSize() > 0
                                ? item->style.textFont.pixelSize()
                                : item->style.textSize;
        const QStringList lines = item->text.split(QLatin1Char('\n'));
        const double lineHeight = size * 1.25;
        const double totalHeight = lines.size() * lineHeight;
        double top = rect.top() + (rect.height() - totalHeight) / 2.0 + size;

        Qt::Alignment align = item->style.textAlign;
        double x = rect.center().x();
        QString anchor = QStringLiteral("middle");
        if (align & Qt::AlignLeft) {
            x = rect.left() + 4;
            anchor = QStringLiteral("start");
        } else if (align & Qt::AlignRight) {
            x = rect.right() - 4;
            anchor = QStringLiteral("end");
        }

        writer.writeStartElement(QStringLiteral("text"));
        writer.writeAttribute(QStringLiteral("font-family"),
                              item->style.textFont.family().isEmpty()
                                  ? QStringLiteral("sans-serif")
                                  : item->style.textFont.family());
        writer.writeAttribute(QStringLiteral("font-size"), QString::number(size));
        writer.writeAttribute(QStringLiteral("fill"), noteColor(item->style.textColor));
        if (item->style.textFont.bold())
            writer.writeAttribute(QStringLiteral("font-weight"), QStringLiteral("bold"));
        if (item->style.textFont.italic())
            writer.writeAttribute(QStringLiteral("font-style"), QStringLiteral("italic"));
        if (item->style.textFont.underline())
            writer.writeAttribute(QStringLiteral("text-decoration"),
                                  QStringLiteral("underline"));
        writer.writeAttribute(QStringLiteral("text-anchor"), anchor);

        for (const QString &line : lines) {
            writer.writeStartElement(QStringLiteral("tspan"));
            writer.writeAttribute(QStringLiteral("x"), QString::number(x));
            writer.writeAttribute(QStringLiteral("y"), QString::number(top));
            writer.writeCharacters(line);
            writer.writeEndElement();
            top += lineHeight;
        }
        writer.writeEndElement();
    }

    writer.writeEndElement(); // g
}

void writeConnector(QXmlStreamWriter &writer, const Connector *connector, const Page &page)
{
    const QPointF start = connector->startPoint(page);
    const QPointF end = connector->endPoint(page);
    const QPainterPath path = connector->path(page);

    if (static_cast<RouteStyle>(connector->route) == RouteStyle::Straight) {
        writer.writeStartElement(QStringLiteral("line"));
        writer.writeAttribute(QStringLiteral("x1"), QString::number(start.x()));
        writer.writeAttribute(QStringLiteral("y1"), QString::number(start.y()));
        writer.writeAttribute(QStringLiteral("x2"), QString::number(end.x()));
        writer.writeAttribute(QStringLiteral("y2"), QString::number(end.y()));
        writeStroke(writer, connector->style);
        writer.writeEndElement();
        writeArrow(writer, end, end - start, connector->endArrow,
                   connector->style.lineWidth, connector->style.stroke);
        writeArrow(writer, start, start - end, connector->startArrow,
                   connector->style.lineWidth, connector->style.stroke);
    } else {
        writer.writeStartElement(QStringLiteral("path"));
        writer.writeAttribute(QStringLiteral("d"), pathData(path));
        writer.writeAttribute(QStringLiteral("fill"), QStringLiteral("none"));
        writeStroke(writer, connector->style);
        writer.writeEndElement();

        const QPointF endDir = end - path.pointAtPercent(0.98);
        const QPointF startDir = start - path.pointAtPercent(0.02);
        writeArrow(writer, end, endDir, connector->endArrow,
                   connector->style.lineWidth, connector->style.stroke);
        writeArrow(writer, start, startDir, connector->startArrow,
                   connector->style.lineWidth, connector->style.stroke);
    }

    if (!connector->label.isEmpty()) {
        const QPointF mid = connector->labelAnchor(page);
        QFont font;
        font.setPixelSize(12);
        const QFontMetricsF fm(font);
        const QStringList lines = connector->label.split(QLatin1Char('\n'));
        double maxWidth = 0;
        for (const QString &line : lines)
            maxWidth = std::max(maxWidth, fm.horizontalAdvance(line));
        const double lineHeight = fm.height();
        const double boxW = maxWidth + 10;
        const double boxH = lineHeight * lines.size() + 4;
        writer.writeStartElement(QStringLiteral("rect"));
        writer.writeAttribute(QStringLiteral("x"), QString::number(mid.x() - boxW / 2));
        writer.writeAttribute(QStringLiteral("y"), QString::number(mid.y() - boxH / 2));
        writer.writeAttribute(QStringLiteral("width"), QString::number(boxW));
        writer.writeAttribute(QStringLiteral("height"), QString::number(boxH));
        writer.writeAttribute(QStringLiteral("rx"), QStringLiteral("4"));
        writer.writeAttribute(QStringLiteral("fill"),
                              noteColor(connector->labelBg));
        writer.writeAttribute(QStringLiteral("stroke"),
                              noteColor(connector->style.stroke));
        writer.writeEndElement();
        double y = mid.y() - boxH / 2 + 2 + fm.ascent();
        for (const QString &line : lines) {
            writer.writeStartElement(QStringLiteral("text"));
            writer.writeAttribute(QStringLiteral("x"), QString::number(mid.x()));
            writer.writeAttribute(QStringLiteral("y"), QString::number(y));
            writer.writeAttribute(QStringLiteral("font-size"), QStringLiteral("12"));
            writer.writeAttribute(QStringLiteral("text-anchor"), QStringLiteral("middle"));
            writer.writeAttribute(QStringLiteral("fill"),
                                  noteColor(connector->style.textColor));
            writer.writeCharacters(line);
            writer.writeEndElement();
            y += lineHeight;
        }
    }
}

} // namespace

namespace SvgExporter {

bool exportSvg(const Page &page, const QString &path, QString *error)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }

    QXmlStreamWriter writer(&file);
    writer.setAutoFormatting(true);
    writer.writeStartDocument();
    writer.writeStartElement(QStringLiteral("svg"));
    writer.writeAttribute(QStringLiteral("xmlns"), QStringLiteral("http://www.w3.org/2000/svg"));
    writer.writeAttribute(QStringLiteral("width"),
                          QStringLiteral("%1px").arg(int(page.size.width())));
    writer.writeAttribute(QStringLiteral("height"),
                          QStringLiteral("%1px").arg(int(page.size.height())));
    writer.writeAttribute(QStringLiteral("viewBox"),
                          QStringLiteral("0 0 %1 %2")
                              .arg(page.size.width())
                              .arg(page.size.height()));

    // 内嵌完整文档，用于回读编辑
    writer.writeStartElement(QStringLiteral("desc"));
    QJsonObject embedded;
    embedded.insert(QStringLiteral("format"), QString::fromLatin1(DocumentIO::kFormatName));
    embedded.insert(QStringLiteral("version"), DocumentIO::kFormatVersion);
    embedded.insert(QStringLiteral("activePage"), 0);
    embedded.insert(QStringLiteral("pages"), QJsonArray{DocumentIO::pageToJson(page)});
    const QString json = QString::fromUtf8(
        QJsonDocument(embedded).toJson(QJsonDocument::Compact));
    writer.writeCharacters(QStringLiteral("FLOWGRAPH:") + json);
    writer.writeEndElement();

    if (page.background.alpha() > 0) {
        writer.writeStartElement(QStringLiteral("rect"));
        writer.writeAttribute(QStringLiteral("x"), QStringLiteral("0"));
        writer.writeAttribute(QStringLiteral("y"), QStringLiteral("0"));
        writer.writeAttribute(QStringLiteral("width"), QString::number(page.size.width()));
        writer.writeAttribute(QStringLiteral("height"), QString::number(page.size.height()));
        writer.writeAttribute(QStringLiteral("fill"), noteColor(page.background));
        writer.writeEndElement();
    }

    for (Connector *connector : page.connectors)
        writeConnector(writer, connector, page);
    for (ShapeItem *item : page.items)
        writeShape(writer, item);

    writer.writeEndElement(); // svg
    writer.writeEndDocument();

    if (!file.commit()) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}

} // namespace SvgExporter
