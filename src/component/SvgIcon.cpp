#include "SvgIcon.h"

#include "IconFactory.h"

#include <QFile>
#include <QGuiApplication>
#include <QHash>
#include <QPainter>
#include <QScreen>
#include <QString>

#include <cmath>

#ifdef FLOWGRAPH_HAS_QT_SVG
#include <QSvgRenderer>
#endif

namespace {

qreal renderDpr()
{
    if (const QScreen *screen = QGuiApplication::primaryScreen()) {
        const qreal dpr = screen->devicePixelRatio();
        if (dpr > 1.0)
            return dpr;
    }
    return 2.0;
}

} // namespace

namespace svgicons {

QPixmap pixmap(const QString &name, int size, const QColor &color)
{
    static QHash<QString, QPixmap> cache;
    const QString key = QStringLiteral("%1|%2|%3").arg(name).arg(size).arg(color.name());
    const auto cached = cache.constFind(key);
    if (cached != cache.constEnd())
        return cached.value();

    QPixmap result;
#ifdef FLOWGRAPH_HAS_QT_SVG
    QFile file(QStringLiteral(":/icons/ui/%1.svg").arg(name));
    if (file.open(QIODevice::ReadOnly)) {
        QString svg = QString::fromUtf8(file.readAll());
        svg.replace(QLatin1String("currentColor"), color.name(QColor::HexRgb));
        QSvgRenderer renderer(svg.toUtf8());
        if (renderer.isValid()) {
            const qreal dpr = renderDpr();
            result = QPixmap(int(std::round(size * dpr)), int(std::round(size * dpr)));
            result.fill(Qt::transparent);
            result.setDevicePixelRatio(dpr);
            QPainter p(&result);
            p.setRenderHint(QPainter::Antialiasing, true);
            renderer.render(&p, QRectF(0, 0, size, size));
            p.end();
        }
    }
#endif
    if (result.isNull())
        result = icons::glyph(name, size, color);
    cache.insert(key, result);
    return result;
}

} // namespace svgicons
