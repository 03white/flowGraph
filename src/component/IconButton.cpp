#include "IconButton.h"

#include "SvgIcon.h"

#include <QEnterEvent>
#include <QEvent>
#include <QFontMetrics>
#include <QPainter>
#include <QPaintEvent>

namespace {
constexpr int kHeight = 28;
constexpr int kIconOnlyWidth = 28;
const QColor kInk(0x1F, 0x23, 0x29);
const QColor kDisabledInk(0xA9, 0xAF, 0xB8);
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
    m_iconName.clear();
    updateGeometry();
    update();
}

void IconButton::setIconName(const QString &name, int size)
{
    m_iconName = name;
    m_iconSize = size;
    m_pixmap = QPixmap();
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

void IconButton::setQuietSelection(bool quiet)
{
    if (m_quietSelection == quiet)
        return;
    m_quietSelection = quiet;
    update();
}

int IconButton::iconWidth() const
{
    if (!m_iconName.isEmpty())
        return m_iconSize;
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
    return QSize(6 + iw + (iw > 0 ? 5 : 0) + textWidth + 6, kHeight);
}

void IconButton::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    p.setPen(Qt::NoPen);
    if (m_quietSelection) {
        // hover 与选中态使用同一背景色，不随点击再切换颜色
        if ((m_hover || isChecked()) && isEnabled()) {
            p.setBrush(kHover);
            p.drawRoundedRect(r, 6, 6);
        }
    } else if (isChecked()) {
        p.setBrush(kChecked);
        p.drawRoundedRect(r, 6, 6);
    } else if (m_hover && isEnabled()) {
        p.setBrush(kHover);
        p.drawRoundedRect(r, 6, 6);
    }

    const bool svgIcon = !m_iconName.isEmpty();
    if (!isEnabled() && !svgIcon)
        p.setOpacity(0.38);

    QPixmap iconPixmap = m_pixmap;
    if (svgIcon) {
        QColor iconColor = svgicons::normalColor();
        if (!isEnabled())
            iconColor = svgicons::disabledColor();
        else if (m_quietSelection)
            iconColor = svgicons::normalColor();
        else if (isChecked())
            iconColor = svgicons::activeColor();
        else if (m_hover)
            iconColor = svgicons::hoverColor();
        iconPixmap = svgicons::pixmap(m_iconName, m_iconSize, iconColor);
    }

    const int iw = iconWidth();
    int x = m_label.isEmpty() ? (width() - iw) / 2 : 6;
    if (!iconPixmap.isNull()) {
        const int ih = qRound(iconPixmap.height() / iconPixmap.devicePixelRatio());
        const int y = (height() - ih) / 2;
        p.drawPixmap(QPointF(x, y), iconPixmap);
        x += iw + 5;
    }

    if (!m_label.isEmpty()) {
        p.setFont(m_labelFont);
        const QColor labelColor = !isEnabled()
                                      ? kDisabledInk
                                      : (m_quietSelection ? kInk
                                                          : (isChecked() ? kAccent : kInk));
        p.setPen(labelColor);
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
