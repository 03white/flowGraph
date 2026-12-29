#include "ui/component/button/IconButton.h"

#include "ui/component/icon/SvgIcon.h"

#include <QEnterEvent>
#include <QEvent>
#include <QFontMetrics>
#include <QPainter>
#include <QPaintEvent>
#include <QPropertyAnimation>

namespace {
constexpr int kHeight = 28;
constexpr int kIconOnlyWidth = 28;
const QColor kInk(0x1F, 0x23, 0x29);
const QColor kDisabledInk(0xA9, 0xAF, 0xB8);
const QColor kHover(0xF2, 0xF3, 0xF5);
const QColor kChecked(0xE5, 0xE7, 0xEB);
const QColor kCheckedBorder(0xD9, 0xDD, 0xE3);
const QColor kAccent(0x36, 0x68, 0xD8);
const QColor kSelectedFill(0xE8, 0xF0, 0xFF);

QColor blendColor(const QColor &a, const QColor &b, qreal t)
{
    t = qBound(0.0, t, 1.0);
    return QColor(int(a.red() + (b.red() - a.red()) * t),
                  int(a.green() + (b.green() - a.green()) * t),
                  int(a.blue() + (b.blue() - a.blue()) * t),
                  int(a.alpha() + (b.alpha() - a.alpha()) * t));
}
}

IconButton::IconButton(QWidget *parent)
    : QAbstractButton(parent)
{
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::NoFocus);
    m_labelFont = font();
    m_labelFont.setPixelSize(13);
    m_selectionAnim = new QPropertyAnimation(this, "selectionProgress", this);
    m_selectionAnim->setDuration(180);
    m_selectionAnim->setEasingCurve(QEasingCurve::OutCubic);

    // 选中弹起：1.0 → 1.10 → 1.0（220ms）
    m_popAnim = new QPropertyAnimation(this, "iconScale", this);
    m_popAnim->setDuration(220);
    m_popAnim->setEasingCurve(QEasingCurve::OutCubic);
    m_popAnim->setKeyValueAt(0.0, 1.0);
    m_popAnim->setKeyValueAt(0.42, 1.10);
    m_popAnim->setKeyValueAt(1.0, 1.0);

    // 图标轻旋转（0 → angle → 0），仅设置 setSelectedSpinAngle 的图标（AI 星芒）启用
    m_spinAnim = new QPropertyAnimation(this, "iconRotation", this);
    m_spinAnim->setDuration(240);
    m_spinAnim->setEasingCurve(QEasingCurve::OutCubic);
    m_spinAnim->setKeyValueAt(0.0, 0.0);
    m_spinAnim->setKeyValueAt(0.45, 1.0);
    m_spinAnim->setKeyValueAt(1.0, 0.0);

    connect(this, &QAbstractButton::toggled, this, [this](bool checked) {
        if (!m_animatedSelection) {
            update();
            return;
        }
        if (!isVisible() || !m_selectionAnim) {
            setSelectionProgress(checked ? 1.0 : 0.0);
            return;
        }
        m_selectionAnim->stop();
        m_selectionAnim->setStartValue(m_selectionProgress);
        m_selectionAnim->setEndValue(checked ? 1.0 : 0.0);
        m_selectionAnim->start();

        if (checked && m_popEnabled) {
            m_popAnim->stop();
            setIconScale(1.0);
            m_popAnim->start();
            if (m_selectedSpinAngle != 0.0) {
                m_spinAnim->stop();
                setIconRotation(0.0);
                m_spinAnim->setKeyValueAt(0.45, m_selectedSpinAngle);
                m_spinAnim->start();
            }
        } else if (!checked) {
            m_popAnim->stop();
            setIconScale(1.0);
            m_spinAnim->stop();
            setIconRotation(0.0);
        }
    });
}

void IconButton::setIconPixmap(const QPixmap &pixmap)
{
    m_pixmap = pixmap;
    m_iconName.clear();
    m_selectedIconName.clear();
    updateGeometry();
    update();
}

void IconButton::setIconName(const QString &name, int size)
{
    m_iconName = name;
    m_iconSize = size;
    m_selectedIconName.clear();
    m_pixmap = QPixmap();
    updateGeometry();
    update();
}

void IconButton::setSelectedIconName(const QString &name, int size)
{
    m_selectedIconName = name;
    m_selectedIconSize = size > 0 ? size : m_iconSize;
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

void IconButton::setAnimatedSelection(bool animated)
{
    if (m_animatedSelection == animated)
        return;
    m_animatedSelection = animated;
    if (!m_animatedSelection && m_selectionAnim)
        m_selectionAnim->stop();
    if (m_animatedSelection)
        m_selectionProgress = isChecked() ? 1.0 : 0.0;
    update();
}

void IconButton::setSelectionPopEnabled(bool enabled)
{
    m_popEnabled = enabled;
    if (!enabled) {
        if (m_popAnim)
            m_popAnim->stop();
        if (m_spinAnim)
            m_spinAnim->stop();
        setIconScale(1.0);
        setIconRotation(0.0);
    }
}

void IconButton::setSelectedSpinAngle(qreal degrees)
{
    m_selectedSpinAngle = degrees;
}

void IconButton::setIconScale(qreal scale)
{
    if (qFuzzyCompare(m_iconScale + 1.0, scale + 1.0))
        return;
    m_iconScale = scale;
    update();
}

void IconButton::setIconRotation(qreal degrees)
{
    if (qFuzzyCompare(m_iconRotation + 1.0, degrees + 1.0))
        return;
    m_iconRotation = degrees;
    update();
}

void IconButton::setSelectionProgress(qreal progress)
{
    progress = qBound(0.0, progress, 1.0);
    if (qFuzzyCompare(m_selectionProgress + 1.0, progress + 1.0))
        return;
    m_selectionProgress = progress;
    update();
}

void IconButton::setHorizontalPadding(int padding)
{
    padding = qMax(0, padding);
    if (m_hPadding == padding)
        return;
    m_hPadding = padding;
    updateGeometry();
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
    return QSize(m_hPadding + iw + (iw > 0 ? 5 : 0) + textWidth + m_hPadding, kHeight);
}

void IconButton::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing
                     | QPainter::SmoothPixmapTransform, true);

    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    p.setPen(Qt::NoPen);
    if (m_animatedSelection) {
        // 背景恢复原来的“hover/选中同底浅灰”，仅图标颜色做渐变动画
        if ((m_hover || isChecked()) && isEnabled()) {
            p.setBrush(kHover);
            p.drawRoundedRect(r, 6, 6);
        }
    } else if (m_quietSelection) {
        // hover 与选中态使用同一背景色，不随点击再切换颜色
        if ((m_hover || isChecked()) && isEnabled()) {
            p.setBrush(kHover);
            p.drawRoundedRect(r, 6, 6);
        }
    } else if (isChecked()) {
        p.setPen(QPen(kCheckedBorder, 1.0));
        p.setBrush(kChecked);
        p.drawRoundedRect(r, 6, 6);
        p.setPen(Qt::NoPen);
    } else if (m_hover && isEnabled()) {
        p.setBrush(kHover);
        p.drawRoundedRect(r, 6, 6);
    }

    const bool svgIcon = !m_iconName.isEmpty();
    if (!isEnabled() && !svgIcon)
        p.setOpacity(0.38);

    const int iw = iconWidth();
    qreal x = m_label.isEmpty() ? (width() - iw) / 2.0 : qreal(m_hPadding);
    const bool crossfadeFill = m_animatedSelection && svgIcon
                               && !m_selectedIconName.isEmpty();

    const auto applyIconTransform = [&p, x, iw, this]() {
        if (qFuzzyCompare(m_iconScale, 1.0) && qFuzzyIsNull(m_iconRotation))
            return;
        const QPointF center(x + iw / 2.0, height() / 2.0);
        p.translate(center);
        p.rotate(m_iconRotation);
        p.scale(m_iconScale, m_iconScale);
        p.translate(-center);
    };

    QPixmap iconPixmap;
    if (crossfadeFill) {
        const QColor normalColor = isEnabled() ? svgicons::normalColor()
                                               : svgicons::disabledColor();
        const QColor selectedColor = isEnabled() ? svgicons::activeColor()
                                                 : svgicons::disabledColor();
        const QPixmap normalPm = svgicons::pixmap(m_iconName, m_iconSize, normalColor);
        const QPixmap selectedPm = svgicons::pixmap(m_selectedIconName,
                                                    m_selectedIconSize, selectedColor);
        const int ihNormal = qRound(normalPm.height() / normalPm.devicePixelRatio());
        const int ihSelected = qRound(selectedPm.height() / selectedPm.devicePixelRatio());
        if (m_selectionProgress < 0.999) {
            p.save();
            p.setOpacity(1.0 - m_selectionProgress);
            applyIconTransform();
            p.drawPixmap(QPointF(x, (height() - ihNormal) / 2.0), normalPm);
            p.restore();
        }
        if (m_selectionProgress > 0.001) {
            p.save();
            p.setOpacity(m_selectionProgress);
            applyIconTransform();
            p.drawPixmap(QPointF(x, (height() - ihSelected) / 2.0), selectedPm);
            p.restore();
        }
        x += iw + 5;
    } else {
        if (svgIcon) {
            QColor iconColor = svgicons::normalColor();
            if (!isEnabled())
                iconColor = svgicons::disabledColor();
            else if (m_animatedSelection)
                iconColor = blendColor(svgicons::normalColor(), svgicons::activeColor(),
                                       m_selectionProgress);
            else if (m_quietSelection)
                iconColor = svgicons::normalColor();
            else if (isChecked())
                iconColor = svgicons::hoverColor();
            else if (m_hover)
                iconColor = svgicons::hoverColor();
            iconPixmap = svgicons::pixmap(m_iconName, m_iconSize, iconColor);
        } else {
            iconPixmap = m_pixmap;
        }
        if (!iconPixmap.isNull()) {
            const int ih = qRound(iconPixmap.height() / iconPixmap.devicePixelRatio());
            const qreal y = (height() - ih) / 2.0;
            p.save();
            applyIconTransform();
            p.drawPixmap(QPointF(x, y), iconPixmap);
            p.restore();
            x += iw + 5;
        }
    }

    if (!m_label.isEmpty()) {
        p.setFont(m_labelFont);
        const QColor labelColor = !isEnabled() ? kDisabledInk : kInk;
        p.setPen(labelColor);
        p.drawText(QRectF(x, 0.0, width() - x - m_hPadding, height()),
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
