#include "SvgImporter.h"

#include "DocumentIO.h"
#include "core/Document.h"
#include "core/Page.h"

#include <QFile>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QXmlStreamReader>

#include <algorithm>
#include <cmath>

namespace {

const QString kMarker = QStringLiteral("FLOWGRAPH:");

double attrDouble(const QXmlStreamAttributes &attrs, const QString &name, double fallback)
{
    const QString text = attrs.value(name).toString();
    bool ok = false;
    const double number = text.toDouble(&ok);
    return ok ? number : fallback;
}

QColor attrColor(const QXmlStreamAttributes &attrs, const QString &name,
                 const QColor &fallback)
{
    const QString text = attrs.value(name).toString();
    if (text.isEmpty() || text == QLatin1String("none"))
        return fallback;
    const QColor color(text);
    return color.isValid() ? color : fallback;
}

QTransform parseTransform(const QString &text)
{
    QTransform result;
    if (text.trimmed().isEmpty())
        return result;
    QRegularExpression re(QStringLiteral("([a-zA-Z]+)\\s*\\(([^)]*)\\)"));
    auto it = re.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        const QString name = match.captured(1);
        const QStringList args = match.captured(2).split(
            QRegularExpression(QStringLiteral("[,\\s]+")), Qt::SkipEmptyParts);
        QVector<double> values;
        for (const QString &arg : args) {
            bool ok = false;
            const double v = arg.toDouble(&ok);
            if (ok)
                values.append(v);
        }
        QTransform step;
        if (name == QLatin1String("translate") && values.size() >= 1) {
            step.translate(values.value(0), values.value(1, 0.0));
        } else if (name == QLatin1String("scale") && values.size() >= 1) {
            step.scale(values.value(0), values.value(1, values.value(0)));
        } else if (name == QLatin1String("rotate") && values.size() >= 1) {
            if (values.size() >= 3) {
                step.translate(values.at(1), values.at(2));
                step.rotate(values.at(0));
                step.translate(-values.at(1), -values.at(2));
            } else {
                step.rotate(values.at(0));
            }
        } else if (name == QLatin1String("matrix") && values.size() >= 6) {
            step = QTransform(values.at(0), values.at(1), values.at(2), values.at(3),
                              values.at(4), values.at(5));
        } else if (name == QLatin1String("skewX") && values.size() >= 1) {
            step.shear(std::tan(values.at(0) * M_PI / 180.0), 0);
        } else if (name == QLatin1String("skewY") && values.size() >= 1) {
            step.shear(0, std::tan(values.at(0) * M_PI / 180.0));
        }
        result = step * result;
    }
    return result;
}

bool importEmbedded(const QByteArray &data, Page *page, QString *error)
{
    QXmlStreamReader reader(data);
    while (!reader.atEnd()) {
        if (reader.readNext() == QXmlStreamReader::StartElement
            && reader.name() == QLatin1String("desc")) {
            const QString text = reader.readElementText();
            if (text.startsWith(kMarker)) {
                const QByteArray json = text.mid(kMarker.size()).toUtf8();
                const QJsonDocument document = QJsonDocument::fromJson(json);
                if (!document.isObject()) {
                    if (error)
                        *error = QStringLiteral("SVG 内嵌数据损坏");
                    return false;
                }
                Document temp;
                if (!DocumentIO::fromJson(document.object(), &temp, error))
                    return false;
                if (temp.pageCount() == 0)
                    return false;
                page->replaceWith(*temp.page(0));
                return true;
            }
        }
    }
    return false;
}

bool importBasic(const QByteArray &data, Page *page, QString *error)
{
    page->clear();

    QRectF bounds;
    int imported = 0;
    int unsupported = 0;

    // 先解析 svg 根元素上的 viewBox / width / height
    QTransform baseTransform;
    QRectF viewBox;
    double svgWidth = 0;
    double svgHeight = 0;
    {
        QXmlStreamReader probe(data);
        while (!probe.atEnd()) {
            if (probe.readNext() == QXmlStreamReader::StartElement
                && probe.name() == QLatin1String("svg")) {
                const QString vb = probe.attributes().value(QStringLiteral("viewBox")).toString();
                const QStringList parts = vb.split(
                    QRegularExpression(QStringLiteral("[,\\s]+")), Qt::SkipEmptyParts);
                if (parts.size() == 4) {
                    viewBox = QRectF(parts.at(0).toDouble(), parts.at(1).toDouble(),
                                     parts.at(2).toDouble(), parts.at(3).toDouble());
                }
                svgWidth = attrDouble(probe.attributes(), QStringLiteral("width"), viewBox.width());
                svgHeight = attrDouble(probe.attributes(), QStringLiteral("height"), viewBox.height());
                break;
            }
        }
    }
    if (!viewBox.isEmpty()) {
        const double scaleX = (svgWidth > 0 && svgWidth != viewBox.width())
                                  ? svgWidth / viewBox.width()
                                  : 1.0;
        const double scaleY = (svgHeight > 0 && svgHeight != viewBox.height())
                                  ? svgHeight / viewBox.height()
                                  : 1.0;
        baseTransform.translate(-viewBox.x() * scaleX, -viewBox.y() * scaleY);
        baseTransform.scale(scaleX, scaleY);
    }

    QTransform current = baseTransform;
    QVector<QTransform> stack;

    QXmlStreamReader reader(data);
    while (!reader.atEnd()) {
        const QXmlStreamReader::TokenType token = reader.readNext();
        if (token == QXmlStreamReader::EndElement) {
            if (reader.name() == QLatin1String("g") || reader.name() == QLatin1String("svg")) {
                if (!stack.isEmpty())
                    current = stack.takeLast();
            }
            continue;
        }
        if (token != QXmlStreamReader::StartElement)
            continue;

        const QString name = reader.name().toString();
        const QXmlStreamAttributes attrs = reader.attributes();

        if (name == QLatin1String("g") || name == QLatin1String("svg")) {
            stack.append(current);
            const QString transformAttr = attrs.value(QStringLiteral("transform")).toString();
            if (!transformAttr.isEmpty())
                current = parseTransform(transformAttr) * current;
            continue;
        }

        QTransform elementTransform = current;
        const QString transformAttr = attrs.value(QStringLiteral("transform")).toString();
        if (!transformAttr.isEmpty())
            elementTransform = parseTransform(transformAttr) * elementTransform;

        const QColor fill = attrColor(attrs, QStringLiteral("fill"),
                                      name == QLatin1String("svg") ? QColor(Qt::white)
                                                                    : QColor(0x4E, 0x59, 0x69));
        const QColor stroke = attrColor(attrs, QStringLiteral("stroke"),
                                        QColor(0x4E, 0x59, 0x69));
        const double strokeWidth = std::max(0.5, attrDouble(attrs, QStringLiteral("stroke-width"), 1.0));
        const double fillOpacity = attrDouble(attrs, QStringLiteral("fill-opacity"), 1.0);
        const double strokeOpacity = attrDouble(attrs, QStringLiteral("stroke-opacity"), 1.0);

        ShapeItem *item = nullptr;

        if (name == QLatin1String("path") || name == QLatin1String("polygon")
            || name == QLatin1String("polyline")) {
            QPainterPath local;
            if (name == QLatin1String("path")) {
                local = shapes::parseSvgPath(attrs.value(QStringLiteral("d")).toString());
            } else {
                const QStringList points = attrs.value(QStringLiteral("points")).toString().split(
                    QRegularExpression(QStringLiteral("[,\\s]+")), Qt::SkipEmptyParts);
                for (int i = 0; i + 1 < points.size(); i += 2) {
                    const QPointF p(points.at(i).toDouble(), points.at(i + 1).toDouble());
                    if (i == 0)
                        local.moveTo(p);
                    else
                        local.lineTo(p);
                }
                if (name == QLatin1String("polygon"))
                    local.closeSubpath();
            }
            const QPainterPath worldPath = elementTransform.map(local);
            const QRectF pathBounds = worldPath.boundingRect();
            if (!pathBounds.isEmpty()) {
                item = new ShapeItem(shapes::Kind::Path, pathBounds);
                item->setCustomPath(shapes::svgPathData(worldPath));
                item->customPathBounds = pathBounds;
                const QString fillAttr = attrs.value(QStringLiteral("fill")).toString().trimmed();
                item->style.filled = fillAttr != QLatin1String("none");
                if (fillAttr.isEmpty())
                    item->style.filled = true;
            }
        } else if (name == QLatin1String("rect")) {
            const QRectF local(attrDouble(attrs, QStringLiteral("x"), 0),
                               attrDouble(attrs, QStringLiteral("y"), 0),
                               attrDouble(attrs, QStringLiteral("width"), 0),
                               attrDouble(attrs, QStringLiteral("height"), 0));
            if (local.width() > 0 && local.height() > 0) {
                const QRectF rect = elementTransform.mapRect(local);
                const double rx = attrDouble(attrs, QStringLiteral("rx"),
                                             attrDouble(attrs, QStringLiteral("ry"), 0));
                item = new ShapeItem(rx > 0 ? shapes::Kind::RoundRect : shapes::Kind::Rect, rect);
                if (rx > 0)
                    item->style.radius = std::clamp(rx, 0.0, 200.0);
            }
        } else if (name == QLatin1String("circle")) {
            const double r = attrDouble(attrs, QStringLiteral("r"), 0);
            const QPointF center(attrDouble(attrs, QStringLiteral("cx"), 0),
                                 attrDouble(attrs, QStringLiteral("cy"), 0));
            if (r > 0) {
                const QPointF centre = elementTransform.map(center);
                item = new ShapeItem(shapes::Kind::Ellipse,
                                     QRectF(centre.x() - r, centre.y() - r, 2 * r, 2 * r));
            }
        } else if (name == QLatin1String("ellipse")) {
            const double rx = attrDouble(attrs, QStringLiteral("rx"), 0);
            const double ry = attrDouble(attrs, QStringLiteral("ry"), 0);
            const QPointF center(attrDouble(attrs, QStringLiteral("cx"), 0),
                                 attrDouble(attrs, QStringLiteral("cy"), 0));
            if (rx > 0 && ry > 0) {
                const QPointF centre = elementTransform.map(center);
                item = new ShapeItem(shapes::Kind::Ellipse,
                                     QRectF(centre.x() - rx, centre.y() - ry, 2 * rx, 2 * ry));
            }
        } else if (name == QLatin1String("line")) {
            const QPointF p1 = elementTransform.map(QPointF(attrDouble(attrs, QStringLiteral("x1"), 0),
                                                            attrDouble(attrs, QStringLiteral("y1"), 0)));
            const QPointF p2 = elementTransform.map(QPointF(attrDouble(attrs, QStringLiteral("x2"), 0),
                                                            attrDouble(attrs, QStringLiteral("y2"), 0)));
            if (p1 != p2)
                item = new ShapeItem(shapes::Kind::Line, QRectF(p1, p2).normalized());
        } else if (name == QLatin1String("text")) {
            const double fontSize = std::max(6.0, attrDouble(attrs, QStringLiteral("font-size"), 14));
            const QString content = reader.readElementText();
            if (!content.trimmed().isEmpty()) {
                const QPointF pos = elementTransform.map(QPointF(
                    attrDouble(attrs, QStringLiteral("x"), 0),
                    attrDouble(attrs, QStringLiteral("y"), 0)));
                const double width = std::max(60.0, content.size() * fontSize * 0.62);
                const QRectF rect(pos.x(), pos.y() - fontSize, width, fontSize * 1.6);
                auto *text = new ShapeItem(shapes::Kind::Text, rect);
                text->text = content;
                text->style.filled = false;
                text->style.textSize = int(fontSize);
                text->style.textFont.setPixelSize(int(fontSize));
                text->style.textColor = attrColor(attrs, QStringLiteral("fill"),
                                                  QColor(0x1F, 0x23, 0x29));
                item = text;
            }
        } else if (name == QLatin1String("defs") || name == QLatin1String("title")
                   || name == QLatin1String("desc") || name == QLatin1String("metadata")
                   || name == QLatin1String("style") || name == QLatin1String("linearGradient")
                   || name == QLatin1String("radialGradient") || name == QLatin1String("clipPath")
                   || name == QLatin1String("filter")) {
            // 定义类节点跳过
        } else {
            ++unsupported;
        }

        if (!item)
            continue;

        QColor actualFill = fill;
        actualFill.setAlphaF(float(fillOpacity));
        QColor actualStroke = stroke;
        actualStroke.setAlphaF(float(strokeOpacity));
        item->style.fill = actualFill;
        item->style.stroke = actualStroke;
        item->style.lineWidth = strokeWidth;
        if ((name == QLatin1String("path") || name == QLatin1String("polygon")
             || name == QLatin1String("polyline"))
            && attrs.value(QStringLiteral("fill")).toString().trimmed() == QLatin1String("none"))
            item->style.filled = false;
        page->add(item);
        bounds = bounds.isNull() ? item->boundingRect() : bounds.united(item->boundingRect());
        ++imported;
    }

    if (imported == 0) {
        if (error)
            *error = QStringLiteral("SVG 中没有可编辑的基本图形");
        return false;
    }

    const double margin = 40;
    const double pageW = svgWidth > 0 ? svgWidth : bounds.right() + margin;
    const double pageH = svgHeight > 0 ? svgHeight : bounds.bottom() + margin;
    page->size = QSizeF(std::clamp(std::max(400.0, pageW), 100.0, 10000.0),
                        std::clamp(std::max(400.0, pageH), 100.0, 10000.0));
    page->background = Qt::white;
    Q_UNUSED(unsupported)
    return true;
}

} // namespace

namespace SvgImporter {

bool load(const QString &path, Page *page, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }
    const QByteArray data = file.readAll();

    // 先尝试读取内嵌文档（本软件导出的 SVG）
    if (importEmbedded(data, page, error))
        return true;

    // 再尽力解析外部 SVG 的基本元素
    if (error)
        error->clear();
    return importBasic(data, page, error);
}

} // namespace SvgImporter
