#include "DocumentTabBar.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QTabBar>
#include <QToolButton>

namespace {

// QTabBar 子类：跟踪 hover，并在 hover / 选中标签底部左右两侧补绘 Chrome 式外扩粘着脚
class DocTabBar : public QTabBar
{
public:
    explicit DocTabBar(QWidget *parent = nullptr)
        : QTabBar(parent)
    {
        setMouseTracking(true);
    }

    QSize sizeHint() const override
    {
        QSize s = QTabBar::sizeHint();
        s.rwidth() += 6;
        return s;
    }

protected:
    void mouseMoveEvent(QMouseEvent *event) override
    {
        const int index = tabAt(event->position().toPoint());
        if (index != m_hover) {
            m_hover = index;
            update();
        }
        QTabBar::mouseMoveEvent(event);
    }

    void leaveEvent(QEvent *event) override
    {
        if (m_hover != -1) {
            m_hover = -1;
            update();
        }
        QTabBar::leaveEvent(event);
    }

    void paintEvent(QPaintEvent *event) override
    {
        QTabBar::paintEvent(event);
        const int current = currentIndex();
        auto drawFlare = [this](int index, const QColor &color) {
            if (index < 0 || index >= count())
                return;
            const QRect r = tabRect(index);
            if (r.isEmpty())
                return;
            const qreal bottom = r.bottom() + 0.5;
            const qreal flare = 5.0;
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setPen(Qt::NoPen);
            p.setBrush(color);

            QPainterPath left;
            left.moveTo(r.left(), bottom - flare);
            left.quadTo(r.left(), bottom, r.left() - flare, bottom);
            left.lineTo(r.left(), bottom);
            left.closeSubpath();
            p.drawPath(left);

            QPainterPath right;
            right.moveTo(r.right() + 1, bottom - flare);
            right.quadTo(r.right() + 1, bottom, r.right() + 1 + flare, bottom);
            right.lineTo(r.right() + 1, bottom);
            right.closeSubpath();
            p.drawPath(right);
        };
        if (m_hover >= 0 && m_hover != current)
            drawFlare(m_hover, QColor(0xF4, 0xF5, 0xF7));
        if (current >= 0)
            drawFlare(current, QColor(0xFF, 0xFF, 0xFF));
    }

private:
    int m_hover = -1;
};

} // namespace

DocumentTabBar::DocumentTabBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("DocumentTabBar"));
    setAttribute(Qt::WA_StyledBackground, true);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(6, 0, 2, 0);
    layout->setSpacing(2);

    m_tabs = new DocTabBar(this);
    m_tabs->setObjectName(QStringLiteral("DocTabs"));
    m_tabs->setDrawBase(false);
    m_tabs->setExpanding(false);
    m_tabs->setMovable(true);
    m_tabs->setTabsClosable(false);
    m_tabs->setElideMode(Qt::ElideRight);
    m_tabs->setUsesScrollButtons(true);
    m_tabs->setFocusPolicy(Qt::NoFocus);
    m_tabs->setFixedHeight(36);
    m_tabs->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    m_tabs->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tabs->installEventFilter(this);
    layout->addWidget(m_tabs);

    m_addButton = new QToolButton(this);
    m_addButton->setObjectName(QStringLiteral("DocTabAddButton"));
    m_addButton->setText(QStringLiteral("+"));
    m_addButton->setToolTip(QStringLiteral("新建标签页 (Ctrl+N)"));
    m_addButton->setCursor(Qt::PointingHandCursor);
    m_addButton->setFocusPolicy(Qt::NoFocus);
    m_addButton->setFixedSize(24, 24);
    layout->addWidget(m_addButton, 0, Qt::AlignVCenter);
    layout->addStretch(1);

    connect(m_addButton, &QToolButton::clicked, this, &DocumentTabBar::addRequested);
    connect(m_tabs, &QTabBar::currentChanged, this, &DocumentTabBar::currentChanged);
    connect(m_tabs, &QTabBar::tabCloseRequested, this, &DocumentTabBar::closeRequested);
    connect(m_tabs, &QTabBar::tabMoved, this, &DocumentTabBar::tabMoveRequested);
    connect(m_tabs, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        const int index = m_tabs->tabAt(pos);
        emit contextMenuRequested(index, m_tabs->mapToGlobal(pos));
    });
}

void DocumentTabBar::addTab(const QString &title)
{
    const int index = m_tabs->addTab(title);
    m_tabs->setTabToolTip(index, title);
    installCloseButton(index);
}

void DocumentTabBar::insertTab(int index, const QString &title)
{
    m_tabs->insertTab(index, title);
    m_tabs->setTabToolTip(index, title);
    installCloseButton(index);
}

void DocumentTabBar::installCloseButton(int index)
{
    if (index < 0 || index >= m_tabs->count())
        return;
    auto *button = new QToolButton(m_tabs);
    button->setObjectName(QStringLiteral("DocTabCloseButton"));
    button->setText(QStringLiteral("×"));
    button->setToolTip(QStringLiteral("关闭标签 (Ctrl+W)"));
    button->setCursor(Qt::PointingHandCursor);
    button->setFocusPolicy(Qt::NoFocus);
    button->setFixedSize(16, 16);
    connect(button, &QToolButton::clicked, this, [this, button] {
        for (int i = 0; i < m_tabs->count(); ++i) {
            if (m_tabs->tabButton(i, QTabBar::RightSide) == button) {
                emit closeRequested(i);
                break;
            }
        }
    });
    m_tabs->setTabButton(index, QTabBar::RightSide, button);
}

void DocumentTabBar::removeTab(int index)
{
    if (index >= 0 && index < m_tabs->count())
        m_tabs->removeTab(index);
}

void DocumentTabBar::setCurrentIndex(int index)
{
    if (index >= 0 && index < m_tabs->count())
        m_tabs->setCurrentIndex(index);
}

int DocumentTabBar::currentIndex() const
{
    return m_tabs->currentIndex();
}

int DocumentTabBar::count() const
{
    return m_tabs->count();
}

void DocumentTabBar::setTabLabel(int index, const QString &title, const QString &tooltip)
{
    if (index < 0 || index >= m_tabs->count())
        return;
    m_tabs->setTabText(index, title);
    m_tabs->setTabToolTip(index, tooltip.isEmpty() ? title : tooltip);
}

void DocumentTabBar::setTabClosable(int index, bool closable)
{
    if (index < 0 || index >= m_tabs->count())
        return;
    if (closable)
        installCloseButton(index);
    else
        m_tabs->setTabButton(index, QTabBar::RightSide, nullptr);
}

bool DocumentTabBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_tabs && event->type() == QEvent::MouseButtonRelease) {
        auto *mouseEvent = static_cast<QMouseEvent *>(event);
        if (mouseEvent->button() == Qt::MiddleButton) {
            const int index = m_tabs->tabAt(mouseEvent->position().toPoint());
            if (index >= 0) {
                emit closeRequested(index);
                return true;
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}
