#include "ui/component/tab/NavTabBar.h"

#include "ui/component/icon/SvgIcon.h"

#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPropertyAnimation>
#include <QResizeEvent>

#include <cmath>

namespace {
constexpr int kTabGap = 4;
constexpr int kIndicatorDuration = 200;
const QColor kInk(0x4E, 0x59, 0x69);
const QColor kAccent(0x36, 0x68, 0xD8);
const QColor kHover(0x1F, 0x23, 0x29, 14);
}

NavTabBar::NavTabBar(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_Hover, true);
    setCursor(Qt::PointingHandCursor);
    setFixedHeight(m_height);

    m_indicatorAnim = new QPropertyAnimation(this, "indicatorRect", this);
    m_indicatorAnim->setDuration(kIndicatorDuration);
    m_indicatorAnim->setEasingCurve(QEasingCurve::OutCubic);
}

void NavTabBar::addTab(const QString &text)
{
    m_tabs << text;
    m_tabIcons << QString();
    m_tabIconHeights << 0;
    updateGeometry();
    if (m_tabs.size() == 1)
        updateIndicator(false);
    update();
}

void NavTabBar::addSvgTab(const QString &svgName, const QString &text, int svgHeight)
{
    m_tabs << text;
    m_tabIcons << svgName;
    m_tabIconHeights << svgHeight;
    updateGeometry();
    if (m_tabs.size() == 1)
        updateIndicator(false);
    update();
}

void NavTabBar::setIndicatorRect(const QRectF &rect)
{
    if (m_indicatorRect == rect)
        return;
    m_indicatorRect = rect;
    update();
}

QRectF NavTabBar::targetIndicatorRect(int index) const
{
    if (index < 0 || index >= m_tabs.size())
        return QRectF();
    const auto geo = tabGeometry();
    if (index >= geo.size())
        return QRectF();
    const qreal x1 = geo.at(index).first;
    const qreal x2 = geo.at(index).second;
    const qreal w = m_compact ? 18 : 20;
    const qreal bottomGap = height() <= 32 ? 4.0 : 6.0;
    return QRectF((x1 + x2 - w) / 2.0, height() - bottomGap, w, 3);
}

void NavTabBar::updateIndicator(bool animate)
{
    const QRectF target = targetIndicatorRect(m_current);
    if (!animate || m_indicatorRect.isNull() || !isVisible()) {
        m_indicatorAnim->stop();
        setIndicatorRect(target);
        return;
    }
    if (m_indicatorRect == target)
        return;
    m_indicatorAnim->stop();
    m_indicatorAnim->setStartValue(m_indicatorRect);
    m_indicatorAnim->setEndValue(target);
    m_indicatorAnim->start();
}

void NavTabBar::setCurrentIndex(int index)
{
    if (index < 0 || index >= m_tabs.size() || index == m_current)
        return;
    m_current = index;
    updateIndicator(true);
    update();
    emit currentChanged(index);
}

void NavTabBar::setCompact(bool compact)
{
    m_compact = compact;
    m_padding = compact ? 10 : 18;
    m_height = compact ? 34 : 40;
    m_fontPixel = compact ? 13 : 15;
    setFixedHeight(m_height);
    updateGeometry();
    updateIndicator(false);
    update();
}

void NavTabBar::setBarHeight(int height)
{
    m_height = qMax(24, height);
    setFixedHeight(m_height);
    updateGeometry();
    updateIndicator(false);
    update();
}

void NavTabBar::setAlignment(Qt::Alignment alignment)
{
    m_align = alignment;
    updateIndicator(false);
    update();
}

int NavTabBar::tabWidth(int index) const
{
    if (index >= 0 && index < m_tabIcons.size() && !m_tabIcons.at(index).isEmpty()) {
        const QPixmap pm = svgicons::pixmapFitHeight(m_tabIcons.at(index),
                                                    m_tabIconHeights.at(index));
        if (!pm.isNull()) {
            const int logicalW = qRound(pm.width() / pm.devicePixelRatio());
            return logicalW + m_padding * 2;
        }
    }
    QFont f = font();
    f.setPixelSize(m_fontPixel);
    const QFontMetrics fm(f);
    return fm.horizontalAdvance(m_tabs.at(index)) + m_padding * 2;
}

QVector<QPair<qreal, qreal>> NavTabBar::tabGeometry() const
{
    QVector<QPair<qreal, qreal>> geo;
    int total = 0;
    for (int i = 0; i < m_tabs.size(); ++i) {
        total += tabWidth(i);
        if (i > 0)
            total += kTabGap;
    }

    const bool left = m_align & Qt::AlignLeft;
    qreal x = left ? 0.0 : std::round((width() - total) / 2.0);
    for (int i = 0; i < m_tabs.size(); ++i) {
        const int w = tabWidth(i);
        geo.append({x, x + w});
        x += w + kTabGap;
    }
    return geo;
}

QSize NavTabBar::sizeHint() const
{
    int total = 0;
    for (int i = 0; i < m_tabs.size(); ++i) {
        total += tabWidth(i);
        if (i > 0)
            total += kTabGap;
    }
    return QSize(total, m_height);
}

int NavTabBar::tabAt(const QPointF &pos) const
{
    const auto geo = tabGeometry();
    for (int i = 0; i < geo.size(); ++i) {
        if (pos.x() >= geo.at(i).first && pos.x() <= geo.at(i).second)
            return i;
    }
    return -1;
}

void NavTabBar::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing
                     | QPainter::SmoothPixmapTransform, true);

    const auto geo = tabGeometry();
    QFont baseFont = font();
    baseFont.setPixelSize(m_fontPixel);

    const int hoverPad = height() <= 32 ? 3 : 6;
    const qreal labelBottomTrim = height() <= 32 ? 2.0 : 0.0;

    for (int i = 0; i < m_tabs.size(); ++i) {
        const qreal x1 = geo.at(i).first;
        const qreal x2 = geo.at(i).second;
        const QRectF tabRect(x1, 0, x2 - x1, height());
        const QRectF labelRect = tabRect.adjusted(0, 0, 0, -labelBottomTrim);

        const bool active = i == m_current;
        if (m_hover == i && !active) {
            p.setPen(Qt::NoPen);
            p.setBrush(kHover);
            p.drawRoundedRect(tabRect.adjusted(0, hoverPad, 0, -hoverPad), 6, 6);
        }

        const bool hasSvg = i < m_tabIcons.size() && !m_tabIcons.at(i).isEmpty();
        bool drewSvg = false;
        if (hasSvg) {
            const QPixmap pm = svgicons::pixmapFitHeight(m_tabIcons.at(i),
                                                         m_tabIconHeights.at(i));
            if (!pm.isNull()) {
                const int pw = qRound(pm.width() / pm.devicePixelRatio());
                const int ph = qRound(pm.height() / pm.devicePixelRatio());
                const qreal px = labelRect.center().x() - pw / 2.0;
                const qreal py = labelRect.center().y() - ph / 2.0;
                p.drawPixmap(QPointF(px, py), pm);
                drewSvg = true;
            }
        }
        if (!drewSvg) {
            QFont f = baseFont;
            f.setWeight(active ? QFont::DemiBold : QFont::Normal);
            p.setFont(f);
            p.setPen(active ? kAccent : kInk);
            p.drawText(labelRect, Qt::AlignCenter, m_tabs.at(i));
        }
    }

    // 选中指示条：由动画属性驱动，从原页签平滑滑到目标页签
    if (m_indicatorRect.isNull())
        m_indicatorRect = targetIndicatorRect(m_current);
    if (!m_indicatorRect.isEmpty()) {
        p.setPen(Qt::NoPen);
        p.setBrush(kAccent);
        p.drawRoundedRect(m_indicatorRect, 1.5, 1.5);
    }
}

void NavTabBar::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    // 尺寸变化（窗口缩放/首次布局）时直接对齐到当前页签，避免错位
    updateIndicator(false);
}

void NavTabBar::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton)
        return;
    const int index = tabAt(event->position());
    if (index >= 0)
        setCurrentIndex(index);
}

void NavTabBar::mouseMoveEvent(QMouseEvent *event)
{
    const int index = tabAt(event->position());
    if (index != m_hover) {
        m_hover = index;
        setCursor(index >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }
}

void NavTabBar::leaveEvent(QEvent *event)
{
    Q_UNUSED(event)
    if (m_hover != -1) {
        m_hover = -1;
        update();
    }
}
