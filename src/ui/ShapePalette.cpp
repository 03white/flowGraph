#include "ShapePalette.h"

#include "IconFactory.h"

#include <QAbstractButton>
#include <QApplication>
#include <QDrag>
#include <QEnterEvent>
#include <QEvent>
#include <QGridLayout>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>

namespace {
constexpr int kCell = 36;
constexpr int kIconSize = 24;
const QColor kHover(0xF2, 0xF3, 0xF5);
const char *kMimeType = "application/x-flowgraph-shape";
}

class ShapePalette::Item : public QAbstractButton
{
public:
    Item(shapes::Kind kind, QWidget *parent)
        : QAbstractButton(parent)
        , m_kind(kind)
        , m_icon(icons::shape(kind, kIconSize))
        , m_iconHover(icons::shape(kind, kIconSize, icons::kAccent, 1.6))
    {
        setFixedSize(kCell, kCell);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
        setToolTip(shapes::label(kind));
    }

    shapes::Kind kind() const { return m_kind; }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event)
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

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
};

ShapePalette::ShapePalette(const QVector<shapes::Kind> &kinds, int columns, QWidget *parent)
    : QWidget(parent)
    , m_columns(columns)
{
    m_grid = new QGridLayout(this);
    m_grid->setContentsMargins(0, 0, 0, 0);
    m_grid->setHorizontalSpacing(2);
    m_grid->setVerticalSpacing(2);
    setKinds(kinds);
}

void ShapePalette::rebuild()
{
    for (Item *item : m_items) {
        m_grid->removeWidget(item);
        delete item;
    }
    m_items.clear();

    for (int i = 0; i < m_kinds.size(); ++i) {
        auto *item = new Item(m_kinds.at(i), this);
        connect(item, &QAbstractButton::clicked, this, [this, item] {
            emit shapeActivated(item->kind());
        });
        m_grid->addWidget(item, i / m_columns, i % m_columns, Qt::AlignLeft | Qt::AlignTop);
        m_items << item;
    }
    m_grid->setColumnStretch(m_columns, 1);
    setFilter(m_filter);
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
