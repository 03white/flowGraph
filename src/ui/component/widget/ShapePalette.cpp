#include "ui/component/widget/ShapePalette.h"

#include "ui/component/icon/IconFactory.h"

#include <QAbstractButton>
#include <QApplication>
#include <QDrag>
#include <QEnterEvent>
#include <QEvent>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QResizeEvent>

namespace {
constexpr int kCell = 40;
constexpr int kHSpace = 4;
constexpr int kVSpace = 4;
constexpr int kIconSize = 26;
const QColor kHover(0xF2, 0xF3, 0xF5);
const char *kMimeType = "application/x-flowgraph-shape";

QColor kindColor(shapes::Kind kind)
{
    static const QColor palette[] = {
        QColor(0x4A, 0x7A, 0xF0), QColor(0xF5, 0x9A, 0x23), QColor(0x2E, 0xA5, 0x5F),
        QColor(0xE8, 0x50, 0x3A), QColor(0xA8, 0x55, 0xF7), QColor(0x14, 0xB8, 0xA6),
        QColor(0xEC, 0x48, 0x99),
    };
    return palette[int(kind) % 7];
}
}

class ShapePalette::Item : public QAbstractButton
{
public:
    Item(shapes::Kind kind, QWidget *parent)
        : QAbstractButton(parent)
        , m_kind(kind)
    {
        setFixedSize(kCell, kCell);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
        setToolTip(shapes::label(kind));
        updateIcons();
    }

    shapes::Kind kind() const { return m_kind; }

    void setColored(bool colored)
    {
        if (m_colored == colored)
            return;
        m_colored = colored;
        updateIcons();
        update();
    }

    void updateIcons()
    {
        if (m_colored) {
            const QColor color = kindColor(m_kind);
            m_icon = icons::shape(m_kind, kIconSize, color, 1.7);
            m_iconHover = icons::shape(m_kind, kIconSize, color, 2.0);
        } else {
            m_icon = icons::shape(m_kind, kIconSize, icons::kInk, 1.6);
            m_iconHover = icons::shape(m_kind, kIconSize, icons::kAccent, 1.8);
        }
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event)
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform, true);

        if (m_hover) {
            p.setPen(Qt::NoPen);
            p.setBrush(kHover);
            p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 8, 8);
        }

        const QPixmap &pm = m_hover ? m_iconHover : m_icon;
        p.drawPixmap(QPointF((width() - kIconSize) / 2.0, (height() - kIconSize) / 2.0), pm);
    }

    void enterEvent(QEnterEvent *event) override
    {
        m_hover = true;
        update();
        QAbstractButton::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override
    {
        m_hover = false;
        update();
        QAbstractButton::leaveEvent(event);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton)
            m_pressPos = event->position().toPoint();
        QAbstractButton::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (!(event->buttons() & Qt::LeftButton))
            return;
        if ((event->position().toPoint() - m_pressPos).manhattanLength()
            < QApplication::startDragDistance())
            return;

        auto *drag = new QDrag(this);
        auto *mime = new QMimeData;
        mime->setData(QString::fromLatin1(kMimeType),
                      QByteArray::number(int(m_kind)));
        drag->setMimeData(mime);
        drag->setPixmap(m_icon);
        drag->setHotSpot(QPoint(kIconSize / 2, kIconSize / 2));
        m_dragging = true;
        drag->exec(Qt::CopyAction);
        m_dragging = false;
        setDown(false);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (m_dragging) {
            event->accept();
            return;
        }
        QAbstractButton::mouseReleaseEvent(event);
    }

private:
    shapes::Kind m_kind;
    QPixmap m_icon;
    QPixmap m_iconHover;
    QPoint m_pressPos;
    bool m_hover = false;
    bool m_dragging = false;
    bool m_colored = false;
};

ShapePalette::ShapePalette(const QVector<shapes::Kind> &kinds, int columns, QWidget *parent)
    : QWidget(parent)
    , m_defaultColumns(qMax(1, columns))
{
    QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
    setKinds(kinds);
}

void ShapePalette::rebuild()
{
    for (Item *item : m_items) {
        item->hide();
        delete item;
    }
    m_items.clear();

    for (const shapes::Kind kind : m_kinds) {
        auto *item = new Item(kind, this);
        item->setColored(m_colored);
        connect(item, &QAbstractButton::clicked, this, [this, item] {
            emit shapeActivated(item->kind());
        });
        item->show();
        m_items << item;
    }
    setFilter(m_filter);
}

int ShapePalette::doLayout(int width, bool apply) const
{
    const int availW = qMax(kCell, width);
    int x = 0;
    int y = 0;
    bool any = false;
    for (Item *item : m_items) {
        if (item->isHidden())
            continue;
        if (x > 0 && x + kCell > availW) {
            x = 0;
            y += kCell + kVSpace;
        }
        if (apply)
            item->setGeometry(x, y, kCell, kCell);
        x += kCell + kHSpace;
        any = true;
    }
    return any ? (y + kCell) : 0;
}

int ShapePalette::heightForWidth(int width) const
{
    return doLayout(width, false);
}

QSize ShapePalette::sizeHint() const
{
    const int defaultW = m_defaultColumns * kCell + (m_defaultColumns - 1) * kHSpace;
    const int w = width() > 0 ? width() : defaultW;
    return QSize(w, heightForWidth(w));
}

QSize ShapePalette::minimumSizeHint() const
{
    const int w = width() > 0 ? width() : kCell;
    return QSize(kCell, heightForWidth(w));
}

void ShapePalette::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    const int h = doLayout(width(), true);
    if (h != m_lastLayoutHeight) {
        m_lastLayoutHeight = h;
        updateGeometry();
    }
}

void ShapePalette::setKinds(const QVector<shapes::Kind> &kinds)
{
    m_kinds = kinds;
    rebuild();
}

void ShapePalette::setFilter(const QString &text)
{
    m_filter = text;
    for (Item *item : m_items) {
        const bool match = text.isEmpty()
                           || shapes::label(item->kind()).contains(text, Qt::CaseInsensitive);
        item->setVisible(match);
    }
    const int h = doLayout(width() > 0 ? width()
                                       : (m_defaultColumns * kCell + (m_defaultColumns - 1) * kHSpace),
                           true);
    m_lastLayoutHeight = h;
    updateGeometry();
}

void ShapePalette::setColored(bool colored)
{
    m_colored = colored;
    for (Item *item : m_items)
        item->setColored(colored);
}

void ShapePalette::clearFilter()
{
    setFilter(QString());
}

bool ShapePalette::hasVisibleItems() const
{
    for (const Item *item : m_items) {
        if (!item->isHidden())
            return true;
    }
    return false;
}
