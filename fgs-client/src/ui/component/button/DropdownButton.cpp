#include "ui/component/button/DropdownButton.h"

#include "ui/component/icon/SvgIcon.h"

#include <QAction>
#include <QEnterEvent>
#include <QEvent>
#include <QFontMetrics>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QPropertyAnimation>

namespace {
constexpr int kHeight = 28;
constexpr int kLeftPad = 8;
constexpr int kRightPad = 8;
constexpr int kIndicatorWidth = 10;
const QColor kInk(0x1F, 0x23, 0x29);
const QColor kDisabledInk(0xA9, 0xAF, 0xB8);
const QColor kHover(0xF2, 0xF3, 0xF5);
const QColor kOpenBg(0xE5, 0xE7, 0xEB);
const QColor kOpenBorder(0xD9, 0xDD, 0xE3);
const QColor kAccent(0x36, 0x68, 0xD8);
const QColor kIndicator(0x86, 0x90, 0x9C);
} // namespace

DropdownButton::DropdownButton(QWidget *parent)
    : QAbstractButton(parent)
{
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::NoFocus);
    m_labelFont = font();
    m_labelFont.setPixelSize(13);

    m_angleAnim = new QPropertyAnimation(this, "indicatorAngle", this);
    m_angleAnim->setDuration(160);
    m_angleAnim->setEasingCurve(QEasingCurve::OutCubic);

    connect(this, &QAbstractButton::clicked, this, [this] { popupMenu(); });
}

void DropdownButton::setIconName(const QString &name, int size)
{
    m_iconName = name;
    m_iconSize = size;
    m_icon = QIcon();
    m_activeIcon = QIcon();
    updateGeometry();
    update();
}

void DropdownButton::setIcon(const QIcon &icon)
{
    m_iconName.clear();
    m_icon = icon;
    m_activeIcon = QIcon();
    updateGeometry();
    update();
}

void DropdownButton::setLabel(const QString &label)
{
    m_label = label;
    updateGeometry();
    update();
}

void DropdownButton::setIconOnly(bool iconOnly)
{
    if (m_iconOnly == iconOnly)
        return;
    m_iconOnly = iconOnly;
    if (m_iconOnly)
        m_label.clear();
    updateGeometry();
    update();
}

void DropdownButton::setSelectionUpdatesLabel(bool enabled)
{
    if (m_updateLabel == enabled)
        return;
    m_updateLabel = enabled;
    updateGeometry();
    update();
}

void DropdownButton::setMenu(QMenu *menu, bool syncSelection)
{
    m_menu = menu;
    m_syncSelection = syncSelection;
    if (!menu)
        return;

    connect(menu, &QMenu::aboutToShow, this, [this] { setOpen(true); });
    connect(menu, &QMenu::aboutToHide, this, [this] { setOpen(false); });
    connect(menu, &QMenu::triggered, this, [this](QAction *action) {
        if (!m_syncSelection || !m_menu)
            return;
        const int index = actionable().indexOf(action);
        if (index >= 0)
            setCurrentIndex(index);
    });
}

QList<QAction *> DropdownButton::actionable() const
{
    QList<QAction *> list;
    if (!m_menu)
        return list;
    for (QAction *action : m_menu->actions()) {
        if (action && !action->isSeparator())
            list.append(action);
    }
    return list;
}

void DropdownButton::setCurrentIndex(int index)
{
    const QList<QAction *> list = actionable();
    if (index < 0 || index >= list.size())
        return;
    const bool changed = index != m_currentIndex;
    m_currentIndex = index;

    QAction *action = list.at(index);
    const QString svgName = action->property("fgIcon").toString();
    m_activeIcon = QIcon();
    if (!svgName.isEmpty()) {
        m_iconName = svgName;
        m_icon = QIcon();
    } else if (!action->icon().isNull()) {
        m_iconName.clear();
        m_icon = action->icon();
        const QVariant activeVariant = action->property("fgActiveIcon");
        if (activeVariant.canConvert<QIcon>())
            m_activeIcon = activeVariant.value<QIcon>();
    }
    if (!m_iconOnly && m_updateLabel && !action->text().isEmpty())
        m_label = action->text();
    updateGeometry();
    update();
    if (changed)
        emit currentIndexChanged(index);
}

int DropdownButton::count() const
{
    return actionable().size();
}

QString DropdownButton::itemText(int index) const
{
    const QList<QAction *> list = actionable();
    if (index < 0 || index >= list.size())
        return QString();
    return list.at(index)->text();
}

QVariant DropdownButton::itemData(int index) const
{
    const QList<QAction *> list = actionable();
    if (index < 0 || index >= list.size())
        return QVariant();
    return list.at(index)->data();
}

int DropdownButton::findText(const QString &text) const
{
    const QList<QAction *> list = actionable();
    for (int i = 0; i < list.size(); ++i) {
        if (list.at(i)->text() == text)
            return i;
    }
    return -1;
}

QString DropdownButton::currentText() const
{
    return itemText(m_currentIndex);
}

QVariant DropdownButton::currentData() const
{
    return itemData(m_currentIndex);
}

void DropdownButton::popupMenu()
{
    if (!m_menu)
        return;
    m_menu->popup(mapToGlobal(QPoint(0, height() + 5)));
}

void DropdownButton::setIndicatorAngle(qreal angle)
{
    if (qFuzzyCompare(m_indicatorAngle + 1.0, angle + 1.0))
        return;
    m_indicatorAngle = angle;
    update();
}

void DropdownButton::setOpen(bool open)
{
    if (m_open == open)
        return;
    m_open = open;
    m_angleAnim->stop();
    if (!isVisible() || !isEnabled()) {
        setIndicatorAngle(open ? 180.0 : 0.0);
    } else {
        m_angleAnim->setStartValue(m_indicatorAngle);
        m_angleAnim->setEndValue(open ? 180.0 : 0.0);
        m_angleAnim->start();
    }
    update();
}

int DropdownButton::iconWidth() const
{
    if (!m_iconName.isEmpty())
        return m_iconSize;
    if (!m_icon.isNull())
        return m_iconSize;
    return 0;
}

QSize DropdownButton::sizeHint() const
{
    const int textWidth = m_label.isEmpty()
                              ? 0
                              : QFontMetrics(m_labelFont).horizontalAdvance(m_label);
    const int iw = iconWidth();
    int width = kLeftPad;
    if (iw > 0)
        width += iw;
    if (!m_label.isEmpty())
        width += (iw > 0 ? 5 : 0) + textWidth;
    if (iw > 0 || !m_label.isEmpty())
        width += 4;
    width += kIndicatorWidth + kRightPad;
    return QSize(width, kHeight);
}

void DropdownButton::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing
                     | QPainter::SmoothPixmapTransform, true);

    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    if (m_open && isEnabled()) {
        p.setPen(QPen(kOpenBorder, 1));
        p.setBrush(kOpenBg);
        p.drawRoundedRect(r, 6, 6);
    } else if (m_hover && isEnabled()) {
        p.setPen(Qt::NoPen);
        p.setBrush(kHover);
        p.drawRoundedRect(r, 6, 6);
    }

    // 内容（图标 + 文字 + 指示器）作为整体在按钮内居中；超宽时对文字右省略，不向左侧溢出裁切
    const QFontMetrics fm(m_labelFont);
    const int iw = iconWidth();
    const int fixedExtra = kLeftPad + kRightPad + iw + (iw > 0 && !m_label.isEmpty() ? 5 : 0)
                           + (iw > 0 || !m_label.isEmpty() ? 4 : 0) + kIndicatorWidth;
    const int maxTextWidth = qMax(0, width() - fixedExtra);
    const QString drawLabel = m_label.isEmpty()
                                  ? QString()
                                  : fm.elidedText(m_label, Qt::ElideRight, maxTextWidth);
    const int textWidth = drawLabel.isEmpty() ? 0 : fm.horizontalAdvance(drawLabel);
    int contentWidth = iw;
    if (!drawLabel.isEmpty()) {
        contentWidth += (iw > 0 ? 5 : 0) + textWidth;
    }
    if (iw > 0 || !drawLabel.isEmpty())
        contentWidth += 4;
    contentWidth += kIndicatorWidth;

    qreal x = qMax<qreal>(kLeftPad, (width() - contentWidth) / 2.0);
    if (iw > 0) {
        const qreal iy = (height() - iw) / 2.0;
        if (!m_iconName.isEmpty()) {
            QColor color = svgicons::normalColor();
            if (!isEnabled())
                color = svgicons::disabledColor();
            else if (m_open)
                color = svgicons::hoverColor();
            else if (m_hover)
                color = svgicons::hoverColor();
            p.drawPixmap(QPointF(x, iy), svgicons::pixmap(m_iconName, m_iconSize, color));
        } else if (m_open && isEnabled() && !m_activeIcon.isNull()) {
            m_activeIcon.paint(&p, QRect(qRound(x), qRound(iy), iw, iw), Qt::AlignCenter, QIcon::Normal);
        } else {
            const QIcon::Mode mode = isEnabled() ? QIcon::Normal : QIcon::Disabled;
            m_icon.paint(&p, QRect(qRound(x), qRound(iy), iw, iw), Qt::AlignCenter, mode);
        }
        x += iw + 5;
    }

    if (!drawLabel.isEmpty()) {
        p.setFont(m_labelFont);
        const QColor labelColor = !isEnabled() ? kDisabledInk : kInk;
        p.setPen(labelColor);
        p.drawText(QRectF(x, 0.0, textWidth + 1.0, height()),
                   Qt::AlignVCenter | Qt::AlignLeft, drawLabel);
    }

    // 右侧下拉指示器：紧跟文字 4px，随菜单展开状态旋转（0° 朝下，180° 朝上）
    const QColor chevronColor = !isEnabled()
                                    ? svgicons::disabledColor()
                                    : (m_open ? kInk : (m_hover ? kInk : kIndicator));
    const qreal cx = x + (drawLabel.isEmpty() ? 0.0 : textWidth) + 4.0
                     + kIndicatorWidth / 2.0;
    const qreal cy = height() / 2.0 + 0.5;
    p.save();
    p.translate(cx, cy);
    p.rotate(m_indicatorAngle);
    p.setPen(QPen(chevronColor, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    QPainterPath arrow;
    arrow.moveTo(-4.2, -2.2);
    arrow.lineTo(0, 2.2);
    arrow.lineTo(4.2, -2.2);
    p.drawPath(arrow);
    p.restore();
}

void DropdownButton::enterEvent(QEnterEvent *event)
{
    m_hover = true;
    update();
    QAbstractButton::enterEvent(event);
}

void DropdownButton::leaveEvent(QEvent *event)
{
    m_hover = false;
    update();
    QAbstractButton::leaveEvent(event);
}

void DropdownButton::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::EnabledChange) {
        if (!isEnabled() && m_open && m_menu)
            m_menu->hide();
        update();
    }
    QAbstractButton::changeEvent(event);
}
