#include "ui/component/container/Card.h"

#include <QPainter>
#include <QPaintEvent>

namespace {
const QColor kBorder(0xE5, 0xE6, 0xEB);
}

Card::Card(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_StyledBackground, false);
}

void Card::setRadius(int radius)
{
    m_radius = radius;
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
    for (int i = 3; i >= 1; --i)
        p.drawRoundedRect(r.adjusted(-i * 0.5, -i * 0.5 + 1, i * 0.5, i * 0.5 + 1),
                          m_radius + i * 0.5, m_radius + i * 0.5);

    p.setBrush(m_fill);
    p.setPen(m_borderVisible ? QPen(kBorder, 1) : QPen(Qt::NoPen));
    p.drawRoundedRect(r, m_radius, m_radius);
}
