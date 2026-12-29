#include "Shapes.h"

#include <QPolygonF>
#include <QtMath>

namespace shapes {

namespace {

const QVector<Def> &allDefs()
{
    static const QVector<Def> list = {
        {Kind::Rect, QStringLiteral("rect"), QStringLiteral("矩形")},
        {Kind::RoundRect, QStringLiteral("roundrect"), QStringLiteral("圆角矩形")},
        {Kind::Ellipse, QStringLiteral("ellipse"), QStringLiteral("椭圆")},
        {Kind::Triangle, QStringLiteral("triangle"), QStringLiteral("三角形")},
        {Kind::Diamond, QStringLiteral("diamond"), QStringLiteral("菱形")},
        {Kind::Pentagon, QStringLiteral("pentagon"), QStringLiteral("五边形")},
        {Kind::Hexagon, QStringLiteral("hexagon"), QStringLiteral("六边形")},
        {Kind::Star, QStringLiteral("star"), QStringLiteral("星形")},
        {Kind::Parallelogram, QStringLiteral("parallelogram"), QStringLiteral("平行四边形")},
        {Kind::Document, QStringLiteral("document"), QStringLiteral("文档")},
        {Kind::Cylinder, QStringLiteral("cylinder"), QStringLiteral("数据")},
        {Kind::Arrow, QStringLiteral("arrow"), QStringLiteral("箭头")},
        {Kind::Line, QStringLiteral("line"), QStringLiteral("直线")},
        {Kind::Polyline, QStringLiteral("polyline"), QStringLiteral("折线")},
        {Kind::Text, QStringLiteral("text"), QStringLiteral("文本")},
        {Kind::ConnectorPoint, QStringLiteral("connectorpoint"), QStringLiteral("连接点")},
        {Kind::Path, QStringLiteral("path"), QStringLiteral("路径")},
    };
    return list;
}

QPolygonF regularPolygon(const QRectF &r, int sides, bool star, qreal innerRatio = 0.42)
{
    QPolygonF poly;
    const QPointF c = r.center();
    const qreal rx = r.width() / 2.0;
    const qreal ry = r.height() / 2.0;
    const int count = star ? sides * 2 : sides;
    for (int i = 0; i < count; ++i) {
        const qreal angle = -M_PI_2 + i * (2 * M_PI / count);
        const qreal scale = (star && (i % 2)) ? innerRatio : 1.0;
        poly << QPointF(c.x() + std::cos(angle) * rx * scale,
                        c.y() + std::sin(angle) * ry * scale);
    }
    return poly;
}

} // namespace

const QVector<Def> &defs()
{
    return allDefs();
}

const Def *find(Kind kind)
{
    for (const Def &d : allDefs()) {
        if (d.kind == kind)
            return &d;
    }
    return nullptr;
}

const Def *findByTypeName(const QString &typeName)
{
    for (const Def &d : allDefs()) {
        if (d.typeName == typeName)
            return &d;
    }
    return nullptr;
}

QString label(Kind kind)
{
    const Def *d = find(kind);
    return d ? d->label : QString();
}

QString typeName(Kind kind)
{
    const Def *d = find(kind);
    return d ? d->typeName : QString();
}

QPainterPath path(Kind kind, const QRectF &r)
{
    QPainterPath p;
    const qreal x = r.left();
    const qreal y = r.top();
    const qreal w = r.width();
    const qreal h = r.height();

    switch (kind) {
    case Kind::Rect:
        p.addRect(r);
        break;

    case Kind::RoundRect: {
        const qreal radius = std::min(std::min(w, h) * 0.28, 14.0);
        p.addRoundedRect(r, radius, radius);
        break;
    }

    case Kind::Ellipse:
        p.addEllipse(r);
        break;

    case Kind::Triangle:
        p.moveTo(x + w / 2, y);
        p.lineTo(x + w, y + h);
        p.lineTo(x, y + h);
        p.closeSubpath();
        break;

    case Kind::Diamond:
        p.moveTo(x + w / 2, y);
        p.lineTo(x + w, y + h / 2);
        p.lineTo(x + w / 2, y + h);
        p.lineTo(x, y + h / 2);
        p.closeSubpath();
        break;

    case Kind::Pentagon:
        p.addPolygon(regularPolygon(r, 5, false));
        p.closeSubpath();
        break;

    case Kind::Hexagon:
        p.addPolygon(regularPolygon(r, 6, false));
        p.closeSubpath();
        break;

    case Kind::Star:
        p.addPolygon(regularPolygon(r, 5, true));
        p.closeSubpath();
        break;

    case Kind::Parallelogram:
        p.moveTo(x + w * 0.25, y);
        p.lineTo(x + w, y);
        p.lineTo(x + w * 0.75, y + h);
        p.lineTo(x, y + h);
        p.closeSubpath();
        break;

    case Kind::Document: {
        const qreal wave = h * 0.16;
        p.moveTo(x, y);
        p.lineTo(x + w, y);
        p.lineTo(x + w, y + h - wave);
        p.cubicTo(x + w * 0.62, y + h - wave * 2.2,
                  x + w * 0.34, y + h + wave * 0.6,
                  x, y + h - wave * 0.6);
        p.closeSubpath();
        break;
    }

    case Kind::Cylinder: {
        const qreal ry = h * 0.14;
        p.addEllipse(QRectF(x, y, w, ry * 2));
        p.moveTo(x, y + ry);
        p.lineTo(x, y + h - ry);
        p.arcMoveTo(QRectF(x, y + h - ry * 2, w, ry * 2), 180);
        p.arcTo(QRectF(x, y + h - ry * 2, w, ry * 2), 180, 180);
        p.lineTo(x + w, y + ry);
        break;
    }

    case Kind::Arrow: {
        const qreal head = std::min(w * 0.32, h * 0.9);
        const qreal shaft = h * 0.24;
        const qreal mid = y + h / 2;
        p.moveTo(x, mid - shaft);
        p.lineTo(x + w - head, mid - shaft);
        p.lineTo(x + w - head, y + h * 0.14);
        p.lineTo(x + w, mid);
        p.lineTo(x + w - head, y + h * 0.86);
        p.lineTo(x + w - head, mid + shaft);
        p.lineTo(x, mid + shaft);
        p.closeSubpath();
        break;
    }

    case Kind::Line:
        p.moveTo(x, y + h);
        p.lineTo(x + w, y);
        break;

    case Kind::Polyline:
        p.moveTo(x, y + h * 0.8);
        p.lineTo(x + w * 0.33, y + h * 0.2);
        p.lineTo(x + w * 0.66, y + h * 0.8);
        p.lineTo(x + w, y + h * 0.25);
        break;

    case Kind::Text:
        // 文本图形没有轮廓，绘制时只画文字
        break;

    case Kind::ConnectorPoint: {
        const qreal d = std::min(w, h) * 0.55;
        p.addEllipse(QPointF(r.center()), d / 2, d / 2);
        break;
    }

    case Kind::Path:
        break;
    }

    return p;
}

QPainterPath parseSvgPath(const QString &d)
{
    QPainterPath path;
    int i = 0;
    const int n = d.size();
    auto skipSep = [&] {
        while (i < n && (d.at(i).isSpace() || d.at(i) == QLatin1Char(',')))
            ++i;
    };
    auto isCmd = [](QChar c) {
        return c.isLetter();
    };
    auto readNumber = [&](double *out) -> bool {
        skipSep();
        if (i >= n)
            return false;
        int start = i;
        if (d.at(i) == QLatin1Char('+') || d.at(i) == QLatin1Char('-'))
            ++i;
        bool hasDigit = false;
        while (i < n && d.at(i).isDigit()) {
            ++i;
            hasDigit = true;
        }
        if (i < n && d.at(i) == QLatin1Char('.')) {
            ++i;
            while (i < n && d.at(i).isDigit()) {
                ++i;
                hasDigit = true;
            }
        }
        if (i < n && (d.at(i) == QLatin1Char('e') || d.at(i) == QLatin1Char('E'))) {
            int save = i;
            ++i;
            if (i < n && (d.at(i) == QLatin1Char('+') || d.at(i) == QLatin1Char('-')))
                ++i;
            bool expDigit = false;
            while (i < n && d.at(i).isDigit()) {
                ++i;
                expDigit = true;
            }
            if (!expDigit)
                i = save;
        }
        if (!hasDigit) {
            i = start;
            return false;
        }
        bool ok = false;
        const double value = d.mid(start, i - start).toDouble(&ok);
        if (!ok)
            return false;
        *out = value;
        return true;
    };

    QChar cmd;
    double curX = 0, curY = 0, startX = 0, startY = 0;
    double lastCtrlX = 0, lastCtrlY = 0;
    QChar lastCmd;
    bool open = false;

    while (true) {
        skipSep();
        if (i >= n)
            break;
        if (isCmd(d.at(i))) {
            cmd = d.at(i++);
            if (cmd == QLatin1Char('Z') || cmd == QLatin1Char('z')) {
                path.closeSubpath();
                curX = startX;
                curY = startY;
                open = false;
                lastCmd = cmd;
                continue;
            }
        } else if (cmd.isNull()) {
            break;
        }

        const bool rel = cmd.isLower();
        const QChar upper = cmd.toUpper();
        auto readPair = [&](double *x, double *y) -> bool {
            double a = 0, b = 0;
            if (!readNumber(&a) || !readNumber(&b))
                return false;
            *x = rel ? curX + a : a;
            *y = rel ? curY + b : b;
            return true;
        };

        if (upper == QLatin1Char('M')) {
            double x, y;
            if (!readPair(&x, &y))
                break;
            path.moveTo(x, y);
            curX = x;
            curY = y;
            startX = x;
            startY = y;
            open = true;
            lastCmd = cmd;
            // M 后续隐式 L
            cmd = rel ? QLatin1Char('l') : QLatin1Char('L');
        } else if (upper == QLatin1Char('L')) {
            double x, y;
            if (!readPair(&x, &y))
                break;
            if (!open) {
                path.moveTo(curX, curY);
                startX = curX;
                startY = curY;
                open = true;
            }
            path.lineTo(x, y);
            curX = x;
            curY = y;
            lastCmd = cmd;
        } else if (upper == QLatin1Char('H')) {
            double x;
            if (!readNumber(&x))
                break;
            if (rel)
                x += curX;
            path.lineTo(x, curY);
            curX = x;
            lastCmd = cmd;
        } else if (upper == QLatin1Char('V')) {
            double y;
            if (!readNumber(&y))
                break;
            if (rel)
                y += curY;
            path.lineTo(curX, y);
            curY = y;
            lastCmd = cmd;
        } else if (upper == QLatin1Char('C')) {
            double x1, y1, x2, y2, x, y;
            double ax = curX, ay = curY;
            if (!readNumber(&x1) || !readNumber(&y1) || !readNumber(&x2)
                || !readNumber(&y2) || !readNumber(&x) || !readNumber(&y))
                break;
            if (rel) {
                x1 += ax; y1 += ay; x2 += ax; y2 += ay; x += ax; y += ay;
            }
            path.cubicTo(x1, y1, x2, y2, x, y);
            lastCtrlX = x2; lastCtrlY = y2;
            curX = x; curY = y;
            lastCmd = cmd;
        } else if (upper == QLatin1Char('S')) {
            double x2, y2, x, y;
            double ax = curX, ay = curY;
            if (!readNumber(&x2) || !readNumber(&y2) || !readNumber(&x) || !readNumber(&y))
                break;
            if (rel) {
                x2 += ax; y2 += ay; x += ax; y += ay;
            }
            const QChar prevUpper = lastCmd.toUpper();
            double x1 = ax, y1 = ay;
            if (prevUpper == QLatin1Char('C') || prevUpper == QLatin1Char('S')) {
                x1 = 2 * ax - lastCtrlX;
                y1 = 2 * ay - lastCtrlY;
            }
            path.cubicTo(x1, y1, x2, y2, x, y);
            lastCtrlX = x2; lastCtrlY = y2;
            curX = x; curY = y;
            lastCmd = cmd;
        } else if (upper == QLatin1Char('Q')) {
            double x1, y1, x, y;
            double ax = curX, ay = curY;
            if (!readNumber(&x1) || !readNumber(&y1) || !readNumber(&x) || !readNumber(&y))
                break;
            if (rel) {
                x1 += ax; y1 += ay; x += ax; y += ay;
            }
            path.quadTo(x1, y1, x, y);
            lastCtrlX = x1; lastCtrlY = y1;
            curX = x; curY = y;
            lastCmd = cmd;
        } else if (upper == QLatin1Char('T')) {
            double x, y;
            double ax = curX, ay = curY;
            if (!readNumber(&x) || !readNumber(&y))
                break;
            if (rel) {
                x += ax; y += ay;
            }
            const QChar prevUpper = lastCmd.toUpper();
            double x1 = ax, y1 = ay;
            if (prevUpper == QLatin1Char('Q') || prevUpper == QLatin1Char('T')) {
                x1 = 2 * ax - lastCtrlX;
                y1 = 2 * ay - lastCtrlY;
            }
            path.quadTo(x1, y1, x, y);
            lastCtrlX = x1; lastCtrlY = y1;
            curX = x; curY = y;
            lastCmd = cmd;
        } else {
            // 不支持的命令（A 等）：跳过剩余参数直到下一个命令字母
            while (i < n && !isCmd(d.at(i)))
                ++i;
        }
    }
    return path;
}

QString svgPathData(const QPainterPath &path)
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

QVector<Kind> basicGroup()
{
    return {
        Kind::Text, Kind::Document, Kind::Arrow, Kind::Line, Kind::RoundRect,
        Kind::Ellipse, Kind::Rect, Kind::Triangle, Kind::Diamond, Kind::Pentagon,
        Kind::Hexagon, Kind::Star, Kind::Parallelogram, Kind::Cylinder,
        Kind::Polyline, Kind::ConnectorPoint,
    };
}

QVector<Kind> flowchartGroup()
{
    return {
        Kind::RoundRect, Kind::Rect, Kind::Diamond, Kind::Parallelogram,
        Kind::Document, Kind::Cylinder, Kind::ConnectorPoint,
    };
}

} // namespace shapes
