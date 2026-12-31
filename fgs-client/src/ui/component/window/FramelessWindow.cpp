#include "ui/component/window/FramelessWindow.h"

#ifndef Q_OS_WIN
#include <QShowEvent>
#include <QTimer>
#include <QWindow>
#endif
#ifdef Q_OS_MACOS
#include <objc/message.h>
#include <objc/runtime.h>
#endif

#ifdef Q_OS_WIN
#include <QAbstractButton>
#include <QEnterEvent>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWindow>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>

#include <cmath>

namespace {
enum class TitleButtonKind { Minimize, Maximize, Restore, Close };
}

// Windows 标题栏窗口控制按钮：1px 矢量自绘，不依赖系统标准图标（QStyleSheetStyle 下标准图标为空）
class TitleBarButton : public QAbstractButton
{
public:
    explicit TitleBarButton(TitleButtonKind kind, QWidget *parent = nullptr)
        : QAbstractButton(parent)
        , m_kind(kind)
    {
        setFixedSize(34, 32);
        setFocusPolicy(Qt::NoFocus);
        setCursor(Qt::ArrowCursor);
        setAttribute(Qt::WA_Hover, true);
        connect(this, &QAbstractButton::pressed, this, [this] { update(); });
        connect(this, &QAbstractButton::released, this, [this] { update(); });
    }

    void setKind(TitleButtonKind kind)
    {
        if (m_kind == kind)
            return;
        m_kind = kind;
        update();
    }

protected:
    void enterEvent(QEnterEvent *event) override
    {
        QAbstractButton::enterEvent(event);
        update();
    }

    void leaveEvent(QEvent *event) override
    {
        QAbstractButton::leaveEvent(event);
        update();
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const bool close = m_kind == TitleButtonKind::Close;
        const bool hover = underMouse();
        const bool down = isDown();

        QColor bg(Qt::transparent);
        if (close && (hover || down))
            bg = down ? QColor(0xC4, 0x2B, 0x1C) : QColor(0xE8, 0x11, 0x23);
        else if (down)
            bg = QColor(0xDA, 0xDC, 0xE0);
        else if (hover)
            bg = QColor(0xE5, 0xE6, 0xEB);
        if (bg.alpha() > 0)
            p.fillRect(rect(), bg);

        const QColor ink = (close && (hover || down)) ? QColor(Qt::white)
                                                       : QColor(0x1F, 0x23, 0x29);
        QPen pen(ink, 1.0);
        pen.setCapStyle(Qt::FlatCap);
        pen.setJoinStyle(Qt::MiterJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);

        const qreal cx = width() / 2.0;
        const qreal cy = height() / 2.0;
        const qreal x0 = std::floor(cx - 5.0) + 0.5;
        const qreal y0 = std::floor(cy - 5.0) + 0.5;

        switch (m_kind) {
        case TitleButtonKind::Minimize: {
            const qreal y = std::floor(cy) + 0.5;
            p.drawLine(QPointF(cx - 5.0, y), QPointF(cx + 5.0, y));
            break;
        }
        case TitleButtonKind::Maximize:
            p.drawRoundedRect(QRectF(x0, y0, 9.0, 9.0), 1.5, 1.5);
            break;
        case TitleButtonKind::Restore: {
            p.drawRoundedRect(QRectF(x0, y0 + 3.0, 6.0, 6.0), 1.0, 1.0);
            QPainterPath back;
            back.moveTo(x0 + 3.0, y0);
            back.lineTo(x0 + 9.0, y0);
            back.lineTo(x0 + 9.0, y0 + 6.0);
            p.drawPath(back);
            break;
        }
        case TitleButtonKind::Close: {
            QPen closePen = pen;
            closePen.setCapStyle(Qt::RoundCap);
            p.setPen(closePen);
            p.drawLine(QPointF(x0, y0), QPointF(x0 + 9.0, y0 + 9.0));
            p.drawLine(QPointF(x0 + 9.0, y0), QPointF(x0, y0 + 9.0));
            break;
        }
        }
    }

private:
    TitleButtonKind m_kind;
};
#endif

FramelessWindow::FramelessWindow(QWidget *parent)
    : QMainWindow(parent)
{
#ifdef Q_OS_WIN
    setWindowFlag(Qt::FramelessWindowHint, true);
    buildTitleBar();
    // Windows 11：DWM 原生圆角 + 柔和淡灰外边框 + 阴影；Windows 10 自动退化为系统阴影
    HWND hwnd = reinterpret_cast<HWND>(winId());
    const DWORD cornerAttr = 33; // DWMWA_WINDOW_CORNER_PREFERENCE
    const int roundPref = 2;     // DWMWCP_ROUND
    DwmSetWindowAttribute(hwnd, cornerAttr, &roundPref, sizeof(roundPref));
    const DWORD borderAttr = 34; // DWMWA_BORDER_COLOR
    const COLORREF borderColor = RGB(0xD0, 0xD4, 0xDC);
    DwmSetWindowAttribute(hwnd, borderAttr, &borderColor, sizeof(borderColor));
    MARGINS margins{1, 1, 1, 1};
    DwmExtendFrameIntoClientArea(hwnd, &margins);
#elif defined(Q_OS_MACOS)
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    // macOS：内容区扩展到原生标题栏（FullSizeContentView），保留系统原生红绿灯，
    // 并去掉标题栏背景，使文档标签页与红绿灯处于同一标题栏区域。
    setWindowFlag(Qt::ExpandedClientAreaHint, true);
    setWindowFlag(Qt::NoTitleBarBackgroundHint, true);
    // 允许顶层窗口内容真正铺进安全区（原生标题栏区域），由 DockTabBar 自行给红绿灯留白
    setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea, false);
    // 内容铺进标题栏后，空白标题栏区域需自行接管窗口拖动/双击缩放
    if (qApp)
        qApp->installEventFilter(this);
#endif
#endif
}

#ifdef Q_OS_WIN

void FramelessWindow::buildTitleBar()
{
    m_titleBar = new QWidget(this);
    m_titleBar->setObjectName(QStringLiteral("TitleBar"));
    m_titleBar->setAttribute(Qt::WA_StyledBackground, true);
    m_titleBar->setFixedHeight(32);
    m_titleBar->setStyleSheet(QStringLiteral(
        "QWidget#TitleBar { background: #E2E5EA; }"
        "QWidget#TitleBar QLabel { color: #1F2329; font-size: 13px; padding-left: 12px; }"));

    auto *layout = new QHBoxLayout(m_titleBar);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_titleLabel = new QLabel(windowTitle(), m_titleBar);
    m_titleLabel->setObjectName(QStringLiteral("TitleLabel"));
    layout->addWidget(m_titleLabel);

    m_titleContentArea = new QWidget(m_titleBar);
    m_titleContentArea->setObjectName(QStringLiteral("TitleContentArea"));
    auto *contentLayout = new QHBoxLayout(m_titleContentArea);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(0);
    layout->addWidget(m_titleContentArea, 1);
    m_titleContentArea->installEventFilter(this);

    auto *minBtn = new TitleBarButton(TitleButtonKind::Minimize, m_titleBar);
    auto *maxBtn = new TitleBarButton(TitleButtonKind::Maximize, m_titleBar);
    auto *closeBtn = new TitleBarButton(TitleButtonKind::Close, m_titleBar);
    m_maxButton = maxBtn;

    connect(minBtn, &QAbstractButton::clicked, this, &QWidget::showMinimized);
    connect(maxBtn, &QAbstractButton::clicked, this, [this] {
        isMaximized() ? showNormal() : showMaximized();
    });
    connect(closeBtn, &QAbstractButton::clicked, this, &QWidget::close);

    layout->addWidget(minBtn);
    layout->addWidget(maxBtn);
    layout->addWidget(closeBtn);

    // 标题栏及其子控件（按钮除外）统一拦截鼠标事件，用于原生拖动/双击最大化
    m_titleBar->installEventFilter(this);
    const auto titleChildren = m_titleBar->findChildren<QWidget *>();
    for (QWidget *child : titleChildren) {
        if (!qobject_cast<QAbstractButton *>(child))
            child->installEventFilter(this);
    }

    setMenuWidget(m_titleBar);
}

#endif // Q_OS_WIN

void FramelessWindow::setTitleBarContent(QWidget *widget)
{
#ifdef Q_OS_WIN
    if (!m_titleContentArea || !widget)
        return;
    if (m_titleLabel)
        m_titleLabel->hide();
    widget->installEventFilter(this);
    if (auto *contentLayout = qobject_cast<QHBoxLayout *>(m_titleContentArea->layout()))
        contentLayout->addWidget(widget, 1);
#else
    Q_UNUSED(widget);
#endif
}

void FramelessWindow::setTitleBarLabelVisible(bool visible)
{
#ifdef Q_OS_WIN
    if (m_titleLabel)
        m_titleLabel->setVisible(visible);
#else
    Q_UNUSED(visible);
#endif
}

#ifdef Q_OS_WIN

bool FramelessWindow::eventFilter(QObject *watched, QEvent *event)
{
    auto *widget = qobject_cast<QWidget *>(watched);
    const bool inTitleBar = widget && m_titleBar
                            && (widget == m_titleBar || m_titleBar->isAncestorOf(widget));
    if (inTitleBar && !qobject_cast<QAbstractButton *>(widget)) {
        switch (event->type()) {
        case QEvent::MouseButtonPress: {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
            if (mouseEvent->button() == Qt::LeftButton) {
                if (windowHandle() && windowHandle()->startSystemMove()) {
                    m_draggingByTitleBar = false;
                } else {
                    // 兜底：平台不支持 startSystemMove 时手动拖动
                    m_draggingByTitleBar = true;
                    m_dragOffset = mouseEvent->globalPosition().toPoint() - frameGeometry().topLeft();
                }
                return true;
            }
            break;
        }
        case QEvent::MouseButtonDblClick: {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
            if (mouseEvent->button() == Qt::LeftButton) {
                isMaximized() ? showNormal() : showMaximized();
                return true;
            }
            break;
        }
        case QEvent::MouseMove: {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
            if (m_draggingByTitleBar && (mouseEvent->buttons() & Qt::LeftButton)) {
                move(mouseEvent->globalPosition().toPoint() - m_dragOffset);
                return true;
            }
            break;
        }
        case QEvent::MouseButtonRelease:
            m_draggingByTitleBar = false;
            break;
        default:
            break;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void FramelessWindow::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::WindowTitleChange && m_titleLabel)
        m_titleLabel->setText(windowTitle());
    if (event->type() == QEvent::WindowStateChange && m_maxButton)
        m_maxButton->setKind(isMaximized() ? TitleButtonKind::Restore
                                           : TitleButtonKind::Maximize);
    QMainWindow::changeEvent(event);
}

bool FramelessWindow::nativeEvent(const QByteArray &eventType, void *message, qintptr *result)
{
    if (eventType != "windows_generic_MSG")
        return QMainWindow::nativeEvent(eventType, message, result);

    MSG *msg = static_cast<MSG *>(message);
    if (msg->message == WM_NCHITTEST) {
        if (isMaximized())
            return QMainWindow::nativeEvent(eventType, message, result);
        const LONG x = GET_X_LPARAM(msg->lParam);
        const LONG y = GET_Y_LPARAM(msg->lParam);
        RECT winRect;
        GetWindowRect(reinterpret_cast<HWND>(winId()), &winRect);

        const int border = 6;
        const bool left = x >= winRect.left && x < winRect.left + border;
        const bool right = x < winRect.right && x >= winRect.right - border;
        const bool top = y >= winRect.top && y < winRect.top + border;
        const bool bottom = y < winRect.bottom && y >= winRect.bottom - border;

        if (top && left) { *result = HTTOPLEFT; return true; }
        if (top && right) { *result = HTTOPRIGHT; return true; }
        if (bottom && left) { *result = HTBOTTOMLEFT; return true; }
        if (bottom && right) { *result = HTBOTTOMRIGHT; return true; }
        if (left) { *result = HTLEFT; return true; }
        if (right) { *result = HTRIGHT; return true; }
        if (top) { *result = HTTOP; return true; }
        if (bottom) { *result = HTBOTTOM; return true; }
    }
    return QMainWindow::nativeEvent(eventType, message, result);
}

#endif // Q_OS_WIN


void FramelessWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
#ifdef Q_OS_MACOS
    // macOS 26 + Qt 6.9+：扩展内容区后原生标题文字仍会绘制在顶部，隐藏它只保留红绿灯
    if (!m_macTitleConfigured) {
        m_macTitleConfigured = true;
        QTimer::singleShot(0, this, [this] {
            QWindow *window = windowHandle();
            if (!window)
                return;
            id nsView = reinterpret_cast<id>(window->winId());
            auto msgId = reinterpret_cast<id (*)(id, SEL)>(&objc_msgSend);
            id nsWindow = msgId(nsView, sel_registerName("window"));
            if (!nsWindow)
                return;
            auto msgVoidLong = reinterpret_cast<void (*)(id, SEL, long)>(&objc_msgSend);
            // NSWindowTitleHidden = 1：隐藏标题文字，红绿灯保持原位置
            msgVoidLong(nsWindow, sel_registerName("setTitleVisibility:"), 1);
        });
    }
#endif
}


#ifdef Q_OS_MACOS
#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QComboBox>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QTabBar>

namespace {

bool isTitlebarInteractiveWidget(QWidget *widget, QWidget *window)
{
    for (QWidget *w = widget; w && w != window; w = w->parentWidget()) {
        if (qobject_cast<QAbstractButton *>(w)
            || qobject_cast<QTabBar *>(w)
            || qobject_cast<QAbstractItemView *>(w)
            || qobject_cast<QLineEdit *>(w)
            || qobject_cast<QPlainTextEdit *>(w)
            || qobject_cast<QAbstractSpinBox *>(w)
            || qobject_cast<QComboBox *>(w)
            || qobject_cast<QScrollBar *>(w)) {
            return true;
        }
    }
    return false;
}

} // namespace

bool FramelessWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonPress
        || event->type() == QEvent::MouseButtonDblClick) {
        auto *widget = qobject_cast<QWidget *>(watched);
        if (widget && widget->window() == this) {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
            if (mouseEvent->button() == Qt::LeftButton) {
                const QPoint local = mapFromGlobal(mouseEvent->globalPosition().toPoint());
                // 顶部 32px 为原生标题栏区域（macOS 扩展内容区后由我们的标签栏覆盖）
                if (local.y() >= 0 && local.y() <= 32
                    && !isTitlebarInteractiveWidget(widget, this)) {
                    if (event->type() == QEvent::MouseButtonDblClick) {
                        isMaximized() ? showNormal() : showMaximized();
                        return true;
                    }
                    if (windowHandle() && windowHandle()->startSystemMove())
                        return true;
                }
            }
        }
    }
    return QMainWindow::eventFilter(watched, event);
}
#endif
