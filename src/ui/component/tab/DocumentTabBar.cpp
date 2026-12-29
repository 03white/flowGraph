#include "ui/component/tab/DocumentTabBar.h"

#include "ui/component/popup/ContextMenu.h"
#include "ui/component/button/IconButton.h"
#include "ui/component/icon/SvgIcon.h"

#include <QAction>
#include <QEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QTabBar>
#include <QToolButton>

namespace {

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
        if (count() > 0) {
            int total = 0;
            for (int i = 0; i < count(); ++i)
                total += tabSizeHint(i).width();
            s.setWidth(total);
        }
        return s;
    }

    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    QSize tabSizeHint(int index) const override
    {
        QSize s = QTabBar::tabSizeHint(index);
        const int h = height() > 0 ? height() : 32;
        s.setHeight(qMax(24, h));
        return s;
    }
};

// 标签融合背景路径：顶部圆角 + 底部左右向外延展（Chrome 粘着脚），底部延伸到标题栏下沿
QPainterPath tabShapePath(const QRect &tab, qreal titleBarHeight, qreal topInset = 6.0,
                          qreal radius = 7.0, qreal flare = 8.0)
{
    const qreal x0 = tab.left();
    const qreal x1 = tab.right() + 1.0;
    const qreal top = tab.top() + topInset;
    const qreal bottom = titleBarHeight + 2.0; // 略超出底部，由控件边界裁剪保证底边完全填充
    QPainterPath path;
    path.moveTo(x0 + radius, top);
    path.quadTo(x0, top, x0, top + radius);
    path.lineTo(x0, bottom - flare);
    path.quadTo(x0, bottom, x0 - flare, bottom);
    path.lineTo(x1 + flare, bottom);
    path.quadTo(x1, bottom, x1, bottom - flare);
    path.lineTo(x1, top + radius);
    path.quadTo(x1, top, x1 - radius, top);
    path.closeSubpath();
    return path;
}

} // namespace

DocumentTabBar::DocumentTabBar(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("DocumentTabBar"));
    setAttribute(Qt::WA_StyledBackground, true);

    auto *layout = new QHBoxLayout(this);
    m_layout = layout;
    // 首标签左缘：Windows/自定义标题栏 8px；macOS 为原生红绿灯留出空间（同一标题栏区域）
#ifdef Q_OS_MACOS
    constexpr int kFirstTabLeftMargin = 78;
#else
    constexpr int kFirstTabLeftMargin = 8;
#endif
    m_leftMargin = kFirstTabLeftMargin;
    layout->setContentsMargins(m_leftMargin, 0, 4, 0);
    layout->setSpacing(0);
    m_leftMarginAnim = new QPropertyAnimation(this, "leftMargin", this);
    m_leftMarginAnim->setDuration(150);
    m_leftMarginAnim->setEasingCurve(QEasingCurve::OutCubic);

    m_tabs = new DocTabBar(this);
    m_tabs->setObjectName(QStringLiteral("DocTabs"));
    m_tabs->setDrawBase(false);
    m_tabs->setExpanding(false);
    m_tabs->setMovable(true);
    m_tabs->setTabsClosable(false);
    m_tabs->setElideMode(Qt::ElideRight);
    m_tabs->setUsesScrollButtons(true);
    m_tabs->setFocusPolicy(Qt::NoFocus);
    m_tabs->setFixedHeight(32);
    m_tabs->setIconSize(QSize(14, 14));
    m_tabs->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    m_tabs->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tabs->setMouseTracking(true);
    m_tabs->installEventFilter(this);
    layout->addWidget(m_tabs);

    m_addButton = new QToolButton(this);
    m_addButton->setObjectName(QStringLiteral("DocTabAddButton"));
    m_addButton->setText(QStringLiteral("新建流程图"));
    m_addButton->setIcon(QIcon(svgicons::pixmap(QStringLiteral("plus"), 12,
                                                svgicons::normalColor())));
    m_addButton->setIconSize(QSize(12, 12));
    m_addButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_addButton->setToolTip(QStringLiteral("新建流程图（下拉选择空白尺寸或模板，Ctrl+N 直接新建）"));
    m_addButton->setCursor(Qt::PointingHandCursor);
    m_addButton->setFocusPolicy(Qt::NoFocus);
    m_addButton->setFixedHeight(26);
    m_addButton->setPopupMode(QToolButton::InstantPopup);
    m_addButton->installEventFilter(this);

    auto *menu = new ContextMenu(m_addButton);
    QAction *blankA4L = menu->addAction(QStringLiteral("空白流程图（A4 横向）"));
    QAction *blankA4P = menu->addAction(QStringLiteral("空白流程图（A4 纵向）"));
    QAction *blankA3L = menu->addAction(QStringLiteral("空白流程图（A3 横向）"));
    menu->addSeparator();
    QAction *tpl1 = menu->addAction(QStringLiteral("基本业务流程图"));
    QAction *tpl2 = menu->addAction(QStringLiteral("审批流"));
    QAction *tpl3 = menu->addAction(QStringLiteral("系统架构图"));
    connect(blankA4L, &QAction::triggered, this,
            [this] { emit newBlankRequested(QStringLiteral("A4-landscape")); });
    connect(blankA4P, &QAction::triggered, this,
            [this] { emit newBlankRequested(QStringLiteral("A4-portrait")); });
    connect(blankA3L, &QAction::triggered, this,
            [this] { emit newBlankRequested(QStringLiteral("A3-landscape")); });
    connect(tpl1, &QAction::triggered, this, [this] { emit newTemplateRequested(0); });
    connect(tpl2, &QAction::triggered, this, [this] { emit newTemplateRequested(1); });
    connect(tpl3, &QAction::triggered, this, [this] { emit newTemplateRequested(2); });
    m_addButton->setMenu(menu);
    m_addButton->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    layout->addWidget(m_addButton, 0, Qt::AlignBottom);
    layout->addStretch(1);

    connect(m_addButton, &QToolButton::clicked, this, &DocumentTabBar::addRequested);
    connect(m_tabs, &QTabBar::currentChanged, this, &DocumentTabBar::currentChanged);
    connect(m_tabs, &QTabBar::currentChanged, this, [this](int) { update(); });
    connect(m_tabs, &QTabBar::tabCloseRequested, this, &DocumentTabBar::closeRequested);
    connect(m_tabs, &QTabBar::tabMoved, this, &DocumentTabBar::tabMoveRequested);
    connect(m_tabs, &QTabBar::tabMoved, this, [this](int, int) { update(); });
    connect(m_tabs, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        const int index = m_tabs->tabAt(pos);
        emit contextMenuRequested(index, m_tabs->mapToGlobal(pos));
    });
}

void DocumentTabBar::setLeftMargin(int margin)
{
    margin = qMax(0, margin);
    if (m_leftMargin == margin)
        return;
    m_leftMargin = margin;
    if (m_layout)
        m_layout->setContentsMargins(m_leftMargin, 0, 4, 0);
    update();
}

void DocumentTabBar::setFirstTabInset(int margin, bool animate)
{
    margin = qMax(0, margin);
    if (!animate || !isVisible() || m_leftMargin == margin || !m_leftMarginAnim) {
        if (m_leftMarginAnim)
            m_leftMarginAnim->stop();
        setLeftMargin(margin);
        return;
    }
    m_leftMarginAnim->stop();
    m_leftMarginAnim->setStartValue(m_leftMargin);
    m_leftMarginAnim->setEndValue(margin);
    m_leftMarginAnim->start();
}

void DocumentTabBar::addTab(const QString &title)
{
    const int index = m_tabs->addTab(title);
    m_tabs->setTabToolTip(index, title);
    installCloseButton(index);
    m_tabs->updateGeometry();
    update();
}

void DocumentTabBar::insertTab(int index, const QString &title)
{
    m_tabs->insertTab(index, title);
    m_tabs->setTabToolTip(index, title);
    installCloseButton(index);
    m_tabs->updateGeometry();
    update();
}

void DocumentTabBar::installCloseButton(int index)
{
    if (index < 0 || index >= m_tabs->count())
        return;
    auto *button = new IconButton(m_tabs);
    button->setIconName(QStringLiteral("close"), 12);
    button->setToolTip(QStringLiteral("关闭标签 (Ctrl+W)"));
    button->setCursor(Qt::PointingHandCursor);
    button->setFocusPolicy(Qt::NoFocus);
    button->setFixedSize(18, 18);
    connect(button, &IconButton::clicked, this, [this, button] {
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
    if (index >= 0 && index < m_tabs->count()) {
        m_tabs->removeTab(index);
        m_tabs->updateGeometry();
        update();
    }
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
    m_tabs->updateGeometry();
    update();
}

void DocumentTabBar::setTabIcon(int index, const QIcon &icon)
{
    if (index < 0 || index >= m_tabs->count())
        return;
    m_tabs->setTabIcon(index, icon);
}

void DocumentTabBar::setTabClosable(int index, bool closable)
{
    if (index < 0 || index >= m_tabs->count())
        return;
    if (closable) {
        installCloseButton(index);
    } else {
        m_tabs->setTabButton(index, QTabBar::RightSide, nullptr);
    }
}

bool DocumentTabBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_addButton) {
        if (event->type() == QEvent::Enter) {
            m_addHover = true;
            update();
        } else if (event->type() == QEvent::Leave) {
            m_addHover = false;
            update();
        }
        return QWidget::eventFilter(watched, event);
    }
    if (watched == m_tabs) {
        if (event->type() == QEvent::MouseMove) {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
            const int index = m_tabs->tabAt(mouseEvent->position().toPoint());
            if (index != m_hoverIndex) {
                m_hoverIndex = index;
                update();
            }
        } else if (event->type() == QEvent::Leave) {
            if (m_hoverIndex != -1) {
                m_hoverIndex = -1;
                update();
            }
        } else if (event->type() == QEvent::MouseButtonRelease) {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
            if (mouseEvent->button() == Qt::MiddleButton) {
                const int index = m_tabs->tabAt(mouseEvent->position().toPoint());
                if (index >= 0) {
                    emit closeRequested(index);
                    return true;
                }
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

void DocumentTabBar::paintEvent(QPaintEvent *event)
{
    QWidget::paintEvent(event);
    if (!m_tabs)
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    const auto drawTab = [&](int index, const QColor &color) {
        if (index < 0 || index >= m_tabs->count())
            return;
        QRect tab = m_tabs->tabRect(index);
        tab.translate(m_tabs->mapTo(this, QPoint(0, 0)));
        if (tab.isEmpty() || !tab.intersects(rect()))
            return;
        p.setBrush(color);
        p.drawPath(tabShapePath(tab, height()));
    };

    if (m_hoverIndex >= 0 && m_hoverIndex != m_tabs->currentIndex())
        drawTab(m_hoverIndex, QColor(0xF7, 0xF8, 0xFA));
    if (m_addHover && m_addButton) {
        const QRect br = m_addButton->geometry();
        p.setBrush(QColor(0xF7, 0xF8, 0xFA));
        p.drawPath(tabShapePath(br, height(), 0.0));
    }
    // 选中标签：纯白底 + 极轻外投影，与加深后的标题栏背景拉开层次
    const int current = m_tabs->currentIndex();
    if (current >= 0 && current < m_tabs->count()) {
        QRect tab = m_tabs->tabRect(current);
        tab.translate(m_tabs->mapTo(this, QPoint(0, 0)));
        if (!tab.isEmpty() && tab.intersects(rect())) {
            for (int i = 3; i >= 1; --i) {
                const QColor shadow(0x1F, 0x23, 0x29, 6 + (3 - i) * 4);
                p.setBrush(shadow);
                p.drawPath(tabShapePath(tab.adjusted(-i * 0.5, -i * 0.5 + 1.0,
                                                     i * 0.5, 0.0), height()));
            }
        }
    }
    drawTab(current, QColor(0xFF, 0xFF, 0xFF));
}
