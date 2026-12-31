#include "ui/component/icon/IconFactory.h"

#include <QFont>
#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QScreen>

#include <cmath>
#include <functional>

namespace icons {

namespace {

// 按主屏实际 DPR 生成位图图标，避免 125%/150% 缩放屏二次缩放发虚；100% 屏用 2x 超采样
qreal iconDpr()
{
    if (const QScreen *screen = QGuiApplication::primaryScreen()) {
        const qreal dpr = screen->devicePixelRatio();
        if (dpr > 1.0)
            return dpr;
    }
    return 2.0;
}

QPixmap make(int logicalSize, const std::function<void(QPainter &, qreal)> &fn)
{
    const qreal dpr = iconDpr();
    QPixmap pm(int(std::round(logicalSize * dpr)), int(std::round(logicalSize * dpr)));
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    fn(p, logicalSize);
    return pm;
}

QPen inkPen(const QColor &color, qreal width = 1.4)
{
    QPen pen(color, width);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    return pen;
}

void drawChevron(QPainter &p, qreal cx, qreal y, qreal halfW, qreal h, bool up)
{
    QPainterPath path;
    if (up) {
        path.moveTo(cx - halfW, y + h);
        path.lineTo(cx, y);
        path.lineTo(cx + halfW, y + h);
    } else {
        path.moveTo(cx - halfW, y);
        path.lineTo(cx, y + h);
        path.lineTo(cx + halfW, y);
    }
    p.drawPath(path);
}

} // namespace

QPixmap shape(shapes::Kind kind, int size, const QColor &color, qreal stroke)
{
    return make(size, [kind, color, stroke](QPainter &p, qreal s) {
        if (kind == shapes::Kind::Text) {
            QFont f = p.font();
            f.setPixelSize(int(s * 0.66));
            f.setBold(true);
            p.setFont(f);
            p.setPen(color);
            p.drawText(QRectF(0, 0, s, s), Qt::AlignCenter, QStringLiteral("T"));
            return;
        }

        const qreal m = s * 0.15;
        const QRectF r(m, m, s - 2 * m, s - 2 * m);
        p.setPen(inkPen(color, stroke));
        p.setBrush(Qt::NoBrush);
        p.drawPath(shapes::path(kind, r));
    });
}

QPixmap glyph(const QString &name, int size, const QColor &color)
{
    return make(size, [name, color](QPainter &p, qreal s) {
        p.setPen(inkPen(color, 1.5));
        p.setBrush(Qt::NoBrush);

        if (name == QLatin1String("undo") || name == QLatin1String("redo")) {
            const bool redo = name == QLatin1String("redo");
            p.drawArc(QRectF(s * 0.2, s * 0.22, s * 0.6, s * 0.56),
                      redo ? 160 * 16 : -20 * 16, 150 * 16);
            const qreal ax = redo ? s * 0.8 : s * 0.2;
            const qreal baseX = redo ? s * 0.6 : s * 0.42;
            QPolygonF head;
            head << QPointF(baseX, s * 0.34) << QPointF(baseX, s * 0.70)
                 << QPointF(ax, s * 0.52);
            p.setBrush(color);
            p.setPen(Qt::NoPen);
            p.drawPolygon(head);
            return;
        }

        if (name == QLatin1String("brush")) {
            p.setPen(inkPen(color, 2.2));
            p.drawLine(QPointF(s * 0.62, s * 0.2), QPointF(s * 0.26, s * 0.62));
            QPolygonF tip;
            tip << QPointF(s * 0.2, s * 0.82) << QPointF(s * 0.28, s * 0.6)
                << QPointF(s * 0.42, s * 0.72);
            p.setBrush(color);
            p.setPen(Qt::NoPen);
            p.drawPolygon(tip);
            return;
        }

        if (name == QLatin1String("image")) {
            p.setPen(inkPen(color, 1.4));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(QRectF(s * 0.14, s * 0.22, s * 0.72, s * 0.56),
                              s * 0.08, s * 0.08);
            p.setBrush(color);
            p.setPen(Qt::NoPen);
            p.drawEllipse(QPointF(s * 0.36, s * 0.4), s * 0.06, s * 0.06);
            QPainterPath mountain;
            mountain.moveTo(s * 0.2, s * 0.72);
            mountain.lineTo(s * 0.42, s * 0.48);
            mountain.lineTo(s * 0.58, s * 0.64);
            mountain.lineTo(s * 0.7, s * 0.52);
            mountain.lineTo(s * 0.82, s * 0.72);
            mountain.closeSubpath();
            p.drawPath(mountain);
            return;
        }

        if (name == QLatin1String("document")) {
            QPainterPath page;
            page.moveTo(s * 0.26, s * 0.14);
            page.lineTo(s * 0.62, s * 0.14);
            page.lineTo(s * 0.78, s * 0.3);
            page.lineTo(s * 0.78, s * 0.86);
            page.lineTo(s * 0.26, s * 0.86);
            page.closeSubpath();
            p.setPen(inkPen(color, 1.4));
            p.setBrush(Qt::NoBrush);
            p.drawPath(page);
            p.drawLine(QPointF(s * 0.62, s * 0.14), QPointF(s * 0.62, s * 0.3));
            p.drawLine(QPointF(s * 0.62, s * 0.3), QPointF(s * 0.78, s * 0.3));
            p.setPen(inkPen(color, 1.2));
            p.drawLine(QPointF(s * 0.36, s * 0.5), QPointF(s * 0.68, s * 0.5));
            p.drawLine(QPointF(s * 0.36, s * 0.64), QPointF(s * 0.68, s * 0.64));
            return;
        }

        if (name == QLatin1String("new")) {
            p.setPen(inkPen(color, 1.4));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(QRectF(s * 0.24, s * 0.16, s * 0.52, s * 0.68),
                              s * 0.08, s * 0.08);
            p.drawLine(QPointF(s * 0.5, s * 0.36), QPointF(s * 0.5, s * 0.64));
            p.drawLine(QPointF(s * 0.36, s * 0.5), QPointF(s * 0.64, s * 0.5));
            return;
        }

        if (name == QLatin1String("open")) {
            QPainterPath folder;
            folder.moveTo(s * 0.16, s * 0.3);
            folder.lineTo(s * 0.4, s * 0.3);
            folder.lineTo(s * 0.47, s * 0.4);
            folder.lineTo(s * 0.84, s * 0.4);
            folder.lineTo(s * 0.84, s * 0.74);
            folder.lineTo(s * 0.16, s * 0.74);
            folder.closeSubpath();
            p.setPen(inkPen(color, 1.4));
            p.setBrush(Qt::NoBrush);
            p.drawPath(folder);
            p.drawLine(QPointF(s * 0.16, s * 0.47), QPointF(s * 0.84, s * 0.47));
            return;
        }

        if (name == QLatin1String("save")) {
            p.setPen(inkPen(color, 1.4));
            p.setBrush(Qt::NoBrush);
            p.drawLine(QPointF(s * 0.24, s * 0.62), QPointF(s * 0.24, s * 0.8));
            p.drawLine(QPointF(s * 0.76, s * 0.62), QPointF(s * 0.76, s * 0.8));
            p.drawLine(QPointF(s * 0.24, s * 0.8), QPointF(s * 0.76, s * 0.8));
            p.drawLine(QPointF(s * 0.5, s * 0.2), QPointF(s * 0.5, s * 0.56));
            p.drawLine(QPointF(s * 0.36, s * 0.44), QPointF(s * 0.5, s * 0.58));
            p.drawLine(QPointF(s * 0.64, s * 0.44), QPointF(s * 0.5, s * 0.58));
            return;
        }

        if (name == QLatin1String("connector")) {
            p.setPen(inkPen(color, 1.6));
            p.drawLine(QPointF(s * 0.24, s * 0.76), QPointF(s * 0.76, s * 0.24));
            p.setPen(inkPen(color, 1.4));
            p.setBrush(Qt::white);
            p.drawEllipse(QPointF(s * 0.22, s * 0.78), s * 0.1, s * 0.1);
            p.drawEllipse(QPointF(s * 0.78, s * 0.22), s * 0.1, s * 0.1);
            return;
        }

        if (name == QLatin1String("beautify")) {
            auto sparkle = [&](qreal cx, qreal cy, qreal r) {
                QPainterPath path;
                path.moveTo(cx, cy - r);
                path.quadTo(cx + r * 0.18, cy - r * 0.18, cx + r, cy);
                path.quadTo(cx + r * 0.18, cy + r * 0.18, cx, cy + r);
                path.quadTo(cx - r * 0.18, cy + r * 0.18, cx - r, cy);
                path.quadTo(cx - r * 0.18, cy - r * 0.18, cx, cy - r);
                p.drawPath(path);
            };
            sparkle(s * 0.46, s * 0.44, s * 0.32);
            sparkle(s * 0.76, s * 0.74, s * 0.16);
            return;
        }

        if (name == QLatin1String("align-left") || name == QLatin1String("align-right")
            || name == QLatin1String("align-center-h")) {
            const bool left = name == QLatin1String("align-left");
            const bool right = name == QLatin1String("align-right");
            const qreal lineX = left ? s * 0.18 : right ? s * 0.82 : s * 0.5;
            QPen linePen = inkPen(color, 1.4);
            if (!left && !right)
                linePen.setStyle(Qt::DashLine);
            p.setPen(linePen);
            p.drawLine(QPointF(lineX, s * 0.12), QPointF(lineX, s * 0.88));

            p.setPen(Qt::NoPen);
            p.setBrush(color);
            const qreal widths[3] = {0.56, 0.38, 0.66};
            const qreal ys[3] = {0.24, 0.45, 0.66};
            for (int i = 0; i < 3; ++i) {
                const qreal bw = s * widths[i];
                qreal bx = left ? s * 0.24
                          : right ? s * 0.76 - bw
                                  : s * 0.5 - bw / 2;
                p.drawRoundedRect(QRectF(bx, s * ys[i], bw, s * 0.12),
                                  s * 0.06, s * 0.06);
            }
            return;
        }

        if (name == QLatin1String("align-top") || name == QLatin1String("align-bottom")
            || name == QLatin1String("align-middle-v")) {
            const bool top = name == QLatin1String("align-top");
            const bool bottom = name == QLatin1String("align-bottom");
            const qreal lineY = top ? s * 0.18 : bottom ? s * 0.82 : s * 0.5;
            QPen linePen = inkPen(color, 1.4);
            if (!top && !bottom)
                linePen.setStyle(Qt::DashLine);
            p.setPen(linePen);
            p.drawLine(QPointF(s * 0.12, lineY), QPointF(s * 0.88, lineY));

            p.setPen(Qt::NoPen);
            p.setBrush(color);
            const qreal heights[3] = {0.56, 0.38, 0.66};
            const qreal xs[3] = {0.24, 0.45, 0.66};
            for (int i = 0; i < 3; ++i) {
                const qreal bh = s * heights[i];
                qreal by = top ? s * 0.24
                           : bottom ? s * 0.76 - bh
                                    : s * 0.5 - bh / 2;
                p.drawRoundedRect(QRectF(s * xs[i], by, s * 0.12, bh),
                                  s * 0.06, s * 0.06);
            }
            return;
        }

        if (name.startsWith(QLatin1String("layer-"))) {
            const bool top = name.endsWith(QLatin1String("top"));
            const bool bottom = name.endsWith(QLatin1String("bottom"));
            const bool up = name.endsWith(QLatin1String("up")) || top;

            p.setPen(inkPen(color, 1.3));
            p.setBrush(color);
            p.drawRoundedRect(QRectF(s * 0.22, s * 0.44, s * 0.56, s * 0.36),
                              s * 0.05, s * 0.05);

            p.setBrush(Qt::NoBrush);
            p.setPen(inkPen(color, 1.4));
            drawChevron(p, s * 0.5, up ? s * 0.1 : s * 0.62, s * 0.2, s * 0.16, up);
            if (top || bottom)
                drawChevron(p, s * 0.5, up ? s * 0.2 : s * 0.72, s * 0.2, s * 0.16, up);
            return;
        }

        if (name == QLatin1String("distribute-h") || name == QLatin1String("distribute-v")) {
            p.setPen(Qt::NoPen);
            p.setBrush(color);
            if (name == QLatin1String("distribute-h")) {
                for (int i = 0; i < 3; ++i) {
                    const qreal x = s * (0.12 + i * 0.32);
                    p.drawRoundedRect(QRectF(x, s * 0.2, s * 0.12, s * 0.6), s * 0.06, s * 0.06);
                }
            } else {
                for (int i = 0; i < 3; ++i) {
                    const qreal y = s * (0.12 + i * 0.32);
                    p.drawRoundedRect(QRectF(s * 0.2, y, s * 0.6, s * 0.12), s * 0.06, s * 0.06);
                }
            }
            return;
        }

        if (name == QLatin1String("group") || name == QLatin1String("ungroup")) {
            const bool grouped = name == QLatin1String("group");
            QPen dash = inkPen(color, 1.2);
            dash.setStyle(Qt::DashLine);
            p.setPen(dash);
            p.drawRoundedRect(QRectF(s * 0.12, s * 0.18, s * 0.76, s * 0.64),
                              s * 0.06, s * 0.06);
            p.setPen(inkPen(color, 1.3));
            p.setBrush(Qt::NoBrush);
            const qreal gap = grouped ? 0.04 : 0.14;
            p.drawRect(QRectF(s * 0.24, s * 0.32, s * 0.22, s * 0.2));
            p.drawRect(QRectF(s * 0.44 + s * gap, s * 0.5, s * 0.22, s * 0.2));
            return;
        }

        if (name == QLatin1String("grid")) {
            p.setPen(inkPen(color, 1.3));
            const qreal cell = s * 0.32;
            for (int i = 0; i < 2; ++i)
                for (int j = 0; j < 2; ++j)
                    p.drawRect(QRectF(s * 0.18 + i * cell, s * 0.18 + j * cell, cell, cell));
            return;
        }

        if (name == QLatin1String("fit")) {
            p.setPen(inkPen(color, 1.4));
            const qreal a = s * 0.3;
            p.drawRoundedRect(QRectF(s * 0.28, s * 0.28, s * 0.44, s * 0.44),
                              s * 0.04, s * 0.04);
            const qreal o = s * 0.14;
            const qreal l = s * 0.16;
            const QPointF corners[4] = {
                {o, o}, {s - o, o}, {o, s - o}, {s - o, s - o}};
            for (int i = 0; i < 4; ++i) {
                const qreal dx = (i % 2) ? -l : l;
                const qreal dy = (i < 2) ? l : -l;
                p.drawLine(corners[i], corners[i] + QPointF(dx, 0));
                p.drawLine(corners[i], corners[i] + QPointF(0, dy));
            }
            (void)a;
            return;
        }

        if (name == QLatin1String("property")) {
            p.setPen(inkPen(color, 1.3));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(QRectF(s * 0.14, s * 0.16, s * 0.72, s * 0.68),
                              s * 0.08, s * 0.08);
            p.setPen(inkPen(color, 1.5));
            for (int i = 0; i < 3; ++i) {
                const qreal y = s * (0.34 + i * 0.16);
                p.drawLine(QPointF(s * 0.28, y), QPointF(s * 0.72, y));
            }
            return;
        }

        if (name == QLatin1String("text-color")) {
            p.setPen(inkPen(color, 1.7));
            p.drawLine(QPointF(s * 0.5, s * 0.12), QPointF(s * 0.24, s * 0.66));
            p.drawLine(QPointF(s * 0.5, s * 0.12), QPointF(s * 0.76, s * 0.66));
            p.drawLine(QPointF(s * 0.33, s * 0.46), QPointF(s * 0.67, s * 0.46));
            p.setPen(Qt::NoPen);
            p.setBrush(kAccent);
            p.drawRoundedRect(QRectF(s * 0.14, s * 0.76, s * 0.72, s * 0.14),
                              s * 0.05, s * 0.05);
            return;
        }

        if (name == QLatin1String("line-color")) {
            p.setPen(inkPen(color, 1.2));
            p.setBrush(color);
            p.drawRoundedRect(QRectF(s * 0.16, s * 0.28, s * 0.68, s * 0.44),
                              s * 0.08, s * 0.08);
            return;
        }

        // 兜底：画一个圆点，避免出现空白图标
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawEllipse(QPointF(s / 2, s / 2), s * 0.18, s * 0.18);
    });
}

QPixmap lineWidth(int width, int size, const QColor &color)
{
    return make(size, [width, color](QPainter &p, qreal s) {
        QPen pen(color, std::max(1.0, double(width)));
        pen.setCapStyle(Qt::RoundCap);
        p.setPen(pen);
        p.drawLine(QPointF(s * 0.16, s * 0.5), QPointF(s * 0.84, s * 0.5));
    });
}

QPixmap lineStyle(Qt::PenStyle style, int size, const QColor &color)
{
    return make(size, [style, color](QPainter &p, qreal s) {
        QPen pen(color, 1.6);
        pen.setStyle(style);
        pen.setCapStyle(Qt::RoundCap);
        if (style == Qt::DashLine) {
            QVector<qreal> pattern{3.0, 2.0};
            pen.setDashPattern(pattern);
        } else if (style == Qt::DotLine) {
            QVector<qreal> pattern{1.0, 2.0};
            pen.setDashPattern(pattern);
        }
        p.setPen(pen);
        p.drawLine(QPointF(s * 0.12, s * 0.5), QPointF(s * 0.88, s * 0.5));
    });
}

QPixmap arrowStyle(int style, int size, const QColor &color)
{
    return make(size, [style, color](QPainter &p, qreal s) {
        p.setPen(inkPen(color, 1.5));
        p.setBrush(Qt::NoBrush);
        p.drawLine(QPointF(s * 0.14, s * 0.5), QPointF(s * 0.86, s * 0.5));

        if (style == 1 || style == 2) {
            QPolygonF head;
            head << QPointF(s * 0.86, s * 0.5) << QPointF(s * 0.58, s * 0.28)
                 << QPointF(s * 0.58, s * 0.72);
            p.setBrush(style == 1 ? QBrush(color) : QBrush(Qt::NoBrush));
            p.drawPolygon(head);
        } else if (style == 3) {
            p.setBrush(color);
            p.drawEllipse(QPointF(s * 0.8, s * 0.5), s * 0.1, s * 0.1);
        }
    });
}

} // namespace icons
