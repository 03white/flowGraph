#include "MainWindowCommon.h"

void MainWindow::closeEvent(QCloseEvent *event)
{
#ifdef Q_OS_WIN
    // 关闭按钮默认隐藏到系统托盘（可由托盘菜单关闭该行为）
    if (!m_quitRequested && m_trayIcon && m_trayIcon->isVisible()
        && m_settingsController->closeToTray()) {
        event->ignore();
        hideToTray();
        return;
    }
#endif
    for (int i = 0; i < m_tabEntries.size(); ++i) {
        if (m_tabEntries.at(i).type != TabEntry::Type::Document)
            continue;
        Canvas *canvas = m_tabEntries.at(i).canvas;
        if (canvas && canvas->isModified()) {
            activateTab(i);
            if (!maybeSaveCanvas(canvas)) {
                event->ignore();
#ifdef Q_OS_WIN
                m_quitRequested = false;
#endif
                return;
            }
        }
    }
    m_settingsController->setWindowGeometry(saveGeometry());
    clearAutosave();
    event->accept();
#ifdef Q_OS_WIN
    if (m_trayIcon)
        QCoreApplication::quit();
#endif
}

#ifdef Q_OS_WIN

void MainWindow::setupSystemTray()
{
    if (!QSystemTrayIcon::isSystemTrayAvailable())
        return;
    m_trayIcon = new QSystemTrayIcon(QIcon(QStringLiteral(":/appicon.png")), this);
    m_trayIcon->setToolTip(QStringLiteral("FGS 流程图"));

    auto *menu = new ContextMenu(this);
    QAction *showAction = menu->addAction(QStringLiteral("显示主窗口"));
    QAction *hideAction = menu->addAction(QStringLiteral("隐藏到托盘"));
    menu->addSeparator();
    QAction *newAction = menu->addAction(QStringLiteral("新建文档"));
    QAction *homeAction = menu->addAction(QStringLiteral("首页"));
    menu->addSeparator();
    m_closeToTrayAction = menu->addAction(QStringLiteral("关闭按钮最小化到托盘"));
    m_closeToTrayAction->setCheckable(true);
    m_closeToTrayAction->setChecked(m_settingsController->closeToTray());
    menu->addSeparator();
    QAction *quitAction = menu->addAction(QStringLiteral("退出 FGS"));

    connect(showAction, &QAction::triggered, this, [this] { showWindowFromTray(); });
    connect(hideAction, &QAction::triggered, this, [this] { hideToTray(); });
    connect(newAction, &QAction::triggered, this, [this] {
        showWindowFromTray();
        newDocument();
    });
    connect(homeAction, &QAction::triggered, this, [this] {
        showWindowFromTray();
        showHomeTab();
    });
    connect(m_closeToTrayAction, &QAction::toggled, this, [](bool checked) {
        m_settingsController->setCloseToTray(checked);
    });
    connect(quitAction, &QAction::triggered, this, [this] { quitFromTray(); });

    m_trayIcon->setContextMenu(menu);
    connect(m_trayIcon, &QSystemTrayIcon::activated, this,
            [this](QSystemTrayIcon::ActivationReason reason) {
                if (reason == QSystemTrayIcon::Trigger
                    || reason == QSystemTrayIcon::DoubleClick) {
                    showWindowFromTray();
                }
            });
    m_trayIcon->show();
    QApplication::setQuitOnLastWindowClosed(false);
}

void MainWindow::showWindowFromTray()
{
    if (isMinimized())
        showNormal();
    show();
    raise();
    activateWindow();
}

void MainWindow::hideToTray()
{
    hide();
    if (m_trayIcon && !m_trayHintShown) {
        m_trayHintShown = true;
        m_trayIcon->showMessage(QStringLiteral("FGS 流程图"),
                                QStringLiteral("已最小化到系统托盘，点击托盘图标可恢复窗口"),
                                QSystemTrayIcon::Information, 3000);
    }
}

void MainWindow::quitFromTray()
{
    m_quitRequested = true;
    if (close()) {
        QCoreApplication::quit();
    } else {
        m_quitRequested = false;
        showWindowFromTray();
    }
}

#endif // Q_OS_WIN

void MainWindow::changeEvent(QEvent *event)
{
#ifdef Q_OS_WIN
    FramelessWindow::changeEvent(event);
#else
    QMainWindow::changeEvent(event);
#endif
#ifdef Q_OS_MACOS
    if (event->type() == QEvent::WindowStateChange && m_docTabs) {
        // 全屏时系统红绿灯隐藏，标签左移动画填补空白；退出全屏时红绿灯立即出现，
        // 这里直接让出位置，避免标签回移动画期间与标题按钮重叠
        const bool fullScreen = (windowState() & Qt::WindowFullScreen) != 0;
        m_docTabs->setFirstTabInset(fullScreen ? 8 : 78, fullScreen);
    }
#endif
}

void MainWindow::showEvent(QShowEvent *event)
{
    FramelessWindow::showEvent(event);
#ifdef Q_OS_MACOS
    if (!m_macWindowObserver) {
        m_macWindowObserver = std::make_unique<MacWindowObserver>(
            this,
            [this] {
                // 进入全屏动画完成、红绿灯已隐藏：标签左移填补空白
                if (m_docTabs)
                    m_docTabs->setFirstTabInset(8, true);
            },
            [this] {
                // 退出全屏动画开始前红绿灯即将出现：立即让出位置，避免重叠
                if (m_docTabs)
                    m_docTabs->setFirstTabInset(78, false);
            });
    }
#endif
    if (!m_firstShow)
        return;
    m_firstShow = false;
    QTimer::singleShot(0, this, [this] {
        if (m_canvas) {
            m_canvas->fitToWindow();
            syncZoomUi(m_canvas->zoom());
        }
        positionFloatingTools();
        checkAutosaveRecovery();
    });
}
