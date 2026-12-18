#include "IconButton.h"

#include <QEnterEvent>
#include <QEvent>
#include <QFontMetrics>
#include <QPainter>
#include <QPaintEvent>

namespace {
constexpr int kHeight = 30;
constexpr int kIconOnlyWidth = 30;
const QColor kInk(0x1F, 0x23, 0x29);
const QColor kHover(0xF2, 0xF3, 0xF5);
const QColor kChecked(0xE8, 0xEE, 0xFB);
const QColor kAccent(0x36, 0x68, 0xD8);
}

IconButton::IconButton(QWidget *parent)
    : QAbstractButton(parent)
{
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::NoFocus);
    m_labelFont = font();
    m_labelFont.setPixelSize(13);
}

void IconButton::setIconPixmap(const QPixmap &pixmap)
{
    m_pixmap = pixmap;
    updateGeometry();
    update();
}

void IconButton::setLabel(const QString &label)
{
    m_label = label;
    updateGeometry();
    update();
}

void IconButton::setLabelFont(const QFont &font)
{
    m_labelFont = font;
    updateGeometry();
    update();
}

int IconButton::iconWidth() const
{
    if (m_pixmap.isNull())
        return 0;
    return qRound(m_pixmap.width() / m_pixmap.devicePixelRatio());
}

QSize IconButton::sizeHint() const
{
    if (m_label.isEmpty())
        return QSize(kIconOnlyWidth, kHeight);

    const int textWidth = QFontMetrics(m_labelFont).horizontalAdvance(m_label);
    const int iw = iconWidth();
    return QSize(8 + iw + (iw > 0 ? 6 : 0) + textWidth + 9, kHeight);
}

void IconButton::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    p.setPen(Qt::NoPen);
    if (isChecked()) {
        p.setBrush(kChecked);
        p.drawRoundedRect(r, 6, 6);
    } else if (m_hover && isEnabled()) {
        p.setBrush(kHover);
        p.drawRoundedRect(r, 6, 6);
    }

    if (!isEnabled())
        p.setOpacity(0.38);

    const int iw = iconWidth();
    int x = 8;
    if (!m_pixmap.isNull()) {
        const int y = (height() - qRound(m_pixmap.height() / m_pixmap.devicePixelRatio())) / 2;
        p.drawPixmap(QPointF(x, y), m_pixmap);
        x += iw + 6;
    }

    if (!m_label.isEmpty()) {
        p.setFont(m_labelFont);
        p.setPen(isChecked() ? kAccent : kInk);
        p.drawText(QRectF(x, 0, width() - x - 6, height()),
                   Qt::AlignVCenter | Qt::AlignLeft, m_label);
    }
}

void IconButton::enterEvent(QEnterEvent *event)
{
    m_hover = true;
    update();
    QAbstractButton::enterEvent(event);
}

void IconButton::leaveEvent(QEvent *event)
{
    m_hover = false;
    update();
    QAbstractButton::leaveEvent(event);
}

void IconButton::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::EnabledChange)
        update();
    QAbstractButton::changeEvent(event);
}
