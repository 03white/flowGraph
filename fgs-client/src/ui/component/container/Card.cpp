#include "ui/component/container/Card.h"

#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>

namespace {
const QColor kBorder(0xE5, 0xE6, 0xEB);

QPainterPath roundedRectPath(const QRectF &rect, qreal tl, qreal tr, qreal br, qreal bl)
{
    const qreal maxR = qMin(rect.width(), rect.height()) / 2.0;
    tl = qBound(0.0, tl, maxR);
    tr = qBound(0.0, tr, maxR);
    br = qBound(0.0, br, maxR);
    bl = qBound(0.0, bl, maxR);

    QPainterPath path;
    path.moveTo(rect.left() + tl, rect.top());
    path.lineTo(rect.right() - tr, rect.top());
    if (tr > 0.0)
        path.arcTo(QRectF(rect.right() - 2.0 * tr, rect.top(), 2.0 * tr, 2.0 * tr), 90.0, -90.0);
    path.lineTo(rect.right(), rect.bottom() - br);
    if (br > 0.0)
        path.arcTo(QRectF(rect.right() - 2.0 * br, rect.bottom() - 2.0 * br, 2.0 * br, 2.0 * br),
                   0.0, -90.0);
    path.lineTo(rect.left() + bl, rect.bottom());
    if (bl > 0.0)
        path.arcTo(QRectF(rect.left(), rect.bottom() - 2.0 * bl, 2.0 * bl, 2.0 * bl), -90.0, -90.0);
    path.lineTo(rect.left(), rect.top() + tl);
    if (tl > 0.0)
        path.arcTo(QRectF(rect.left(), rect.top(), 2.0 * tl, 2.0 * tl), 180.0, -90.0);
    path.closeSubpath();
    return path;
}
}

Card::Card(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_StyledBackground, false);
}

void Card::setRadius(int radius)
{
    m_radius = radius;
    m_topLeft = radius;
    m_topRight = radius;
    m_bottomRight = radius;
    m_bottomLeft = radius;
    update();
}

void Card::setCornerRadii(int topLeft, int topRight, int bottomRight, int bottomLeft)
{
    m_radius = topLeft;
    m_topLeft = qMax(0, topLeft);
    m_topRight = qMax(0, topRight);
    m_bottomRight = qMax(0, bottomRight);
    m_bottomLeft = qMax(0, bottomLeft);
    update();
}

void Card::setFillColor(const QColor &color)
{
    m_fill = color;
    update();
}

void Card::setBorderVisible(bool visible)
{
    m_borderVisible = visible;
    update();
}

void Card::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);

    // 极淡的投影，让卡片从浅灰背景上浮起来
    const QColor shadow(0x1F, 0x23, 0x29, 6);
    p.setPen(Qt::NoPen);
    p.setBrush(shadow);
    for (int i = 3; i >= 1; --i) {
        const qreal d = i * 0.5;
        p.drawPath(roundedRectPath(r.adjusted(-d, -d + 1.0, d, d + 1.0),
                                   m_topLeft + d, m_topRight + d,
                                   m_bottomRight + d, m_bottomLeft + d));
    }

    p.setBrush(m_fill);
    p.setPen(m_borderVisible ? QPen(kBorder, 1) : QPen(Qt::NoPen));
    p.drawPath(roundedRectPath(r, m_topLeft, m_topRight, m_bottomRight, m_bottomLeft));
}
