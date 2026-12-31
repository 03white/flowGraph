#include "MainWindowCommon.h"

MainWindow::~MainWindow() = default;

MainWindow::MainWindow(QWidget *parent, bool startWithHome, LoginController *loginController,
                       AiController *homeAiController, AiController *drawerAiController,
                       SettingsController *settingsController,
                       DocumentController *documentController)
    : FramelessWindow(parent)
    , m_loginController(loginController)
    , m_homeAiController(homeAiController)
    , m_aiDrawerController(drawerAiController)
    , m_settingsController(settingsController)
    , m_documentController(documentController)
{
    setWindowTitle(QStringLiteral("未命名 - 流程图"));
    resize(900, 620);
    setMinimumSize(800, 560);

    auto *root = new QWidget(this);
    root->setObjectName(QStringLiteral("Root"));
    auto *rootLayout = new QVBoxLayout(root);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    setupDocumentTabs();
#ifdef Q_OS_WIN
    m_topArea = buildTopArea();
    rootLayout->addWidget(m_topArea);
#else
    if (m_docTabs) {
        auto *tabRow = new QWidget(root);
        tabRow->setObjectName(QStringLiteral("MacTabBarRow"));
        tabRow->setAttribute(Qt::WA_StyledBackground, true);
        tabRow->setFixedHeight(32);
        auto *tabRowLayout = new QHBoxLayout(tabRow);
        tabRowLayout->setContentsMargins(0, 0, 0, 0);
        tabRowLayout->setSpacing(0);
        tabRowLayout->addWidget(m_docTabs, 1);
        rootLayout->addWidget(tabRow);
    }
    m_topArea = buildTopArea();
    rootLayout->addWidget(m_topArea);
#endif

    auto *content = new QWidget(root);
    content->setObjectName(QStringLiteral("ContentArea"));
    // UX-21：三列网格（图形库 | 画布列 | 属性抽屉）；工具栏跨三列，宽度不随抽屉开合变化
    // 左侧外边距 8px：与顶部文件入口按钮、文档标签页的 8px 左对齐基准保持一致
    auto *grid = new QGridLayout(content);
    grid->setContentsMargins(8, 0, 12, 0);
    grid->setHorizontalSpacing(0);
    grid->setVerticalSpacing(2);

    QWidget *ribbonHolder = buildRibbonHolder(content);
    m_ribbonHolder = ribbonHolder;
    QWidget *sidebar = buildSidebar();
    m_sidebar = sidebar;
    m_sidebar->installEventFilter(this);
    auto *splitter = new SidebarResizeHandle(content);
    splitter->currentWidth = [this] { return m_sidebarWidth; };
    splitter->onWidthChanged = [this](int w, bool persist) { setSidebarWidth(w, persist); };
    splitter->onDoubleClicked = [this] {
        setSidebarWidth(m_sidebarCollapsed ? m_sidebarExpandedWidth : kSidebarDefaultWidth, true);
    };
    m_sidebarSplitter = splitter;
    QWidget *canvasColumn = buildCanvasArea();
    m_canvasColumn = canvasColumn;

    m_propertyDrawer = new QWidget(content);
    m_propertyDrawer->setObjectName(QStringLiteral("PropertyDrawer"));
    m_propertyDrawer->setFixedWidth(0);
    m_propertyDrawer->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    m_propertyDrawer->hide();
    m_propertyDrawer->installEventFilter(this);

    m_aiDrawer = new QWidget(content);
    m_aiDrawer->setObjectName(QStringLiteral("AiDrawer"));
    m_aiDrawer->setFixedWidth(0);
    m_aiDrawer->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    m_aiDrawer->hide();
    m_aiDrawer->installEventFilter(this);

    grid->addWidget(ribbonHolder, 0, 0, 1, 4);
    grid->addWidget(sidebar, 1, 0);
    grid->addWidget(canvasColumn, 1, 1);
    grid->addWidget(m_propertyDrawer, 1, 2);
    // AI 抽屉与属性面板一致：位于工具栏下方（画布行），不遮挡工具栏
    grid->addWidget(m_aiDrawer, 1, 3, 1, 1);
    grid->setColumnStretch(1, 1);
    grid->setRowStretch(1, 1);
    m_contentGrid = grid;
    QTimer::singleShot(0, this, &MainWindow::positionSidebarSplitter);

    rootLayout->addWidget(content, 1);

    m_appRoot = root;
    m_centralStack = new QStackedWidget(this);
    m_centralStack->setObjectName(QStringLiteral("CentralStack"));
    m_centralStack->addWidget(m_appRoot);
    m_loginPage = new LoginPage(m_centralStack);
    m_centralStack->addWidget(m_loginPage);
    if (m_loginController) {
        m_loginPage->setRememberedAccount(m_loginController->rememberedUsername(),
                                          m_loginController->rememberAccount());
        connect(m_loginPage, &LoginPage::rememberAccountRequested,
                m_loginController, &LoginController::saveRememberedAccount);
        connect(m_loginPage, &LoginPage::emailCodeRequested,
                m_loginController, &LoginController::requestEmailCode);
        connect(m_loginPage, &LoginPage::emailLoginRequested,
                m_loginController, &LoginController::loginWithEmail);
        connect(m_loginController, &LoginController::emailCodeSent,
                m_loginPage, &LoginPage::onEmailCodeSent);
        connect(m_loginController, &LoginController::emailCodeFailed,
                m_loginPage, &LoginPage::onEmailCodeFailed);
        connect(m_loginController, &LoginController::loginFailed,
                m_loginPage, &LoginPage::onLoginFailed);
        connect(m_loginController, &LoginController::loginSucceeded,
                this, &MainWindow::finishLogin);
    }
    setCentralWidget(m_centralStack);

    buildStatusBar();
    buildPropertyDock();
    buildAiDock();
    applyStyle();

    updateWindowTitle();

    new QShortcut(QKeySequence::New, this, this, &MainWindow::newDocument);
    new QShortcut(QKeySequence::Open, this, this, &MainWindow::openDocument);
    new QShortcut(QKeySequence::Save, this, this, &MainWindow::saveDocument);
    new QShortcut(QKeySequence::SaveAs, this, this, &MainWindow::saveDocumentAs);
    new QShortcut(QKeySequence(QStringLiteral("Ctrl+W")), this, [this] {
        if (m_activeTab >= 0)
            closeTabAt(m_activeTab);
    });
    auto *toolbarShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+T")), this);
    connect(toolbarShortcut, &QShortcut::activated, this, [this] {
        if (m_ribbonHolder)
            setRibbonVisible(!m_ribbonHolder->isVisible(), true);
    });

    updatePropertyControlStates(0);

    const QByteArray geometry = m_settingsController->windowGeometry();
    const bool restored = !geometry.isEmpty() && restoreGeometry(geometry);

    constexpr int kMaxDefaultWindowWidth = 960;
    constexpr int kMaxDefaultWindowHeight = 700;
    constexpr double kDefaultWidthRatio = 0.70;
    constexpr double kDefaultHeightRatio = 0.80;
    constexpr int kMinWindowWidth = 800;
    constexpr int kMinWindowHeight = 560;

    QScreen *targetScreen = nullptr;
    if (restored)
        targetScreen = QGuiApplication::screenAt(frameGeometry().center());
    if (!targetScreen)
        targetScreen = QGuiApplication::primaryScreen();

    if (targetScreen) {
        const QRect avail = targetScreen->availableGeometry();
        const int minW = qMin(kMinWindowWidth, avail.width());
        const int minH = qMin(kMinWindowHeight, avail.height());
        setMinimumSize(minW, minH);
        if (!restored) {
            const int preferredW = int(std::lround(avail.width() * kDefaultWidthRatio));
            const int preferredH = int(std::lround(avail.height() * kDefaultHeightRatio));
            const int w = qMax(minW, qMin(kMaxDefaultWindowWidth, preferredW));
            const int h = qMax(minH, qMin(kMaxDefaultWindowHeight, preferredH));
            resize(w, h);
            move(avail.x() + (avail.width() - w) / 2,
                 avail.y() + (avail.height() - h) / 2);
        } else if (!isMaximized() && !isFullScreen()) {
            // 兼容旧版本保存的超出屏幕/屏幕外的窗口位置（按窗口实际所在屏校验）
            QRect frame = frameGeometry();
            if (frame.width() > avail.width() || frame.height() > avail.height()) {
                resize(qMin(frame.width(), avail.width()),
                       qMin(frame.height(), avail.height()));
                frame = frameGeometry();
            }
            int newX = frame.x();
            int newY = frame.y();
            if (frame.right() > avail.right())
                newX -= frame.right() - avail.right();
            if (frame.bottom() > avail.bottom())
                newY -= frame.bottom() - avail.bottom();
            if (newX < avail.left())
                newX = avail.left();
            if (newY < avail.top())
                newY = avail.top();
            if (newX != frame.x() || newY != frame.y())
                move(newX, newY);
        }
    }
    setRibbonVisible(m_settingsController->ribbonVisible(), false);
    const int savedSidebarW = m_settingsController->sidebarWidth();
    m_sidebarExpandedWidth = std::clamp(savedSidebarW, kSidebarMinWidth, kSidebarMaxWidth);
    const bool savedCollapsed = m_settingsController->sidebarCollapsed();
    setSidebarWidth(savedCollapsed ? kSidebarRailWidth : m_sidebarExpandedWidth, false);

    // 自动保存（每 60 秒检查脏标记）
    m_autosavePath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                     + QStringLiteral("/autosave/autosave.fg");
    m_autosaveTimer = new QTimer(this);
    m_autosaveTimer->setInterval(60000);
    connect(m_autosaveTimer, &QTimer::timeout, this, &MainWindow::doAutosave);
    m_autosaveTimer->start();

#ifdef Q_OS_WIN
    setupSystemTray();
#endif
    if (startWithHome)
        showHomeTab();
}

void MainWindow::loadDemoContent()
{
    ShapeItem *start = m_canvas->addShape(shapes::Kind::RoundRect, QRectF(300, 180, 220, 80));
    ShapeItem *decision = m_canvas->addShape(shapes::Kind::Diamond, QRectF(320, 330, 180, 130), false);
    ShapeItem *process = m_canvas->addShape(shapes::Kind::Rect, QRectF(320, 540, 180, 80), false);
    start->setText(QStringLiteral("开始"));
    decision->setText(QStringLiteral("判断"));
    process->setText(QStringLiteral("处理"));
    m_canvas->addConnectorBetween(start, 2, decision, 0, false);
    m_canvas->addConnectorBetween(decision, 2, process, 0, false);
    m_canvas->addShape(shapes::Kind::Ellipse, QRectF(660, 200, 140, 140), false);
    m_canvas->addShape(shapes::Kind::Arrow, QRectF(660, 400, 180, 64), false);
    m_canvas->addShape(shapes::Kind::Cylinder, QRectF(660, 540, 140, 120), false);
    ShapeItem *star = m_canvas->addShape(shapes::Kind::Star, QRectF(760, 700, 120, 120), false);
    star->rotation = 15.0;
    m_canvas->selectItem(star);
    m_canvas->refreshCounts();
}

void MainWindow::showLoginPage()
{
    if (!m_centralStack || !m_loginPage)
        return;
    if (!m_loginVisible) {
        // 登录页使用紧凑双栏卡片，进入登录时把窗口收拢到 820×560 并居中；
        // 登录成功后恢复进入登录前的窗口几何。
        m_preLoginGeometry = saveGeometry();
        QScreen *screen = this->screen() ? this->screen() : QGuiApplication::primaryScreen();
        if (screen) {
            const QRect avail = screen->availableGeometry();
            const int w = qMin(820, avail.width());
            const int h = qMin(560, avail.height());
            resize(w, h);
            move(avail.x() + (avail.width() - w) / 2,
                 avail.y() + (avail.height() - h) / 2);
        }
    }
    m_loginVisible = true;
    if (m_docTabs)
        m_docTabs->hide();
    setTitleBarLabelVisible(true);
    if (statusBar())
        statusBar()->hide();
    for (QShortcut *shortcut : findChildren<QShortcut *>())
        shortcut->setEnabled(false);
    m_centralStack->setCurrentWidget(m_loginPage);
    m_loginPage->resetForShow();
    setWindowTitle(QStringLiteral("登录 - FGS"));
}

void MainWindow::finishLogin(const LoginData &data)
{
    if (!m_loginVisible)
        return;
    m_loginVisible = false;
    m_loginUser = !data.user.email.trimmed().isEmpty() ? data.user.email.trimmed()
                                                       : data.user.nickname.trimmed();
    if (!m_preLoginGeometry.isEmpty()) {
        restoreGeometry(m_preLoginGeometry);
        m_preLoginGeometry.clear();
    }
    if (m_docTabs)
        m_docTabs->show();
    if (m_centralStack && m_appRoot)
        m_centralStack->setCurrentWidget(m_appRoot);
    setTitleBarLabelVisible(false);
    for (QShortcut *shortcut : findChildren<QShortcut *>())
        shortcut->setEnabled(true);
    if (m_activeTab >= 0 && m_activeTab < m_tabEntries.size())
        activateTab(m_activeTab);
    else
        showHomeTab();
    updateWindowTitle();
    if (m_canvas)
        m_canvas->setFocus();
    else if (m_homePage)
        m_homePage->setFocus();
}

void MainWindow::selectRibbonTab(int index)
{
    if (m_ribbonTabs)
        m_ribbonTabs->setCurrentIndex(index);
}

void MainWindow::setPropertyPanelOpen(bool open, bool animate)
{
    if (m_propertyButton) {
        const QSignalBlocker blocker(m_propertyButton);
        m_propertyButton->setChecked(open);
    }
    setPropertyDrawerOpen(open, animate);
}

// ---------------------------------------------------------------- 顶部

QWidget *MainWindow::buildTopArea()
{
    auto *top = new QWidget(this);
    top->setObjectName(QStringLiteral("TopArea"));
    auto *layout = new QVBoxLayout(top);
    layout->setContentsMargins(0, 1, 0, 0);
    layout->setSpacing(0);

    m_ribbonTabs = new NavTabBar(top);
    m_ribbonTabs->setBarHeight(30);
    m_ribbonTabs->addTab(QStringLiteral("开始"));
    m_ribbonTabs->addTab(QStringLiteral("排列"));
    m_ribbonTabs->addTab(QStringLiteral("页面"));
    m_ribbonTabs->addTab(QStringLiteral("导出"));
    m_ribbonTabs->addSvgTab(QStringLiteral("ai"), QStringLiteral("AI"), 16);

    auto *tabRow = new QWidget(top);
    auto *tabLayout = new QHBoxLayout(tabRow);
    tabLayout->setContentsMargins(8, 0, 8, 0);
    tabLayout->setSpacing(0);

    // 顶部最左侧的文件入口：点击弹出文件相关图标按钮（新建/打开/保存/另存为/最近/模板）
    m_fileMenuButton = new IconButton(tabRow);
    m_fileMenuButton->setObjectName(QStringLiteral("FileMenuButton"));
    m_fileMenuButton->setIconName(QStringLiteral("menu"), 17);
    m_fileMenuButton->setToolTip(QStringLiteral("文件"));
    m_fileMenuButton->setCheckable(true);
    connect(m_fileMenuButton, &IconButton::clicked, this, &MainWindow::showFilePopup);
    tabLayout->addWidget(m_fileMenuButton, 0, Qt::AlignVCenter);
    tabLayout->addStretch(1);
    tabLayout->addWidget(m_ribbonTabs);
    tabLayout->addStretch(1);

    // 右侧保留与左侧文件按钮等宽的空白，保证“开始 / 排列 / 页面”始终居中
    tabLayout->addSpacing(28);
    layout->addWidget(tabRow);

    // 文件弹出面板
    auto *filePopup = new FileMenuPopup(this);
    filePopup->addAction(QStringLiteral("new"), QStringLiteral("新建"),
                         [this] { newDocument(); });
    filePopup->addAction(QStringLiteral("open"), QStringLiteral("打开"),
                         [this] { openDocument(); });
    filePopup->addAction(QStringLiteral("save"), QStringLiteral("保存"),
                         [this] { saveDocument(); });
    filePopup->addAction(QStringLiteral("save-as"), QStringLiteral("另存为"),
                         [this] { saveDocumentAs(); });
    filePopup->addAction(QStringLiteral("clock"), QStringLiteral("最近打开"),
                         [this] { showRecentMenu(); });
    filePopup->addAction(QStringLiteral("template"), QStringLiteral("模板"),
                         [this] { showTemplateMenu(); });
    filePopup->onVisibilityChanged = [this](bool visible) {
        if (m_fileMenuButton)
            m_fileMenuButton->setChecked(visible);
    };
    m_filePopup = filePopup;

    return top;
}

void MainWindow::showFilePopup()
{
    if (!m_filePopup || !m_fileMenuButton)
        return;
    if (m_filePopup->isVisible()) {
        m_filePopup->hide();
        return;
    }
    static_cast<FileMenuPopup *>(m_filePopup)->popupBelow(m_fileMenuButton);
}

void MainWindow::updateRibbonArrows()
{
    if (!m_ribbonScroll || !m_ribbonLeftArrow || !m_ribbonRightArrow || !m_ribbonHolder)
        return;
    QScrollBar *bar = m_ribbonScroll->horizontalScrollBar();
    const bool overflow = bar->maximum() > 0;
    if (QLayout *holderLayout = m_ribbonHolder->layout()) {
        const int side = overflow ? 22 : 0;
        const QMargins cur = holderLayout->contentsMargins();
        if (cur.left() != side || cur.right() != side)
            holderLayout->setContentsMargins(side, 0, side, 0);
    }
    m_ribbonLeftArrow->setVisible(overflow);
    m_ribbonRightArrow->setVisible(overflow);
    if (overflow) {
        m_ribbonLeftArrow->setEnabled(bar->value() > bar->minimum());
        m_ribbonRightArrow->setEnabled(bar->value() < bar->maximum());
        const int y = std::max(0, (m_ribbonHolder->height() - m_ribbonLeftArrow->height()) / 2);
        m_ribbonLeftArrow->move(2, y);
        m_ribbonRightArrow->move(std::max(0, m_ribbonHolder->width()
                                              - m_ribbonRightArrow->width() - 2), y);
        m_ribbonLeftArrow->raise();
        m_ribbonRightArrow->raise();
    }
}

void MainWindow::scrollRibbonBy(int direction)
{
    if (!m_ribbonScroll || !m_ribbonScrollAnim)
        return;
    QScrollBar *bar = m_ribbonScroll->horizontalScrollBar();
    if (bar->maximum() <= 0)
        return;
    const int viewportWidth = m_ribbonScroll->viewport()->width();
    const int step = std::clamp(int(viewportWidth * 0.6), 80, 240);
    const int start = bar->value();
    const int end = std::clamp(start + direction * step, bar->minimum(), bar->maximum());
    if (end == start)
        return;
    m_ribbonScrollAnim->stop();
    m_ribbonScrollAnim->setStartValue(start);
    m_ribbonScrollAnim->setEndValue(end);
    m_ribbonScrollAnim->start();
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_canvasColumn) {
        switch (event->type()) {
        case QEvent::Resize:
        case QEvent::LayoutRequest:
        case QEvent::Show:
        case QEvent::Move:
            positionFloatingTools();
            positionSidebarSplitter();
            break;
        default:
            break;
        }
    } else if (watched == m_sidebar) {
        switch (event->type()) {
        case QEvent::Resize:
        case QEvent::Show:
        case QEvent::Move:
            positionSidebarSplitter();
            break;
        default:
            break;
        }
    } else if (watched == m_ribbonHolder && event->type() == QEvent::Resize) {
        updateRibbonArrows();
    } else if (watched == m_propertyDrawer && event->type() == QEvent::Resize) {
        positionDrawerCard();
    } else if (watched == m_aiDrawer && event->type() == QEvent::Resize) {
        positionAiDrawerCard();
    }
    return FramelessWindow::eventFilter(watched, event);
}

void MainWindow::applyStyle()
{
    QFile styleFile(QStringLiteral(":/styles/app.qss"));
    if (styleFile.open(QIODevice::ReadOnly))
        setStyleSheet(QString::fromUtf8(styleFile.readAll()));
}

// ---------------------------------------------------------------- 多文档标签（UX-18）

IconButton *MainWindow::iconButton(const QString &iconName, const QString &tooltip,
                                   bool withText, const QString &text)
{
    auto *button = new IconButton;
    button->setIconName(iconName, 17);
    button->setToolTip(tooltip);
    if (withText) {
        button->setHorizontalPadding(8);
        button->setLabel(text);
    }
    return button;
}

IconButton *MainWindow::labelButton(const QString &text, const QString &tooltip, bool checkable)
{
    auto *button = new IconButton;
    button->setHorizontalPadding(8);
    button->setLabel(text);
    button->setToolTip(tooltip);
    button->setCheckable(checkable);
    return button;
}

QWidget *MainWindow::makeSeparator()
{
    auto *line = new QFrame;
    line->setFixedSize(1, 20);
    line->setStyleSheet(QStringLiteral("background: #E5E6EB; border: none;"));
    return line;
}

void MainWindow::showTodo(const QString &message)
{
    if (!m_hintLabel) {
        showTodo(message);
        return;
    }
    m_hintLabel->setText(message);
    m_hintLabel->show();
    if (m_hintTimer)
        m_hintTimer->start();
}
