#include "FramelessWindow.h"

#ifdef Q_OS_WIN
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QStyle>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#endif

FramelessWindow::FramelessWindow(QWidget *parent)
    : QMainWindow(parent)
{
#ifdef Q_OS_WIN
    setWindowFlag(Qt::FramelessWindowHint, true);
    buildTitleBar();
    // Windows 11：DWM 原生圆角 + 窗口阴影；Windows 10 自动退化为系统阴影
    HWND hwnd = reinterpret_cast<HWND>(winId());
    const DWORD cornerAttr = 33; // DWMWA_WINDOW_CORNER_PREFERENCE
    const int roundPref = 2;     // DWMWCP_ROUND
    DwmSetWindowAttribute(hwnd, cornerAttr, &roundPref, sizeof(roundPref));
    MARGINS margins{1, 1, 1, 1};
    DwmExtendFrameIntoClientArea(hwnd, &margins);
#elif defined(Q_OS_MACOS)
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    // macOS：透明标题栏 + 保留系统原生红绿灯，内容区延伸到标题栏下方
    setWindowFlag(Qt::NoTitleBarBackgroundHint, true);
#endif
#endif
}

#ifdef Q_OS_WIN

void FramelessWindow::buildTitleBar()
{
    m_titleBar = new QWidget(this);
    m_titleBar->setObjectName(QStringLiteral("TitleBar"));
    m_titleBar->setFixedHeight(36);

    auto *layout = new QHBoxLayout(m_titleBar);
    layout->setContentsMargins(12, 0, 0, 0);
    layout->setSpacing(8);

    auto *icon = new QLabel(m_titleBar);
    icon->setPixmap(windowIcon().pixmap(16, 16));
    layout->addWidget(icon);

    m_titleLabel = new QLabel(windowTitle(), m_titleBar);
    m_titleLabel->setObjectName(QStringLiteral("TitleLabel"));
    layout->addWidget(m_titleLabel);
    layout->addStretch(1);

    auto makeButton = [this](QStyle::StandardPixmap pix, const char *name) {
        auto *b = new QPushButton(m_titleBar);
        b->setObjectName(QString::fromLatin1(name));
        b->setIcon(style()->standardIcon(pix));
        b->setFixedSize(46, 32);
        b->setFlat(true);
        b->setFocusPolicy(Qt::NoFocus);
        return b;
    };

    auto *minBtn = makeButton(QStyle::SP_TitleBarMinButton, "WinMinButton");
    auto *maxBtn = makeButton(QStyle::SP_TitleBarMaxButton, "WinMaxButton");
    auto *closeBtn = makeButton(QStyle::SP_TitleBarCloseButton, "WinCloseButton");

    connect(minBtn, &QPushButton::clicked, this, &QWidget::showMinimized);
    connect(maxBtn, &QPushButton::clicked, this, [this] {
        isMaximized() ? showNormal() : showMaximized();
    });
    connect(closeBtn, &QPushButton::clicked, this, &QWidget::close);

    layout->addWidget(minBtn);
    layout->addWidget(maxBtn);
    layout->addWidget(closeBtn);

    setMenuWidget(m_titleBar);
}

void FramelessWindow::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::WindowTitleChange && m_titleLabel)
        m_titleLabel->setText(windowTitle());
    QMainWindow::changeEvent(event);
}

bool FramelessWindow::nativeEvent(const QByteArray &eventType, void *message, qintptr *result)
{
    if (eventType != "windows_generic_MSG")
        return QMainWindow::nativeEvent(eventType, message, result);

    MSG *msg = static_cast<MSG *>(message);
    if (msg->message == WM_NCHITTEST) {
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

        // 标题栏区域交给系统：可白拿拖动、双击最大化、Aero Snap
        QWidget *hit = childAt(mapFromGlobal(QPoint(x, y)));
        if (m_titleBar && hit && (hit == m_titleBar || m_titleBar->isAncestorOf(hit))) {
            if (qobject_cast<QPushButton *>(hit)) {
                *result = HTCLIENT;
                return true;
            }
            *result = HTCAPTION;
            return true;
        }
    }
    return QMainWindow::nativeEvent(eventType, message, result);
}

#endif // Q_OS_WIN
