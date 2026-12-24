#include "MainWindow.h"

#include "HomePage.h"
#include "LoginPage.h"
#include "component/CanvasBoard.h"
#include "component/Card.h"
#include "component/ColorPickerDialog.h"
#include "component/ContextMenu.h"
#include "component/Dialog.h"
#include "component/DocumentTabBar.h"
#include "component/IconButton.h"
#include "component/IconFactory.h"
#include "component/NavTabBar.h"
#include "component/RibbonPanel.h"
#include "component/SearchBox.h"
#include "component/ShapePalette.h"
#include "component/SvgIcon.h"
#include "ui/Canvas.h"
#include "ui/PropertyPanel.h"
#include "core/Document.h"
#include "core/Page.h"
#include "core/ShapeItem.h"
#include "io/DocumentIO.h"
#include "io/ImageExporter.h"
#include "io/PdfExporter.h"
#include "io/SvgExporter.h"

#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QCursor>
#include <QCheckBox>
#include <QColorDialog>
#include <QDialog>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QJsonDocument>
#include <QFileInfo>
#include <QComboBox>
#include <QDockWidget>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QEvent>
#include <QIcon>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QPropertyAnimation>
#include <QShortcut>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QGuiApplication>
#include <QVariantAnimation>
#include <QEasingCurve>
#include <QSettings>
#include <QShowEvent>
#include <QSlider>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QSystemTrayIcon>
#include <QTabBar>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace {

constexpr int kPropertyCardWidth = 240;

const char *kStyleSheet = R"(
QWidget#Root { background: #EEEEEE; }
QWidget#TopArea { background: #F5F5F5; }
QWidget#ContentArea { background: #EEEEEE; }
QWidget#RibbonHolder { background: transparent; }
QWidget#SidebarBody { background: transparent; }
QWidget#ScrollContent { background: transparent; }
QScrollArea { background: transparent; border: none; }
QScrollArea > QWidget > QWidget { background: transparent; }

QLabel#SectionHeader { color: #868B94; font-size: 12px; }
QLabel#PanelHint { color: #8F959E; font-size: 12px; }
QLabel#Stat { color: #4E5969; font-size: 12px; }

QLineEdit#SearchBox { background: #FFFFFF; border: 1px solid transparent; border-radius: 6px;
                      padding: 2px 4px; }
QLineEdit#SearchBox:hover { background: #FFFFFF; border-color: #E5E6EB; }
QLineEdit#SearchBox:focus { background: #FFFFFF; border-color: #3668D8; }

QComboBox#RibbonCombo { border: 1px solid transparent; border-radius: 6px; padding: 3px 4px 3px 2px;
                        background: transparent; color: #1F2329; }
QComboBox#RibbonCombo:hover { background: #F2F3F5; }
QComboBox#RibbonCombo::drop-down { border: none; width: 14px; }
QComboBox#RibbonCombo QAbstractItemView { border: 1px solid #E5E6EB; border-radius: 6px;
                                          background: #FFFFFF; selection-background-color: #E8EEFB;
                                          selection-color: #3668D8; outline: none; }

QPushButton#MoreShapes { background: #3668D8; color: #FFFFFF; border: none; border-radius: 6px;
                         padding: 7px 12px; font-size: 13px; }
QPushButton#MoreShapes:hover { background: #2C57BE; }

QTabBar#PageTabs::tab { background: transparent; padding: 2px 10px; margin: 1px 1px;
                        border: 1px solid transparent; border-radius: 6px; color: #4E5969;
                        font-size: 12px; }
QTabBar#PageTabs::tab:selected { background: #EAF0FF; border-color: #D6E2FF; color: #3668D8;
                                 font-weight: 600; }
QTabBar#PageTabs::tab:hover:!selected { background: #F2F3F5; color: #1F2329; }
QToolButton#AddPageButton { border: none; background: transparent; color: #4E5969;
                            font-size: 15px; border-radius: 5px; }
QToolButton#AddPageButton:hover { background: #E2E3E5; color: #3668D8; }

QWidget#DocumentTabBar { background: transparent; }
QWidget#MacTabBarRow { background: #EDEFF2; border-bottom: none; }
QTabBar#DocTabs { background: transparent; }
QTabBar#DocTabs::tab { background: transparent; border: none;
                       padding: 14px 14px 0px 10px; margin: 0px 2px 0px 2px;
                       color: #4E5969; font-size: 12px; min-width: 76px; }
QTabBar#DocTabs::tab:hover:!selected { background: transparent; color: #1F2329; }
QTabBar#DocTabs::tab:selected { background: transparent; color: #1F2329; font-weight: 600; }
QToolButton#DocTabAddButton { border: none; background: transparent; color: #4E5969;
                              font-size: 12px; border-radius: 0px; padding: 0px 20px 0px 6px; }
QToolButton#DocTabAddButton:hover { background: transparent; color: #1F2329; }
QToolButton#DocTabAddButton::menu-indicator { image: url(:/icons/ui/chevron-down.svg);
                                              width: 10px; height: 10px;
                                              subcontrol-origin: padding;
                                              subcontrol-position: center right;
                                              right: 6px; }
QToolButton#DocTabCloseButton { border: none; background: transparent; color: #86909C;
                                font-size: 13px; border-radius: 4px; padding: 0; }
QToolButton#DocTabCloseButton:hover { background: #E2E3E5; color: #1F2329; }

QStatusBar { background: #FFFFFF; border-top: 1px solid #E9EBF0; min-height: 30px; }
QStatusBar::item { border: none; }
QToolButton#ZoomButton { border: none; background: transparent; color: #4E5969;
                         border-radius: 4px; padding: 0 6px; }
QToolButton#ZoomButton:hover { background: #F2F3F5; color: #3668D8; }
QSlider::groove:horizontal { height: 4px; background: #E5E6EB; border-radius: 2px; }
QSlider::sub-page:horizontal { height: 4px; background: #3668D8; border-radius: 2px; }
QSlider::add-page:horizontal { height: 4px; background: #E5E6EB; border-radius: 2px; }
QSlider::handle:horizontal { width: 12px; height: 12px; margin: -4px 0;
                             border-radius: 6px; background: #FFFFFF;
                             border: 1px solid #C9CDD4; }
QSlider::handle:horizontal:hover { border-color: #3668D8; background: #EAF0FF; }
QSlider::handle:horizontal:pressed { border-color: #3668D8; background: #3668D8; }

QScrollBar:vertical { background: transparent; width: 10px; margin: 2px 1px; }
QScrollBar::handle:vertical { background: #C9CDD4; border-radius: 3px; min-height: 28px;
                              margin: 0 1px; }
QScrollBar::handle:vertical:hover { background: #A9B0BA; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 1px 2px; }
QScrollBar::handle:horizontal { background: #C9CDD4; border-radius: 3px; min-width: 28px;
                                margin: 1px 0; }
QScrollBar::handle:horizontal:hover { background: #A9B0BA; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; background: transparent;
                                             border: none; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
QAbstractScrollArea::corner { background: transparent; }
QDockWidget { color: #1F2329; }
QDockWidget::title { background: #FFFFFF; padding: 6px 10px; border-bottom: 1px solid #E9EBF0; }
)";

} // namespace

MainWindow::MainWindow(QWidget *parent, bool startWithHome)
    : FramelessWindow(parent)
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
        tabRow->setFixedHeight(42);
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
    auto *grid = new QGridLayout(content);
    grid->setContentsMargins(12, 0, 12, 0);
    grid->setHorizontalSpacing(0);
    grid->setVerticalSpacing(2);

    QWidget *ribbonHolder = buildRibbonHolder(content);
    m_ribbonHolder = ribbonHolder;
    QWidget *sidebar = buildSidebar();
    m_sidebar = sidebar;
    QWidget *canvasColumn = buildCanvasArea();
    m_canvasColumn = canvasColumn;

    m_propertyDrawer = new QWidget(content);
    m_propertyDrawer->setObjectName(QStringLiteral("PropertyDrawer"));
    m_propertyDrawer->setFixedWidth(0);
    m_propertyDrawer->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    m_propertyDrawer->hide();
    m_propertyDrawer->installEventFilter(this);

    grid->addWidget(ribbonHolder, 0, 0, 1, 3);
    grid->addWidget(sidebar, 1, 0);
    grid->addWidget(canvasColumn, 1, 1);
    grid->addWidget(m_propertyDrawer, 1, 2);
    grid->setColumnStretch(1, 1);
    grid->setRowStretch(1, 1);
    m_contentGrid = grid;

    rootLayout->addWidget(content, 1);

    m_appRoot = root;
    m_centralStack = new QStackedWidget(this);
    m_centralStack->setObjectName(QStringLiteral("CentralStack"));
    m_centralStack->addWidget(m_appRoot);
    m_loginPage = new LoginPage(m_centralStack);
    m_centralStack->addWidget(m_loginPage);
    connect(m_loginPage, &LoginPage::loginSucceeded, this, &MainWindow::finishLogin);
    setCentralWidget(m_centralStack);

    buildStatusBar();
    buildPropertyDock();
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

    QSettings settings;
    const QByteArray geometry = settings.value(QStringLiteral("windowGeometry")).toByteArray();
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
    setRibbonVisible(settings.value(QStringLiteral("ribbonVisible"), true).toBool(), false);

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
    setWindowTitle(QStringLiteral("登录 - FlowGraph"));
}

void MainWindow::finishLogin(const QString &username)
{
    if (!m_loginVisible)
        return;
    m_loginVisible = false;
    m_loginUser = username;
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
    layout->setContentsMargins(0, 4, 0, 0);
    layout->setSpacing(0);

    m_ribbonTabs = new NavTabBar(top);
    m_ribbonTabs->addTab(QStringLiteral("开始"));
    m_ribbonTabs->addTab(QStringLiteral("排列"));
    m_ribbonTabs->addTab(QStringLiteral("页面"));

    auto *tabRow = new QWidget(top);
    auto *tabLayout = new QHBoxLayout(tabRow);
    tabLayout->setContentsMargins(0, 0, 0, 0);
    tabLayout->addStretch(1);
    tabLayout->addWidget(m_ribbonTabs);
    tabLayout->addStretch(1);

    // 始终可见的工具栏开关：即使工具栏被隐藏，也能从这里重新唤出
    m_topToolbarButton = new IconButton(tabRow);
    m_topToolbarButton->setIconName(QStringLiteral("grid"), 15);
    m_topToolbarButton->setToolTip(QStringLiteral("显示/隐藏工具栏 (Ctrl+Shift+T)"));
    m_topToolbarButton->setCheckable(true);
    m_topToolbarButton->setChecked(true);
    connect(m_topToolbarButton, &IconButton::clicked, this, [this](bool checked) {
        setRibbonVisible(checked, true);
    });
    tabLayout->addWidget(m_topToolbarButton);
    layout->addWidget(tabRow);
    layout->addSpacing(2);

    return top;
}

QWidget *MainWindow::buildRibbonHolder(QWidget *parent)
{
    auto *holder = new QWidget(parent);
    holder->setObjectName(QStringLiteral("RibbonHolder"));
    holder->setFixedHeight(46);
    auto *holderLayout = new QHBoxLayout(holder);
    holderLayout->setContentsMargins(0, 0, 0, 0);
    holderLayout->setSpacing(0);

    // 每个页签独立成页：按当前页宽度自适应，窗口过窄时才出现横向滚动条
    m_ribbonPages.clear();
    QWidget *startPage = buildRibbonStart();
    QWidget *arrangePage = buildRibbonArrange();
    QWidget *pagePage = buildRibbonPage();
    m_ribbonPages << startPage << arrangePage << pagePage;
    for (QWidget *page : m_ribbonPages) {
        page->setMinimumWidth(page->sizeHint().width());
        page->setFixedHeight(46);
        page->hide();
    }

    m_ribbonScroll = new QScrollArea(holder);
    m_ribbonScroll->setFrameShape(QFrame::NoFrame);
    m_ribbonScroll->setWidgetResizable(true);
    // UX-07：隐藏横向滚动条，溢出时改用左右箭头翻页
    m_ribbonScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_ribbonScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_ribbonScroll->setStyleSheet(
        QStringLiteral("QScrollArea{background:transparent;border:none;}"));
    holderLayout->addWidget(m_ribbonScroll);

    auto makeArrow = [this, holder](const QString &text, bool left) {
        auto *arrow = new QToolButton(holder);
        arrow->setText(text);
        arrow->setFixedSize(18, 26);
        arrow->setCursor(Qt::PointingHandCursor);
        arrow->setFocusPolicy(Qt::NoFocus);
        arrow->setStyleSheet(QStringLiteral(
            "QToolButton{border:1px solid #E5E6EB;border-radius:6px;"
            "background:rgba(255,255,255,235);color:#4E5969;font-size:18px;"
            "font-weight:600;padding:0;}"
            "QToolButton:hover{background:#F2F3F5;color:#3668D8;}"
            "QToolButton:disabled{color:#C9CDD4;background:rgba(255,255,255,180);}"));
        arrow->hide();
        connect(arrow, &QToolButton::clicked, this,
                [this, left] { scrollRibbonBy(left ? -1 : 1); });
        return arrow;
    };
    m_ribbonLeftArrow = makeArrow(QStringLiteral("‹"), true);
    m_ribbonRightArrow = makeArrow(QStringLiteral("›"), false);

    m_ribbonScrollAnim = new QPropertyAnimation(m_ribbonScroll->horizontalScrollBar(),
                                                "value", this);
    m_ribbonScrollAnim->setDuration(150);
    m_ribbonScrollAnim->setEasingCurve(QEasingCurve::OutCubic);

    connect(m_ribbonScroll->horizontalScrollBar(), &QScrollBar::rangeChanged, this,
            [this](int, int) { updateRibbonArrows(); });
    connect(m_ribbonScroll->horizontalScrollBar(), &QScrollBar::valueChanged, this,
            [this](int) { updateRibbonArrows(); });
    holder->installEventFilter(this);

    m_ribbonTabs->setCurrentIndex(0);
    if (!m_ribbonPages.isEmpty()) {
        m_ribbonScroll->setWidget(m_ribbonPages.first());
        m_ribbonPages.first()->show();
    }
    connect(m_ribbonTabs, &NavTabBar::currentChanged, this, [this, holder](int index) {
        if (index < 0 || index >= m_ribbonPages.size() || !m_ribbonScroll)
            return;
        QWidget *page = m_ribbonPages.at(index);
        QWidget *old = m_ribbonScroll->takeWidget();
        if (old && old != page) {
            old->hide();
            old->setParent(holder);
        }
        if (m_ribbonScroll->widget() != page)
            m_ribbonScroll->setWidget(page);
        page->show();
        QTimer::singleShot(0, this, &MainWindow::updateRibbonArrows);
    });
    QTimer::singleShot(0, this, &MainWindow::updateRibbonArrows);
    return holder;
}

QWidget *MainWindow::buildRibbonStart()
{
    auto *panel = new RibbonPanel;
    panel->setFixedHeight(46);

    IconButton *newButton = iconButton(QStringLiteral("new"), QStringLiteral("新建 (Ctrl+N)"));
    IconButton *openButton = iconButton(QStringLiteral("open"), QStringLiteral("打开 (Ctrl+O)"));
    IconButton *saveButton = iconButton(QStringLiteral("save"), QStringLiteral("保存 (Ctrl+S)"));
    connect(newButton, &IconButton::clicked, this, &MainWindow::newDocument);
    connect(openButton, &IconButton::clicked, this, &MainWindow::openDocument);
    connect(saveButton, &IconButton::clicked, this, &MainWindow::saveDocument);
    panel->addWidget(newButton);
    panel->addWidget(openButton);
    panel->addWidget(saveButton);

    IconButton *saveAsButton = iconButton(QStringLiteral("save"),
                                          QStringLiteral("另存为 (Ctrl+Shift+S)"));
    connect(saveAsButton, &IconButton::clicked, this, &MainWindow::saveDocumentAs);
    panel->addWidget(saveAsButton);

    IconButton *recentButton = iconButton(QStringLiteral("open"),
                                          QStringLiteral("最近打开的文件"));
    connect(recentButton, &IconButton::clicked, this, &MainWindow::showRecentMenu);
    panel->addWidget(recentButton);

    IconButton *templateButton = iconButton(QStringLiteral("document"), QStringLiteral("模板"));
    connect(templateButton, &IconButton::clicked, this, &MainWindow::showTemplateMenu);
    panel->addWidget(templateButton);
    panel->addSeparator();

    m_undoButton = iconButton(QStringLiteral("undo"), QStringLiteral("撤销 (Ctrl+Z)"));
    m_redoButton = iconButton(QStringLiteral("redo"), QStringLiteral("重做 (Ctrl+Y)"));
    m_undoButton->setEnabled(false);
    m_redoButton->setEnabled(false);
    connect(m_undoButton, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->undo();
    });
    connect(m_redoButton, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->redo();
    });
    panel->addWidget(m_undoButton);
    panel->addWidget(m_redoButton);

    IconButton *connectorTool = iconButton(QStringLiteral("connector"),
                                           QStringLiteral("连线工具"));
    connect(connectorTool, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->beginConnectorTool();
    });
    panel->addWidget(connectorTool);

    m_fontCombo = makeCombo(100);
    auto *fontCombo = m_fontCombo;
    const QStringList families = {
        QStringLiteral("PingFang SC"), QStringLiteral("微软雅黑"),
        QStringLiteral("Helvetica Neue"), QStringLiteral("Arial"),
        QStringLiteral("Songti SC")};
    fontCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    fontCombo->addItems(families);
    fontCombo->setCurrentIndex(0);
    panel->addWidget(fontCombo);

    m_sizeCombo = makeCombo(54);
    auto *sizeCombo = m_sizeCombo;
    const QStringList sizes = {QStringLiteral("10px"),  QStringLiteral("11px"),
                               QStringLiteral("12px"), QStringLiteral("13px"),
                               QStringLiteral("14px"), QStringLiteral("16px"),
                               QStringLiteral("18px"), QStringLiteral("20px"),
                               QStringLiteral("24px"), QStringLiteral("32px"),
                               QStringLiteral("48px")};
    sizeCombo->addItems(sizes);
    sizeCombo->setCurrentIndex(3);
    panel->addWidget(sizeCombo);

    m_boldButton = iconButton(QStringLiteral("bold"), QStringLiteral("加粗"));
    m_boldButton->setCheckable(true);
    m_italicButton = iconButton(QStringLiteral("italic"), QStringLiteral("斜体"));
    m_italicButton->setCheckable(true);
    m_underlineButton = iconButton(QStringLiteral("underline"), QStringLiteral("下划线"));
    m_underlineButton->setCheckable(true);
    panel->addWidget(m_boldButton);
    panel->addWidget(m_italicButton);
    panel->addWidget(m_underlineButton);

    m_alignCombo = makeCombo(52);
    m_alignCombo->addItem(QStringLiteral("左对齐"), int(Qt::AlignLeft | Qt::AlignVCenter));
    m_alignCombo->addItem(QStringLiteral("居中"), int(Qt::AlignHCenter | Qt::AlignVCenter));
    m_alignCombo->addItem(QStringLiteral("右对齐"), int(Qt::AlignRight | Qt::AlignVCenter));
    m_alignCombo->setCurrentIndex(1);
    panel->addWidget(m_alignCombo);

    connect(fontCombo, &QComboBox::currentIndexChanged, this, [this](int) {
        if (m_canvas)
            m_canvas->setSelectedTextFamily(m_fontCombo->currentText());
    });
    connect(sizeCombo, &QComboBox::currentIndexChanged, this, [this](int) {
        if (!m_canvas)
            return;
        const QString text = m_sizeCombo->currentText().remove(QStringLiteral("px"));
        m_canvas->setSelectedTextSize(text.toInt());
    });
    connect(m_boldButton, &IconButton::toggled, this, [this](bool on) {
        if (m_canvas)
            m_canvas->setSelectedTextBold(on);
    });
    connect(m_italicButton, &IconButton::toggled, this, [this](bool on) {
        if (m_canvas)
            m_canvas->setSelectedTextItalic(on);
    });
    connect(m_underlineButton, &IconButton::toggled, this, [this](bool on) {
        if (m_canvas)
            m_canvas->setSelectedTextUnderline(on);
    });
    connect(m_alignCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (m_canvas)
            m_canvas->setSelectedTextAlign(Qt::Alignment(m_alignCombo->itemData(index).toInt()));
    });
    m_propertyControls << fontCombo << sizeCombo << m_boldButton << m_italicButton
                       << m_underlineButton << m_alignCombo;

    m_textColorButton = iconButton(QStringLiteral("text-color"), QStringLiteral("字体颜色"));
    IconButton *lineColor = iconButton(QStringLiteral("line-color"), QStringLiteral("线条颜色"));
    connect(m_textColorButton, &IconButton::clicked, this, [this] {
        if (!m_canvas)
            return;
        ShapeItem *shape = m_canvas->singleSelectedShape();
        const QColor initial = shape ? shape->style.textColor : QColor(0x1F, 0x23, 0x29);
        const QColor color = ColorPickerDialog::getColor(this, QStringLiteral("字体颜色"),
                                                         initial, false);
        if (color.isValid())
            m_canvas->setSelectedTextColor(color);
    });
    connect(lineColor, &IconButton::clicked, this, [this] {
        if (!m_canvas)
            return;
        QColor initial(0x4E, 0x59, 0x69);
        if (m_canvas->selectedConnector())
            initial = m_canvas->selectedConnector()->style.stroke;
        else if (!m_canvas->selectedShapes().isEmpty())
            initial = m_canvas->selectedShapes().first()->style.stroke;
        const QColor color = ColorPickerDialog::getColor(this, QStringLiteral("线条颜色"),
                                                         initial, false);
        if (!color.isValid())
            return;
        if (m_canvas->selectedConnector())
            m_canvas->setConnectorStroke(color);
        else
            m_canvas->setSelectedStroke(color);
    });
    panel->addWidget(m_textColorButton);
    panel->addWidget(lineColor);
    m_propertyControls << m_textColorButton << lineColor;

    auto *widthCombo = makeCombo(66);
    for (int w = 1; w <= 6; ++w) {
        widthCombo->addItem(QIcon(icons::lineWidth(w, 16)), QStringLiteral("%1px").arg(w));
    }
    panel->addWidget(widthCombo);
    connect(widthCombo, &QComboBox::currentIndexChanged, this, [this, widthCombo](int) {
        if (!m_canvas)
            return;
        const double width = widthCombo->currentIndex() + 1;
        if (m_canvas->selectedConnector())
            m_canvas->setConnectorLineWidth(width);
        else if (!m_canvas->selectedShapes().isEmpty())
            m_canvas->setSelectedShapeLineWidth(width);
    });
    m_propertyControls << widthCombo;

    auto *styleCombo = makeCombo(68);
    styleCombo->addItem(QIcon(icons::lineStyle(Qt::SolidLine, 16)), QStringLiteral("实线"));
    styleCombo->addItem(QIcon(icons::lineStyle(Qt::DashLine, 16)), QStringLiteral("虚线"));
    styleCombo->addItem(QIcon(icons::lineStyle(Qt::DotLine, 16)), QStringLiteral("点线"));
    panel->addWidget(styleCombo);
    connect(styleCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (!m_canvas)
            return;
        const Qt::PenStyle style = index == 1 ? Qt::DashLine
                                   : index == 2 ? Qt::DotLine
                                                : Qt::SolidLine;
        if (m_canvas->selectedConnector())
            m_canvas->setConnectorLineStyle(style);
        else if (!m_canvas->selectedShapes().isEmpty())
            m_canvas->setSelectedShapeLineStyle(style);
    });
    m_propertyControls << styleCombo;

    auto *connectorCombo = makeCombo(50);
    connectorCombo->addItems({QStringLiteral("直线"), QStringLiteral("折线"),
                              QStringLiteral("曲线")});
    connectorCombo->setCurrentIndex(1); // 新建连接线默认正交折线
    m_connectorRouteCombo = connectorCombo;
    panel->addWidget(connectorCombo);
    connect(connectorCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (m_canvas)
            m_canvas->setConnectorRoute(index);
    });
    m_propertyControls << connectorCombo;

    auto *startArrowCombo = makeCombo(92);
    auto *endArrowCombo = makeCombo(92);
    const QStringList arrowNames = {QStringLiteral("无"), QStringLiteral("实心箭头"),
                                    QStringLiteral("空心箭头"), QStringLiteral("圆点")};
    for (int i = 0; i < arrowNames.size(); ++i) {
        startArrowCombo->addItem(QIcon(icons::arrowStyle(i, 16)), arrowNames.at(i));
        endArrowCombo->addItem(QIcon(icons::arrowStyle(i, 16)), arrowNames.at(i));
    }
    startArrowCombo->setCurrentIndex(0);
    endArrowCombo->setCurrentIndex(1);
    panel->addWidget(startArrowCombo);
    panel->addWidget(endArrowCombo);

    const auto applyArrows = [this, startArrowCombo, endArrowCombo] {
        if (m_canvas && m_canvas->selectedConnector())
            m_canvas->setConnectorArrows(startArrowCombo->currentIndex(),
                                         endArrowCombo->currentIndex());
    };
    connect(startArrowCombo, &QComboBox::currentIndexChanged, this, applyArrows);
    connect(endArrowCombo, &QComboBox::currentIndexChanged, this, applyArrows);
    m_propertyControls << connectorCombo << startArrowCombo << endArrowCombo;

    panel->addStretch();

    IconButton *beautify = iconButton(QStringLiteral("beautify"), QStringLiteral("一键美化"));
    connect(beautify, &IconButton::clicked, this, [this] {
        if (!m_canvas)
            return;
        ContextMenu menu(this);
        QAction *simple = menu.addAction(QStringLiteral("简约"));
        QAction *business = menu.addAction(QStringLiteral("商务"));
        QAction *handmade = menu.addAction(QStringLiteral("手绘"));
        QAction *chosen = menu.exec(QCursor::pos());
        if (chosen == simple)
            m_canvas->applyTheme(0);
        else if (chosen == business)
            m_canvas->applyTheme(1);
        else if (chosen == handmade)
            m_canvas->applyTheme(2);
    });
    panel->addWidget(beautify);

    return panel;
}

QWidget *MainWindow::buildRibbonArrange()
{
    auto *panel = new RibbonPanel;
    panel->setFixedHeight(46);

    auto addAction = [this, panel](const QString &icon, const QString &text,
                                   void (Canvas::*slot)()) {
        IconButton *button = iconButton(icon, text, true, text);
        connect(button, &IconButton::clicked, this, [this, slot] {
            if (m_canvas)
                (m_canvas->*slot)();
        });
        panel->addWidget(button);
        return button;
    };

    addAction(QStringLiteral("layer-up"), QStringLiteral("上移"), &Canvas::raiseSelection);
    addAction(QStringLiteral("layer-down"), QStringLiteral("下移"), &Canvas::lowerSelection);
    addAction(QStringLiteral("layer-top"), QStringLiteral("置顶"), &Canvas::bringSelectionToFront);
    addAction(QStringLiteral("layer-bottom"), QStringLiteral("置底"), &Canvas::sendSelectionToBack);
    panel->addSeparator();

    auto addTodoButton = [this, panel](const QString &icon, const QString &text) {
        IconButton *button = iconButton(icon, text, true, text);
        connect(button, &IconButton::clicked, this, [this, text] {
            showTodo(QStringLiteral("「%1」将在 M5 接入").arg(text));
        });
        panel->addWidget(button);
        return button;
    };

    auto addAlign = [this, panel](const QString &icon, const QString &text, Qt::Alignment edge) {
        IconButton *button = iconButton(icon, text, true, text);
        connect(button, &IconButton::clicked, this, [this, edge] {
            if (m_canvas)
                m_canvas->alignSelection(edge);
        });
        panel->addWidget(button);
    };
    addAlign(QStringLiteral("align-left"), QStringLiteral("左对齐"), Qt::AlignLeft);
    addAlign(QStringLiteral("align-center-h"), QStringLiteral("水平居中"), Qt::AlignHCenter);
    addAlign(QStringLiteral("align-right"), QStringLiteral("右对齐"), Qt::AlignRight);
    addAlign(QStringLiteral("align-top"), QStringLiteral("顶端对齐"), Qt::AlignTop);
    addAlign(QStringLiteral("align-middle-v"), QStringLiteral("垂直居中"), Qt::AlignVCenter);
    addAlign(QStringLiteral("align-bottom"), QStringLiteral("底端对齐"), Qt::AlignBottom);
    panel->addSeparator();

    auto addDistribute = [this, panel](const QString &icon, const QString &text, bool horizontal) {
        IconButton *button = iconButton(icon, text, true, text);
        connect(button, &IconButton::clicked, this, [this, horizontal] {
            if (m_canvas)
                m_canvas->distributeSelection(horizontal);
        });
        panel->addWidget(button);
    };
    addDistribute(QStringLiteral("distribute-h"), QStringLiteral("水平等间距"), true);
    addDistribute(QStringLiteral("distribute-v"), QStringLiteral("垂直等间距"), false);
    panel->addSeparator();

    auto addEqualize = [this, panel](const QString &text, bool width) {
        IconButton *button = labelButton(text, text);
        connect(button, &IconButton::clicked, this, [this, width] {
            if (m_canvas)
                m_canvas->equalizeSelection(width);
        });
        panel->addWidget(button);
    };
    addEqualize(QStringLiteral("等宽"), true);
    addEqualize(QStringLiteral("等高"), false);
    panel->addSeparator();

    (void)addTodoButton;
    IconButton *groupButton = iconButton(QStringLiteral("group"), QStringLiteral("组合"),
                                         true, QStringLiteral("组合"));
    connect(groupButton, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->groupSelection();
    });
    panel->addWidget(groupButton);

    IconButton *ungroupButton = iconButton(QStringLiteral("ungroup"), QStringLiteral("取消组合"),
                                           true, QStringLiteral("取消组合"));
    connect(ungroupButton, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->ungroupSelection();
    });
    panel->addWidget(ungroupButton);
    panel->addStretch();

    return panel;
}

QWidget *MainWindow::buildRibbonPage()
{
    auto *panel = new RibbonPanel;
    panel->setFixedHeight(46);

    m_pageSizeCombo = makeCombo(94);
    m_pageSizeCombo->addItem(QStringLiteral("自定义"), QVariant());
    m_pageSizeCombo->addItem(QStringLiteral("A3 尺寸"), QVariant::fromValue(QSizeF(1500, 2100)));
    m_pageSizeCombo->addItem(QStringLiteral("A4 尺寸"), QVariant::fromValue(QSizeF(1050, 1500)));
    m_pageSizeCombo->addItem(QStringLiteral("A5 尺寸"), QVariant::fromValue(QSizeF(750, 1050)));
    m_pageSizeCombo->setCurrentIndex(2);
    connect(m_pageSizeCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        const QSizeF size = m_pageSizeCombo->itemData(index).toSizeF();
        if (!size.isEmpty())
            applyPagePreset(size);
        else
            promptCustomPageSize();
    });
    panel->addWidget(m_pageSizeCombo);

    IconButton *customSize = labelButton(QStringLiteral("自定义"),
                                         QStringLiteral("自定义页面宽高（100～10000 px）"));
    connect(customSize, &IconButton::clicked, this, &MainWindow::promptCustomPageSize);
    panel->addWidget(customSize);

    IconButton *orientation = labelButton(QStringLiteral("横/纵"),
                                          QStringLiteral("切换横向 / 纵向"));
    connect(orientation, &IconButton::clicked, this, &MainWindow::swapPageOrientation);
    panel->addWidget(orientation);

    IconButton *newPage = iconButton(QStringLiteral("new"), QStringLiteral("新建页面"));
    connect(newPage, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->addPage();
    });
    panel->addWidget(newPage);

    IconButton *pageOps = labelButton(QStringLiteral("页面 ▾"),
                                      QStringLiteral("重命名 / 复制 / 移动 / 删除页面"));
    connect(pageOps, &IconButton::clicked, this, [this, pageOps] {
        if (!m_canvas)
            return;
        const int current = m_canvas->currentPage();
        ContextMenu menu(this);
        QAction *rename = menu.addAction(QStringLiteral("重命名页面…"));
        QAction *duplicate = menu.addAction(QStringLiteral("复制页面"));
        QAction *moveLeft = menu.addAction(QStringLiteral("左移"));
        moveLeft->setEnabled(current > 0);
        QAction *moveRight = menu.addAction(QStringLiteral("右移"));
        moveRight->setEnabled(current < m_canvas->pageCount() - 1);
        menu.addSeparator();
        QAction *remove = menu.addAction(QStringLiteral("删除页面"));
        remove->setEnabled(m_canvas->pageCount() > 1);
        QAction *chosen = menu.exec(pageOps->mapToGlobal(QPoint(0, pageOps->height())));
        if (chosen == rename)
            renamePageAt(current);
        else if (chosen == duplicate)
            m_canvas->duplicateCurrentPage();
        else if (chosen == moveLeft)
            m_canvas->movePage(current, current - 1);
        else if (chosen == moveRight)
            m_canvas->movePage(current, current + 1);
        else if (chosen == remove)
            m_canvas->removePage(current);
    });
    panel->addWidget(pageOps);
    panel->addSeparator();

    IconButton *background = iconButton(QStringLiteral("line-color"),
                                       QStringLiteral("页面背景颜色"));
    connect(background, &IconButton::clicked, this, &MainWindow::choosePageBackground);
    panel->addWidget(background);

    m_ribbonGridButton = iconButton(QStringLiteral("grid"), QStringLiteral("显示网格"));
    m_ribbonGridButton->setCheckable(true);
    m_ribbonGridButton->setChecked(true);
    connect(m_ribbonGridButton, &IconButton::clicked, this,
            [this](bool checked) { setGridVisible(checked); });
    panel->addWidget(m_ribbonGridButton);

    IconButton *snap = iconButton(QStringLiteral("grid"), QStringLiteral("吸附到网格"));
    snap->setCheckable(true);
    snap->setChecked(true);
    connect(snap, &IconButton::clicked, this, [this](bool checked) {
        m_canvas->setSnapToGrid(checked);
    });
    panel->addWidget(snap);

    m_toolbarToggleButton = iconButton(QStringLiteral("grid"),
                                       QStringLiteral("显示/隐藏工具栏 (Ctrl+Shift+T)"));
    m_toolbarToggleButton->setCheckable(true);
    m_toolbarToggleButton->setChecked(true);
    connect(m_toolbarToggleButton, &IconButton::clicked, this,
            [this](bool checked) { setRibbonVisible(checked, true); });
    panel->addWidget(m_toolbarToggleButton);

    panel->addSeparator();

    IconButton *fit = iconButton(QStringLiteral("fit"), QStringLiteral("适应窗口"));
    connect(fit, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->fitToWindow();
    });
    panel->addWidget(fit);

    IconButton *actual = labelButton(QStringLiteral("1:1"), QStringLiteral("100% 显示"));
    connect(actual, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->zoomReset();
    });
    panel->addWidget(actual);

    panel->addSeparator();

    m_zoomCombo = makeCombo(82);
    const QList<int> zooms = {25, 50, 75, 100, 125, 150, 200};
    for (int z : zooms)
        m_zoomCombo->addItem(QStringLiteral("%1%").arg(z), z);
    m_zoomCombo->setCurrentIndex(3);
    connect(m_zoomCombo, &QComboBox::activated, this, [this](int index) {
        if (!m_canvas)
            return;
        const int percent = m_zoomCombo->itemData(index).toInt();
        m_canvas->setZoom(percent / 100.0, QPointF(m_canvas->viewport()->rect().center()));
    });
    panel->addWidget(m_zoomCombo);

    panel->addSeparator();

    auto addExport = [this, panel](const QString &icon, const QString &text,
                                   void (MainWindow::*slot)()) {
        IconButton *button = iconButton(icon, text, false);
        connect(button, &IconButton::clicked, this, [this, slot] { (this->*slot)(); });
        panel->addWidget(button);
    };
    addExport(QStringLiteral("image"), QStringLiteral("导出 PNG"), &MainWindow::exportPng);
    addExport(QStringLiteral("document"), QStringLiteral("导出 PDF"), &MainWindow::exportPdf);
    addExport(QStringLiteral("document"), QStringLiteral("导出 SVG"), &MainWindow::exportSvg);

    IconButton *copyImage = iconButton(QStringLiteral("image"), QStringLiteral("复制为图片"));
    connect(copyImage, &IconButton::clicked, this, &MainWindow::copyAsImage);
    panel->addWidget(copyImage);

    panel->addStretch();
    return panel;
}

// ---------------------------------------------------------------- 左侧

QWidget *MainWindow::buildSidebar()
{
    auto *card = new Card(this);
    card->setFillColor(QColor(0xF5, 0xF5, 0xF5));
    card->setBorderVisible(false);
    card->setRadius(6);
    card->setFixedWidth(224);

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(10, 8, 10, 10);
    layout->setSpacing(8);

    m_sideTabs = new NavTabBar(card);
    m_sideTabs->setCompact(true);
    m_sideTabs->setAlignment(Qt::AlignLeft);
    m_sideTabs->addTab(QStringLiteral("图形库"));
    m_sideTabs->addTab(QStringLiteral("风格"));

    auto *tabRow = new QWidget(card);
    auto *tabLayout = new QHBoxLayout(tabRow);
    tabLayout->setContentsMargins(0, 0, 0, 0);
    tabLayout->addWidget(m_sideTabs);
    tabLayout->addStretch(1);
    layout->addWidget(tabRow);

    m_sidebarStack = new QStackedWidget(card);
    layout->addWidget(m_sidebarStack, 1);

    // --- 图形库页
    auto *libraryPage = new QWidget(m_sidebarStack);
    auto *libraryLayout = new QVBoxLayout(libraryPage);
    libraryLayout->setContentsMargins(0, 0, 0, 0);
    libraryLayout->setSpacing(8);

    m_search = new SearchBox(libraryPage);
    m_search->setObjectName(QStringLiteral("SearchBox"));
    m_search->setPlaceholderText(QStringLiteral("请输入搜索内容"));
    libraryLayout->addWidget(m_search);

    auto *scroll = new QScrollArea(libraryPage);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *content = new QWidget(scroll);
    content->setObjectName(QStringLiteral("ScrollContent"));
    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 2, 0);
    contentLayout->setSpacing(6);

    // 最近使用分组
    m_recentHeader = new QLabel(QStringLiteral("最近使用"), content);
    m_recentHeader->setObjectName(QStringLiteral("SectionHeader"));
    contentLayout->addWidget(m_recentHeader);
    m_recentPalette = new ShapePalette({}, 5, content);
    connect(m_recentPalette, &ShapePalette::shapeActivated, this, [this](shapes::Kind kind) {
        recordRecentShape(kind);
        m_canvas->beginShapeTool(kind);
    });
    contentLayout->addWidget(m_recentPalette);
    m_recentHeader->hide();
    m_recentPalette->hide();

    addShapeGroup(contentLayout, QStringLiteral("基础图形"), shapes::basicGroup());
    addShapeGroup(contentLayout, QStringLiteral("Flowchart 流程图"), shapes::flowchartGroup());

    // 更多图形分组（默认收起，由底部按钮展开）
    const QVector<shapes::Kind> moreKinds = {
        shapes::Kind::Document, shapes::Kind::Cylinder, shapes::Kind::Parallelogram,
        shapes::Kind::Arrow, shapes::Kind::Line, shapes::Kind::Polyline,
        shapes::Kind::ConnectorPoint, shapes::Kind::Text, shapes::Kind::Pentagon,
        shapes::Kind::Hexagon, shapes::Kind::Star, shapes::Kind::Triangle,
    };
    addShapeGroup(contentLayout, QStringLiteral("更多图形"), moreKinds);
    m_moreGroupIndex = m_shapeGroups.size() - 1;
    m_shapeGroups[m_moreGroupIndex].enabled = false;
    m_shapeGroups[m_moreGroupIndex].header->hide();
    m_shapeGroups[m_moreGroupIndex].palette->hide();
    refreshRecentShapes();

    contentLayout->addStretch(1);

    scroll->setWidget(content);
    libraryLayout->addWidget(scroll, 1);

    auto *more = new QPushButton(QStringLiteral("更多图形"), libraryPage);
    more->setObjectName(QStringLiteral("MoreShapes"));
    more->setCursor(Qt::PointingHandCursor);
    connect(more, &QPushButton::clicked, this, [this, more] {
        if (m_moreGroupIndex < 0 || m_moreGroupIndex >= m_shapeGroups.size())
            return;
        ShapeGroup &group = m_shapeGroups[m_moreGroupIndex];
        group.enabled = !group.enabled;
        group.userCollapsed = false;
        more->setText(group.enabled ? QStringLiteral("收起更多图形")
                                    : QStringLiteral("更多图形"));
        filterShapes(m_search ? m_search->text() : QString());
    });
    libraryLayout->addWidget(more);
    m_sidebarStack->addWidget(libraryPage);

    // --- 风格页
    auto *stylePage = new QWidget(m_sidebarStack);
    auto *styleLayout = new QVBoxLayout(stylePage);
    styleLayout->setContentsMargins(4, 8, 4, 8);
    auto *hint = new QLabel(QStringLiteral("风格与主题设置将在美化功能（M5）中接入"), stylePage);
    hint->setObjectName(QStringLiteral("PanelHint"));
    hint->setWordWrap(true);
    styleLayout->addWidget(hint);
    styleLayout->addStretch(1);
    m_sidebarStack->addWidget(stylePage);

    connect(m_sideTabs, &NavTabBar::currentChanged,
            m_sidebarStack, &QStackedWidget::setCurrentIndex);
    connect(m_search, &QLineEdit::textChanged, this, &MainWindow::filterShapes);

    return card;
}

void MainWindow::addShapeGroup(QVBoxLayout *layout, const QString &title,
                               const QVector<shapes::Kind> &kinds)
{
    auto *header = new QPushButton(title + QStringLiteral("  ▾"), layout->parentWidget());
    header->setObjectName(QStringLiteral("SectionHeader"));
    header->setFlat(true);
    header->setCursor(Qt::PointingHandCursor);
    header->setStyleSheet(QStringLiteral(
        "QPushButton{border:none;background:transparent;color:#868B94;"
        "font-size:12px;text-align:left;padding:2px 0;}"));
    layout->addWidget(header);

    auto *palette = new ShapePalette(kinds, 5, layout->parentWidget());
    connect(palette, &ShapePalette::shapeActivated, this, [this](shapes::Kind kind) {
        recordRecentShape(kind);
        m_canvas->beginShapeTool(kind);
    });
    layout->addWidget(palette);

    ShapeGroup group;
    group.header = header;
    group.palette = palette;
    m_shapeGroups.append(group);
    const int index = m_shapeGroups.size() - 1;
    const QString baseTitle = title;
    connect(header, &QPushButton::clicked, this, [this, index, baseTitle] {
        if (index < 0 || index >= m_shapeGroups.size())
            return;
        ShapeGroup &g = m_shapeGroups[index];
        g.userCollapsed = !g.userCollapsed;
        if (auto *button = qobject_cast<QPushButton *>(g.header))
            button->setText(baseTitle + (g.userCollapsed ? QStringLiteral("  ▸")
                                                         : QStringLiteral("  ▾")));
        filterShapes(m_search ? m_search->text() : QString());
    });
}

void MainWindow::recordRecentShape(shapes::Kind kind)
{
    QSettings settings;
    QStringList names = settings.value(QStringLiteral("recentShapes")).toStringList();
    const QString type = shapes::typeName(kind);
    names.removeAll(type);
    names.prepend(type);
    while (names.size() > 8)
        names.removeLast();
    settings.setValue(QStringLiteral("recentShapes"), names);
    QTimer::singleShot(0, this, &MainWindow::refreshRecentShapes);
}

void MainWindow::refreshRecentShapes()
{
    if (!m_recentPalette)
        return;
    QSettings settings;
    const QStringList names = settings.value(QStringLiteral("recentShapes")).toStringList();
    QVector<shapes::Kind> kinds;
    for (const QString &name : names) {
        if (const shapes::Def *def = shapes::findByTypeName(name)) {
            if (!kinds.contains(def->kind))
                kinds.append(def->kind);
        }
    }
    m_recentPalette->setKinds(kinds);
    const bool has = !kinds.isEmpty();
    if (m_recentPalette)
        m_recentPalette->setVisible(has);
    if (m_recentHeader)
        m_recentHeader->setVisible(has);
}

void MainWindow::filterShapes(const QString &text)
{
    for (ShapeGroup &group : m_shapeGroups) {
        group.palette->setFilter(text);
        const bool has = group.palette->hasVisibleItems();
        const bool showHeader = group.enabled && (text.isEmpty() || has);
        group.header->setVisible(showHeader);
        const bool showPalette = showHeader && (text.isEmpty() ? !group.userCollapsed : has);
        group.palette->setVisible(showPalette);
    }
    if (m_recentPalette && m_recentHeader) {
        m_recentPalette->setFilter(text);
        const bool has = m_recentPalette->hasVisibleItems();
        m_recentHeader->setVisible(has);
        m_recentPalette->setVisible(has);
    }
}

// ---------------------------------------------------------------- 画布区域

QWidget *MainWindow::buildCanvasArea()
{
    auto *board = new CanvasBoard(this);
    auto *column = board;
    auto *layout = board->contentLayout();
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_canvasStack = new QStackedWidget(board);
    layout->addWidget(m_canvasStack, 1);

    // 画布右上角竖向悬浮工具条（属性 / 网格 / 适应窗口），固定在画板右上角
    m_canvasColumn = column;
    m_floatingTools = buildRail(column);
    column->installEventFilter(this);
    QTimer::singleShot(0, this, &MainWindow::positionFloatingTools);

    return board;
}

QWidget *MainWindow::buildRail(QWidget *parent)
{
    auto *card = new Card(parent);
    card->setFillColor(QColor(0xFF, 0xFF, 0xFF));
    card->setRadius(6);
    // 宽度刚好包住一列按钮，高度刚好包住 3 个按钮，不再垂直拉伸
    card->setFixedSize(36, 96);

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(2);

    m_propertyButton = iconButton(QStringLiteral("property"), QStringLiteral("属性面板"));
    m_propertyButton->setCheckable(true);
    connect(m_propertyButton, &IconButton::clicked, this, &MainWindow::togglePropertyDock);

    m_railGridButton = iconButton(QStringLiteral("grid"), QStringLiteral("显示网格"));
    m_railGridButton->setCheckable(true);
    m_railGridButton->setChecked(true);
    connect(m_railGridButton, &IconButton::clicked, this,
            [this](bool checked) { setGridVisible(checked); });

    IconButton *fit = iconButton(QStringLiteral("fit"), QStringLiteral("适应窗口"));
    connect(fit, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->fitToWindow();
    });

    layout->addWidget(m_propertyButton, 0, Qt::AlignHCenter);
    layout->addWidget(m_railGridButton, 0, Qt::AlignHCenter);
    layout->addWidget(fit, 0, Qt::AlignHCenter);
    card->raise();

    return card;
}

void MainWindow::positionFloatingTools()
{
    if (!m_floatingTools || !m_canvasColumn)
        return;
    const int margin = 12;
    const int x = std::max(0, m_canvasColumn->width() - m_floatingTools->width() - margin);
    m_floatingTools->move(x, margin);
    m_floatingTools->raise();
    m_floatingTools->setVisible(m_canvas != nullptr);
}

void MainWindow::updateRibbonArrows()
{
    if (!m_ribbonScroll || !m_ribbonLeftArrow || !m_ribbonRightArrow || !m_ribbonHolder)
        return;
    QScrollBar *bar = m_ribbonScroll->horizontalScrollBar();
    const bool overflow = bar->maximum() > 0;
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
            QTimer::singleShot(0, this, &MainWindow::updateRibbonArrows);
            break;
        default:
            break;
        }
    } else if (watched == m_ribbonHolder && event->type() == QEvent::Resize) {
        updateRibbonArrows();
    } else if (watched == m_propertyDrawer && event->type() == QEvent::Resize) {
        positionDrawerCard();
    }
    return FramelessWindow::eventFilter(watched, event);
}

void MainWindow::buildPropertyDock()
{
    // 属性面板作为右侧抽屉内容的固定宽卡片，由 m_propertyDrawer 裁剪滑出
    auto *card = new Card(m_propertyDrawer ? m_propertyDrawer : this);
    card->setFillColor(QColor(0xF5, 0xF5, 0xF5));
    card->setRadius(6);
    card->setFixedWidth(kPropertyCardWidth);
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(0, 4, 0, 4);
    layout->setSpacing(0);

    auto *titleRow = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("属性"), card);
    title->setStyleSheet(QStringLiteral(
        "color:#1F2329;font-size:12px;font-weight:600;padding:4px 14px;"));
    titleRow->addWidget(title);
    titleRow->addStretch(1);
    layout->addLayout(titleRow);

    m_propertyPanel = new PropertyPanel(m_canvas, card);
    layout->addWidget(m_propertyPanel, 1);
    m_propertyPanelCard = card;

    m_drawerAnim = new QVariantAnimation(this);
    m_drawerAnim->setDuration(200);
    m_drawerAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_drawerAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        if (!m_propertyDrawer)
            return;
        m_drawerWidth = value.toInt();
        m_propertyDrawer->setFixedWidth(m_drawerWidth);
        positionDrawerCard();
        QTimer::singleShot(0, this, &MainWindow::updateRibbonArrows);
    });
    connect(m_drawerAnim, &QVariantAnimation::finished, this, [this] {
        if (m_propertyDrawer && m_drawerWidth <= 0)
            m_propertyDrawer->hide();
        positionFloatingTools();
        updateRibbonArrows();
    });

    if (m_propertyDrawer) {
        m_propertyDrawer->show();
        positionDrawerCard();
    }
    // 默认收起，画布右缘保持固定 12px 边距；点击属性按钮从右边框滑出
    if (m_propertyButton) {
        const QSignalBlocker blocker(m_propertyButton);
        m_propertyButton->setChecked(false);
    }
    setPropertyDrawerOpen(false, false);
}

void MainWindow::positionDrawerCard()
{
    if (!m_propertyPanelCard || !m_propertyDrawer)
        return;
    const int drawerW = m_propertyDrawer->width();
    const int cardH = std::max(0, m_propertyDrawer->height());
    // 卡片固定 288 宽并贴住抽屉右缘（内容区网格右侧外边距 12px 提供窗口边距）
    m_propertyPanelCard->setGeometry(drawerW - kPropertyCardWidth, 0, kPropertyCardWidth, cardH);
    m_propertyPanelCard->show();
}

void MainWindow::setPropertyDrawerOpen(bool open, bool animate)
{
    if (!m_propertyDrawer)
        return;
    const int target = open ? kPropertyCardWidth : 0;
    if (m_drawerAnim)
        m_drawerAnim->stop();
    if (!animate) {
        m_drawerWidth = target;
        if (open) {
            m_propertyDrawer->show();
            m_propertyDrawer->setFixedWidth(target);
            positionDrawerCard();
        } else {
            m_propertyDrawer->setFixedWidth(0);
            m_propertyDrawer->hide();
        }
        positionFloatingTools();
        updateRibbonArrows();
        return;
    }
    if (!open && m_propertyDrawer->isHidden()) {
        m_drawerWidth = 0;
        return;
    }
    if (open)
        m_propertyDrawer->show();
    if (!m_drawerAnim) {
        m_propertyDrawer->setFixedWidth(target);
        return;
    }
    m_drawerAnim->setStartValue(m_drawerWidth);
    m_drawerAnim->setEndValue(target);
    m_drawerAnim->start();
}

// ---------------------------------------------------------------- 状态栏

void MainWindow::buildStatusBar()
{
    // 页面页签（UX-17）：位于状态栏左侧
    m_statusPageTabs = new QWidget(this);
    auto *pageTabsLayout = new QHBoxLayout(m_statusPageTabs);
    pageTabsLayout->setContentsMargins(6, 0, 8, 0);
    pageTabsLayout->setSpacing(4);

    m_pageTabs = new QTabBar(m_statusPageTabs);
    m_pageTabs->setObjectName(QStringLiteral("PageTabs"));
    m_pageTabs->setDrawBase(false);
    m_pageTabs->setExpanding(false);
    m_pageTabs->setUsesScrollButtons(true);
    m_pageTabs->setFocusPolicy(Qt::NoFocus);
    m_pageTabs->setFixedHeight(24);
    pageTabsLayout->addWidget(m_pageTabs);

    auto *addPageButton = new QToolButton(m_statusPageTabs);
    addPageButton->setObjectName(QStringLiteral("AddPageButton"));
    addPageButton->setText(QStringLiteral("+"));
    addPageButton->setToolTip(QStringLiteral("新建页面"));
    addPageButton->setCursor(Qt::PointingHandCursor);
    addPageButton->setFocusPolicy(Qt::NoFocus);
    addPageButton->setFixedSize(20, 20);
    pageTabsLayout->addWidget(addPageButton);
    statusBar()->addWidget(m_statusPageTabs);

    connect(addPageButton, &QToolButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->addPage();
    });
    connect(m_pageTabs, &QTabBar::currentChanged, this, [this](int index) {
        if (m_canvas && index >= 0 && index != m_canvas->currentPage())
            m_canvas->setCurrentPage(index);
    });
    connect(m_pageTabs, &QTabBar::tabBarDoubleClicked, this,
            [this](int index) { renamePageAt(index); });
    m_pageTabs->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_pageTabs, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        if (!m_canvas)
            return;
        const int tab = m_pageTabs->tabAt(pos);
        ContextMenu menu(this);
        QAction *add = menu.addAction(QStringLiteral("新建页面"));
        QAction *rename = nullptr;
        QAction *duplicate = nullptr;
        QAction *moveLeft = nullptr;
        QAction *moveRight = nullptr;
        QAction *remove = nullptr;
        if (tab >= 0) {
            menu.addSeparator();
            rename = menu.addAction(QStringLiteral("重命名…"));
            duplicate = menu.addAction(QStringLiteral("复制页面"));
            moveLeft = menu.addAction(QStringLiteral("左移"));
            moveLeft->setEnabled(tab > 0);
            moveRight = menu.addAction(QStringLiteral("右移"));
            moveRight->setEnabled(tab < m_canvas->pageCount() - 1);
            remove = menu.addAction(QStringLiteral("删除页面"));
            remove->setEnabled(m_canvas->pageCount() > 1);
        }
        QAction *chosen = menu.exec(m_pageTabs->mapToGlobal(pos));
        if (!chosen)
            return;
        if (chosen == add)
            m_canvas->addPage();
        else if (chosen == rename)
            renamePageAt(tab);
        else if (chosen == duplicate) {
            m_canvas->setCurrentPage(tab);
            m_canvas->duplicateCurrentPage();
        } else if (chosen == moveLeft)
            m_canvas->movePage(tab, tab - 1);
        else if (chosen == moveRight)
            m_canvas->movePage(tab, tab + 1);
        else if (chosen == remove)
            m_canvas->removePage(tab);
    });

    m_statChars = new QLabel(QStringLiteral("字数: 0"), this);
    m_statChars->setObjectName(QStringLiteral("Stat"));
    m_statShapes = new QLabel(QStringLiteral("图形数: 0"), this);
    m_statShapes->setObjectName(QStringLiteral("Stat"));
    statusBar()->addWidget(m_statChars);
    statusBar()->addWidget(m_statShapes);

    m_hintLabel = new QLabel(this);
    m_hintLabel->setObjectName(QStringLiteral("Hint"));
    m_hintLabel->setStyleSheet(QStringLiteral("color: #3668D8; font-size: 12px;"));
    m_hintLabel->hide();
    statusBar()->addWidget(m_hintLabel, 1);

    m_hintTimer = new QTimer(this);
    m_hintTimer->setSingleShot(true);
    m_hintTimer->setInterval(2600);
    connect(m_hintTimer, &QTimer::timeout, m_hintLabel, &QWidget::hide);

    auto *zoomBox = new QWidget(this);
    auto *zoomLayout = new QHBoxLayout(zoomBox);
    zoomLayout->setContentsMargins(0, 0, 10, 0);
    zoomLayout->setSpacing(4);

    auto *minus = new QToolButton(zoomBox);
    minus->setObjectName(QStringLiteral("ZoomButton"));
    minus->setText(QStringLiteral("−"));
    minus->setFixedSize(24, 20);

    auto *plus = new QToolButton(zoomBox);
    plus->setObjectName(QStringLiteral("ZoomButton"));
    plus->setText(QStringLiteral("+"));
    plus->setFixedSize(24, 20);

    m_zoomSlider = new QSlider(Qt::Horizontal, zoomBox);
    m_zoomSlider->setRange(10, 400);
    m_zoomSlider->setFixedWidth(150);
    m_zoomSlider->setValue(100);

    m_zoomLabel = new QLabel(QStringLiteral("100%"), zoomBox);
    m_zoomLabel->setObjectName(QStringLiteral("Stat"));
    m_zoomLabel->setFixedWidth(46);
    m_zoomLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    zoomLayout->addWidget(minus);
    zoomLayout->addWidget(m_zoomSlider);
    zoomLayout->addWidget(plus);
    zoomLayout->addWidget(m_zoomLabel);
    statusBar()->addPermanentWidget(zoomBox);
    m_statusZoomBox = zoomBox;

    connect(minus, &QToolButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->zoomOut();
    });
    connect(plus, &QToolButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->zoomIn();
    });
    connect(m_zoomSlider, &QSlider::valueChanged, this, [this](int value) {
        if (m_canvas)
            m_canvas->setZoom(value / 100.0, QPointF(m_canvas->viewport()->rect().center()));
    });
}

// ---------------------------------------------------------------- 通用

void MainWindow::applyStyle()
{
    setStyleSheet(QString::fromUtf8(kStyleSheet));
}

// ---------------------------------------------------------------- 多文档标签（UX-18）

void MainWindow::setupDocumentTabs()
{
    m_docTabs = new DocumentTabBar(this);
    setTitleBarContent(m_docTabs);

    connect(m_docTabs, &DocumentTabBar::currentChanged, this, [this](int index) {
        if (index >= 0 && index < m_tabEntries.size() && index != m_activeTab)
            activateTab(index);
    });
    connect(m_docTabs, &DocumentTabBar::addRequested, this, &MainWindow::newDocument);
    connect(m_docTabs, &DocumentTabBar::newBlankRequested, this,
            &MainWindow::applyNewBlankPreset);
    connect(m_docTabs, &DocumentTabBar::newTemplateRequested, this,
            [this](int index) { applyBuiltinTemplate(index); });
    connect(m_docTabs, &DocumentTabBar::closeRequested, this, [this](int index) {
        closeTabAt(index);
    });
    connect(m_docTabs, &DocumentTabBar::tabMoveRequested, this, [this](int from, int to) {
        if (from < 0 || to < 0 || from >= m_tabEntries.size() || to >= m_tabEntries.size())
            return;
        m_tabEntries.move(from, to);
        if (m_activeTab == from)
            m_activeTab = to;
        else if (from < m_activeTab && to >= m_activeTab)
            --m_activeTab;
        else if (from > m_activeTab && to <= m_activeTab)
            ++m_activeTab;
    });
    connect(m_docTabs, &DocumentTabBar::contextMenuRequested, this,
            [this](int index, const QPoint &globalPos) {
                showTabContextMenu(index, globalPos);
            });
}

int MainWindow::indexOfCanvas(Canvas *canvas) const
{
    if (!canvas)
        return -1;
    for (int i = 0; i < m_tabEntries.size(); ++i) {
        if (m_tabEntries.at(i).type == TabEntry::Type::Document
            && m_tabEntries.at(i).canvas == canvas) {
            return i;
        }
    }
    return -1;
}

void MainWindow::updateTabLabel(Canvas *canvas)
{
    if (!canvas || !m_docTabs)
        return;
    const int index = indexOfCanvas(canvas);
    if (index < 0)
        return;
    const QString path = canvas->filePath();
    const QString name = path.isEmpty() ? QStringLiteral("未命名") : QFileInfo(path).fileName();
    const QString dirty = canvas->isModified() ? QStringLiteral(" •") : QString();
    m_docTabs->setTabLabel(index, name + dirty, path.isEmpty() ? name : path);
    m_docTabs->setTabIcon(index, QIcon(svgicons::pixmap(QStringLiteral("document"), 14,
                                                        QColor(0x36, 0x68, 0xD8))));
}

void MainWindow::attachCanvas(Canvas *canvas)
{
    if (!canvas)
        return;
    connect(canvas, &Canvas::pagesChanged, this, [this, canvas] {
        updateTabLabel(canvas);
        if (canvas == m_canvas)
            refreshPageTabs();
    });
    connect(canvas, &Canvas::currentPageChanged, this, [this, canvas](int index) {
        if (canvas == m_canvas)
            syncCurrentPageTab(index);
    });
    connect(canvas, &Canvas::zoomChanged, this, [this, canvas](double zoom) {
        if (canvas == m_canvas)
            syncZoomUi(zoom);
    });
    connect(canvas, &Canvas::notification, this, [this, canvas](const QString &message) {
        if (canvas == m_canvas)
            showTodo(message);
    });
    connect(canvas, &Canvas::itemCountChanged, this, [this, canvas](int count) {
        if (canvas == m_canvas && m_statShapes)
            m_statShapes->setText(QStringLiteral("图形数: %1").arg(count));
    });
    connect(canvas, &Canvas::modifiedChanged, this, [this, canvas](bool) {
        updateTabLabel(canvas);
        if (canvas == m_canvas)
            updateWindowTitle();
    });
    connect(canvas, &Canvas::filePathChanged, this, [this, canvas](const QString &) {
        updateTabLabel(canvas);
        if (canvas == m_canvas)
            updateWindowTitle();
    });
    connect(canvas, &Canvas::undoAvailable, this, [this, canvas](bool available) {
        if (canvas == m_canvas && m_undoButton)
            m_undoButton->setEnabled(available);
    });
    connect(canvas, &Canvas::redoAvailable, this, [this, canvas](bool available) {
        if (canvas == m_canvas && m_redoButton)
            m_redoButton->setEnabled(available);
    });
    connect(canvas, &Canvas::textCountChanged, this, [this, canvas](int count) {
        if (canvas == m_canvas && m_statChars)
            m_statChars->setText(QStringLiteral("字数: %1").arg(count));
    });
    connect(canvas, &Canvas::selectionChanged, this, [this, canvas](int count) {
        if (canvas != m_canvas)
            return;
        updatePropertyControlStates(count);
        syncTextUi();
        if (count > 0)
            showTodo(QStringLiteral("已选中 %1 个图元").arg(count));
    });
}

Canvas *MainWindow::createDocumentTab(bool activate)
{
    if (!m_canvasStack || !m_docTabs)
        return nullptr;
    auto *canvas = new Canvas(m_canvasStack);
    m_canvasStack->addWidget(canvas);
    attachCanvas(canvas);

    TabEntry entry;
    entry.type = TabEntry::Type::Document;
    entry.canvas = canvas;
    entry.page = canvas;
    const int index = m_tabEntries.size();
    m_tabEntries.append(entry);
    {
        const QSignalBlocker blocker(m_docTabs);
        m_docTabs->addTab(QStringLiteral("未命名"));
    }
    updateTabLabel(canvas);
    if (activate)
        activateTab(index);
    return canvas;
}

void MainWindow::syncActiveTabUi()
{
    if (!m_canvas) {
        if (m_statChars)
            m_statChars->setText(QStringLiteral("字数: 0"));
        if (m_statShapes)
            m_statShapes->setText(QStringLiteral("图形数: 0"));
        if (m_undoButton)
            m_undoButton->setEnabled(false);
        if (m_redoButton)
            m_redoButton->setEnabled(false);
        refreshPageTabs();
        if (m_zoomSlider && m_zoomLabel) {
            const QSignalBlocker blocker(m_zoomSlider);
            m_zoomSlider->setValue(100);
            m_zoomLabel->setText(QStringLiteral("100%"));
        }
        updatePropertyControlStates(0);
        return;
    }
    if (m_statChars)
        m_statChars->setText(QStringLiteral("字数: %1").arg(m_canvas->textCharCount()));
    if (m_statShapes)
        m_statShapes->setText(QStringLiteral("图形数: %1").arg(m_canvas->itemCount()));
    if (m_undoButton)
        m_undoButton->setEnabled(m_canvas->canUndo());
    if (m_redoButton)
        m_redoButton->setEnabled(m_canvas->canRedo());
    refreshPageTabs();
    syncZoomUi(m_canvas->zoom());
    syncTextUi();
    updatePropertyControlStates(m_canvas->selectionCount());
}

void MainWindow::activateTab(int index)
{
    if (index < 0 || index >= m_tabEntries.size())
        return;
    m_activeTab = index;
    const TabEntry entry = m_tabEntries.at(index);
    if (m_docTabs) {
        const QSignalBlocker blocker(m_docTabs);
        m_docTabs->setCurrentIndex(index);
    }
    const bool isHome = entry.type == TabEntry::Type::Home;
    m_canvas = isHome ? nullptr : entry.canvas;
    if (m_canvasStack && entry.page)
        m_canvasStack->setCurrentWidget(entry.page);
    if (m_propertyPanel)
        m_propertyPanel->setCanvas(m_canvas);

    if (isHome) {
        if (m_propertyDrawer && !m_propertyDrawer->isHidden())
            setPropertyDrawerOpen(false, false);
        if (m_homePage)
            m_homePage->refresh();
    }
    if (auto *board = qobject_cast<CanvasBoard *>(m_canvasColumn)) {
        board->setChromeVisible(!isHome);
        if (!isHome)
            positionFloatingTools();
    }

    if (m_topArea)
        m_topArea->setVisible(!isHome);
    if (m_ribbonHolder) {
        m_ribbonHolder->setEnabled(!isHome);
        if (isHome)
            m_ribbonHolder->hide();
        else
            setRibbonVisible(QSettings().value(QStringLiteral("ribbonVisible"), true).toBool(),
                             false);
    }
    if (m_sidebar) {
        m_sidebar->setVisible(!isHome);
        m_sidebar->setEnabled(!isHome);
    }
    if (m_floatingTools)
        m_floatingTools->setVisible(!isHome);
    if (m_propertyButton)
        m_propertyButton->setEnabled(!isHome);
    if (m_statusPageTabs)
        m_statusPageTabs->setVisible(!isHome);
    if (m_statusZoomBox)
        m_statusZoomBox->setVisible(!isHome);
    if (m_statChars)
        m_statChars->setVisible(!isHome);
    if (m_statShapes)
        m_statShapes->setVisible(!isHome);
    if (statusBar())
        statusBar()->setVisible(!isHome);
    if (m_contentGrid) {
        m_contentGrid->setContentsMargins(isHome ? 0 : 12, 0, isHome ? 0 : 12, 0);
    }

    updateWindowTitle();
    syncActiveTabUi();
    if (m_canvas)
        m_canvas->setFocus();
    else if (m_homePage)
        m_homePage->setFocus();
}

void MainWindow::showHomeTab()
{
    for (int i = 0; i < m_tabEntries.size(); ++i) {
        if (m_tabEntries.at(i).type == TabEntry::Type::Home) {
            activateTab(i);
            return;
        }
    }
    if (!m_homePage && m_canvasStack) {
        m_homePage = new HomePage(m_canvasStack);
        m_canvasStack->addWidget(m_homePage);
        connect(m_homePage, &HomePage::newBlankRequested, this,
                &MainWindow::applyNewBlankPreset);
        connect(m_homePage, &HomePage::openRequested, this, &MainWindow::openDocument);
        connect(m_homePage, &HomePage::recentRequested, this, [this](const QString &path) {
            openFile(path);
        });
        connect(m_homePage, &HomePage::templateRequested, this, [this](int index) {
            applyBuiltinTemplate(index);
        });
        connect(m_homePage, &HomePage::customTemplateRequested, this,
                [this](const QString &path) { loadTemplateFileInNewTab(path); });
    }
    TabEntry entry;
    entry.type = TabEntry::Type::Home;
    entry.page = m_homePage;
    m_tabEntries.prepend(entry);
    if (m_docTabs) {
        m_docTabs->insertTab(0, QStringLiteral("首页"));
        m_docTabs->setTabClosable(0, false);
        m_docTabs->setTabIcon(0, QIcon(svgicons::pixmap(QStringLiteral("home"), 14,
                                                        QColor(0x4E, 0x59, 0x69))));
    }
    if (m_homePage)
        m_homePage->refresh();
    activateTab(0);
}

bool MainWindow::maybeSaveCanvas(Canvas *canvas)
{
    if (!canvas || !canvas->isModified())
        return true;
    const QString path = canvas->filePath();
    const QString name = path.isEmpty() ? QStringLiteral("未命名") : QFileInfo(path).fileName();
    const auto choice = Dialog::askSave(
        this, QStringLiteral("未保存的修改"),
        QStringLiteral("文档「%1」有未保存的修改，是否保存？").arg(name));
    if (choice == Dialog::SaveChoice::Cancel)
        return false;
    if (choice == Dialog::SaveChoice::Discard)
        return true;
    const int index = indexOfCanvas(canvas);
    if (index >= 0 && index != m_activeTab)
        activateTab(index);
    return saveDocument();
}

void MainWindow::closeTabAt(int index)
{
    if (index < 0 || index >= m_tabEntries.size())
        return;
    const TabEntry entry = m_tabEntries.at(index);
    if (entry.type == TabEntry::Type::Document) {
        // 关闭前确认（保存时可能激活该标签，索引不变）
        if (!maybeSaveCanvas(entry.canvas))
            return;
    }
    {
        const QSignalBlocker blocker(m_docTabs);
        m_tabEntries.removeAt(index);
        if (m_docTabs)
            m_docTabs->removeTab(index);
    }
    if (entry.type == TabEntry::Type::Document && entry.canvas) {
        if (entry.canvas == m_canvas) {
            if (m_propertyPanel)
                m_propertyPanel->setCanvas(nullptr);
            m_canvas = nullptr;
        }
        if (m_canvasStack)
            m_canvasStack->removeWidget(entry.canvas);
        entry.canvas->deleteLater();
    }
    if (m_tabEntries.isEmpty()) {
        m_activeTab = -1;
        showHomeTab();
        return;
    }
    if (m_activeTab > index) {
        --m_activeTab;
    } else if (m_activeTab == index || m_activeTab < 0) {
        const int newIndex = std::min(index, int(m_tabEntries.size()) - 1);
        m_activeTab = -1;
        activateTab(newIndex);
        return;
    }
    if (m_docTabs) {
        const QSignalBlocker blocker(m_docTabs);
        m_docTabs->setCurrentIndex(m_activeTab);
    }
    updateWindowTitle();
}

void MainWindow::closeOtherTabs(int index)
{
    if (index < 0 || index >= m_tabEntries.size())
        return;
    QWidget *keepPage = m_tabEntries.at(index).page;
    for (int i = m_tabEntries.size() - 1; i >= 0; --i) {
        if (m_tabEntries.at(i).page == keepPage)
            continue;
        const int before = m_tabEntries.size();
        closeTabAt(i);
        if (m_tabEntries.size() == before)
            break;
    }
}

void MainWindow::closeTabsToRight(int index)
{
    for (int i = m_tabEntries.size() - 1; i > index; --i) {
        const int before = m_tabEntries.size();
        closeTabAt(i);
        if (m_tabEntries.size() == before)
            break;
    }
}

void MainWindow::closeSavedTabs()
{
    for (int i = m_tabEntries.size() - 1; i >= 0; --i) {
        const TabEntry &entry = m_tabEntries.at(i);
        if (entry.type == TabEntry::Type::Document && entry.canvas
            && !entry.canvas->isModified()) {
            closeTabAt(i);
        }
    }
}

void MainWindow::showTabContextMenu(int index, const QPoint &globalPos)
{
    ContextMenu menu(this);
    QAction *close = menu.addAction(QStringLiteral("关闭"));
    close->setEnabled(index >= 0);
    QAction *closeOthers = menu.addAction(QStringLiteral("关闭其他"));
    closeOthers->setEnabled(index >= 0 && m_tabEntries.size() > 1);
    QAction *closeRight = menu.addAction(QStringLiteral("关闭右侧"));
    closeRight->setEnabled(index >= 0 && index < m_tabEntries.size() - 1);
    QAction *closeSaved = menu.addAction(QStringLiteral("关闭已保存"));
    menu.addSeparator();
    QAction *newTab = menu.addAction(QStringLiteral("新建标签"));
    QAction *home = menu.addAction(QStringLiteral("首页"));

    QAction *chosen = menu.exec(globalPos);
    if (!chosen)
        return;
    if (chosen == close && index >= 0)
        closeTabAt(index);
    else if (chosen == closeOthers)
        closeOtherTabs(index);
    else if (chosen == closeRight)
        closeTabsToRight(index);
    else if (chosen == closeSaved)
        closeSavedTabs();
    else if (chosen == newTab)
        newDocument();
    else if (chosen == home)
        showHomeTab();
}

void MainWindow::applyNewBlankPreset(const QString &preset)
{
    Canvas *canvas = createDocumentTab(true);
    if (!canvas)
        return;
    QSizeF size(1123, 794);
    if (preset == QStringLiteral("A4-portrait"))
        size = QSizeF(794, 1123);
    else if (preset == QStringLiteral("A3-landscape"))
        size = QSizeF(1587, 1123);
    canvas->resetPageSize(size);
    canvas->fitToWindow();
    updateTabLabel(canvas);
}

bool MainWindow::loadTemplateFileInNewTab(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        Dialog::warning(this, QStringLiteral("打开失败"), QStringLiteral("无法读取模板文件"));
        return false;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    Canvas *canvas = createDocumentTab(false);
    if (!canvas)
        return false;
    QString error;
    if (!doc.isObject() || !canvas->loadPageJson(doc.object(), &error)) {
        Dialog::warning(this, QStringLiteral("打开失败"),
                        error.isEmpty() ? QStringLiteral("模板文件损坏") : error);
        const int idx = indexOfCanvas(canvas);
        if (idx >= 0)
            closeTabAt(idx);
        return false;
    }
    canvas->clearFilePath();
    updateTabLabel(canvas);
    const int idx = indexOfCanvas(canvas);
    if (idx >= 0)
        activateTab(idx);
    showTodo(QStringLiteral("已应用模板"));
    return true;
}

IconButton *MainWindow::iconButton(const QString &iconName, const QString &tooltip,
                                   bool withText, const QString &text)
{
    auto *button = new IconButton;
    button->setIconName(iconName, 16);
    button->setToolTip(tooltip);
    if (withText)
        button->setLabel(text);
    return button;
}

IconButton *MainWindow::labelButton(const QString &text, const QString &tooltip, bool checkable)
{
    auto *button = new IconButton;
    button->setLabel(text);
    button->setToolTip(tooltip);
    button->setCheckable(checkable);
    return button;
}

QComboBox *MainWindow::makeCombo(int width)
{
    auto *combo = new QComboBox;
    combo->setObjectName(QStringLiteral("RibbonCombo"));
    combo->setFixedHeight(28);
    combo->setFixedWidth(width);
    combo->setCursor(Qt::PointingHandCursor);
    return combo;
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

void MainWindow::choosePageBackground()
{
    bool transparent = false;
    const QColor c = ColorPickerDialog::getColor(
        this, QStringLiteral("页面背景颜色"), m_canvas->pageBackground(), true, &transparent);
    if (transparent)
        m_canvas->setPageBackground(QColor(0, 0, 0, 0));
    else if (c.isValid())
        m_canvas->setPageBackground(c);
}

void MainWindow::applyPagePreset(const QSizeF &size)
{
    m_canvas->setPageSize(size);
    m_canvas->fitToWindow();
    showTodo(QStringLiteral("页面大小：%1 × %2 px")
                 .arg(int(size.width()))
                 .arg(int(size.height())));
}

void MainWindow::promptCustomPageSize()
{
    if (!m_canvas)
        return;
    const QSizeF current = m_canvas->pageSize();
    Dialog dialog(this);
    dialog.setTitle(QStringLiteral("自定义页面大小"));
    dialog.setMinimumWidth(360);
    auto *form = new QFormLayout;
    form->setContentsMargins(0, 0, 0, 0);
    form->setSpacing(10);
    auto *widthSpin = new QDoubleSpinBox(&dialog);
    widthSpin->setRange(100, 10000);
    widthSpin->setDecimals(0);
    widthSpin->setValue(current.width());
    auto *heightSpin = new QDoubleSpinBox(&dialog);
    heightSpin->setRange(100, 10000);
    heightSpin->setDecimals(0);
    heightSpin->setValue(current.height());
    form->addRow(QStringLiteral("宽（px）"), widthSpin);
    form->addRow(QStringLiteral("高（px）"), heightSpin);
    dialog.contentLayout()->addLayout(form);
    dialog.addButton(QStringLiteral("取消"), Dialog::ButtonRole::Secondary);
    dialog.addButton(QStringLiteral("确定"), Dialog::ButtonRole::Primary);
    if (dialog.exec() != QDialog::Accepted)
        return;
    m_canvas->setPageSize(QSizeF(widthSpin->value(), heightSpin->value()));
    m_canvas->fitToWindow();
    // 同步下拉框：自定义时如果恰好等于预设则切到预设，否则保持自定义
    if (m_pageSizeCombo) {
        const QSignalBlocker blocker(m_pageSizeCombo);
        int presetIndex = 0;
        for (int i = 1; i < m_pageSizeCombo->count(); ++i) {
            if (m_pageSizeCombo->itemData(i).toSizeF() == QSizeF(widthSpin->value(), heightSpin->value())) {
                presetIndex = i;
                break;
            }
        }
        m_pageSizeCombo->setCurrentIndex(presetIndex);
    }
}

void MainWindow::swapPageOrientation()
{
    if (!m_canvas)
        return;
    QSizeF size = m_canvas->pageSize();
    std::swap(size.rwidth(), size.rheight());
    m_canvas->setPageSize(size);
    m_canvas->fitToWindow();
    showTodo(QStringLiteral("已切换为%1").arg(size.width() >= size.height()
                                                 ? QStringLiteral("横向")
                                                 : QStringLiteral("纵向")));
}

void MainWindow::updatePropertyControlStates(int selectionCount)
{
    const bool hasSelection = selectionCount > 0;
    for (QWidget *widget : m_propertyControls) {
        if (widget)
            widget->setEnabled(hasSelection);
    }
    // 连接线专属控件仅在选中连接线时可用；同步路径类型下拉框
    if (m_canvas && m_canvas->selectedConnector() && m_connectorRouteCombo) {
        const int route = std::clamp(m_canvas->selectedConnector()->route, 0, 2);
        if (m_connectorRouteCombo->currentIndex() != route) {
            const QSignalBlocker blocker(m_connectorRouteCombo);
            m_connectorRouteCombo->setCurrentIndex(route);
        }
    }
}

void MainWindow::setRibbonVisible(bool visible, bool persist)
{
    if (m_ribbonHolder)
        m_ribbonHolder->setVisible(visible);
    if (m_toolbarToggleButton && m_toolbarToggleButton->isChecked() != visible) {
        const QSignalBlocker blocker(m_toolbarToggleButton);
        m_toolbarToggleButton->setChecked(visible);
    }
    if (m_topToolbarButton && m_topToolbarButton->isChecked() != visible) {
        const QSignalBlocker blocker(m_topToolbarButton);
        m_topToolbarButton->setChecked(visible);
    }
    if (persist) {
        QSettings settings;
        settings.setValue(QStringLiteral("ribbonVisible"), visible);
    }
    QTimer::singleShot(0, this, &MainWindow::updateRibbonArrows);
}

void MainWindow::addRecentFile(const QString &path)
{
    if (path.isEmpty())
        return;
    QSettings settings;
    QStringList files = settings.value(QStringLiteral("recentFiles")).toStringList();
    files.removeAll(path);
    files.prepend(path);
    while (files.size() > 10)
        files.removeLast();
    settings.setValue(QStringLiteral("recentFiles"), files);
}

void MainWindow::showRecentMenu()
{
    QSettings settings;
    const QStringList files = settings.value(QStringLiteral("recentFiles")).toStringList();
    ContextMenu menu(this);
    if (files.isEmpty()) {
        QAction *empty = menu.addAction(QStringLiteral("暂无最近打开的文件"));
        empty->setEnabled(false);
    }
    for (const QString &path : files) {
        QAction *action = menu.addAction(QFileInfo(path).fileName() + QStringLiteral("  —  ") + path);
        connect(action, &QAction::triggered, this, [this, path] {
            if (!QFile::exists(path)) {
                Dialog::warning(this, QStringLiteral("打开失败"),
                                QStringLiteral("文件不存在：%1").arg(path));
                return;
            }
            openFile(path);
        });
    }
    menu.exec(QCursor::pos());
}

void MainWindow::showTemplateMenu()
{
    ContextMenu menu(this);
    QAction *flow = menu.addAction(QStringLiteral("基本业务流程图"));
    QAction *approval = menu.addAction(QStringLiteral("审批流"));
    QAction *arch = menu.addAction(QStringLiteral("系统架构图"));
    menu.addSeparator();
    QAction *saveTemplate = menu.addAction(QStringLiteral("将当前页保存为模板…"));

    // 用户自定义模板
    const QString customDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                              + QStringLiteral("/templates");
    const QStringList customFiles = QDir(customDir).entryList(
        {QStringLiteral("*.fgpage.json")}, QDir::Files, QDir::Name);
    QHash<QAction *, QString> customActions;
    if (!customFiles.isEmpty()) {
        menu.addSeparator();
        for (const QString &fileName : customFiles) {
            const QString name = fileName.left(fileName.size() - QStringLiteral(".fgpage.json").size());
            QAction *action = menu.addAction(QStringLiteral("模板：") + name);
            customActions.insert(action, customDir + QLatin1Char('/') + fileName);
        }
    }

    QAction *chosen = menu.exec(QCursor::pos());
    if (chosen == flow)
        applyBuiltinTemplate(0);
    else if (chosen == approval)
        applyBuiltinTemplate(1);
    else if (chosen == arch)
        applyBuiltinTemplate(2);
    else if (customActions.contains(chosen)) {
        loadTemplateFileInNewTab(customActions.value(chosen));
    } else if (chosen == saveTemplate) {
        if (!m_canvas)
            return;
        bool nameOk = false;
        const QString name = Dialog::inputText(this, QStringLiteral("保存为模板"),
                                               QStringLiteral("模板名称："),
                                               QStringLiteral("我的模板"), &nameOk);
        if (!nameOk || name.trimmed().isEmpty())
            return;
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                            + QStringLiteral("/templates");
        QDir().mkpath(dir);
        const QString path = dir + QLatin1Char('/') + name.trimmed() + QStringLiteral(".fgpage.json");
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly)) {
            Dialog::warning(this, QStringLiteral("保存失败"), QStringLiteral("无法写入模板文件"));
            return;
        }
        file.write(QJsonDocument(DocumentIO::pageToJson(m_canvas->page())).toJson());
        file.close();
        showTodo(QStringLiteral("已保存模板「%1」").arg(name.trimmed()));
    }
}

void MainWindow::applyBuiltinTemplate(int index)
{
    if (!createDocumentTab(true))
        return;
    auto add = [this](shapes::Kind kind, const QRectF &rect, const QString &text) {
        ShapeItem *item = m_canvas->addShape(kind, rect, false);
        if (!text.isEmpty())
            item->setText(text);
        return item;
    };
    if (index == 0) {
        ShapeItem *start = add(shapes::Kind::RoundRect, QRectF(360, 100, 220, 70),
                               QStringLiteral("开始"));
        ShapeItem *step1 = add(shapes::Kind::Rect, QRectF(360, 240, 220, 80),
                               QStringLiteral("业务处理"));
        ShapeItem *decision = add(shapes::Kind::Diamond, QRectF(360, 390, 220, 130),
                                  QStringLiteral("是否通过？"));
        ShapeItem *step2 = add(shapes::Kind::Rect, QRectF(360, 590, 220, 80),
                               QStringLiteral("归档输出"));
        ShapeItem *end = add(shapes::Kind::RoundRect, QRectF(360, 740, 220, 70),
                             QStringLiteral("结束"));
        m_canvas->addConnectorBetween(start, 2, step1, 0, false);
        m_canvas->addConnectorBetween(step1, 2, decision, 0, false);
        m_canvas->addConnectorBetween(decision, 2, step2, 0, false);
        m_canvas->addConnectorBetween(step2, 2, end, 0, false);
    } else if (index == 1) {
        ShapeItem *start = add(shapes::Kind::RoundRect, QRectF(360, 100, 220, 70),
                               QStringLiteral("发起申请"));
        ShapeItem *review = add(shapes::Kind::Rect, QRectF(360, 240, 220, 80),
                                QStringLiteral("主管审批"));
        ShapeItem *decision = add(shapes::Kind::Diamond, QRectF(360, 390, 220, 130),
                                  QStringLiteral("审批通过？"));
        ShapeItem *reject = add(shapes::Kind::Rect, QRectF(660, 415, 200, 80),
                                QStringLiteral("退回修改"));
        ShapeItem *finish = add(shapes::Kind::RoundRect, QRectF(360, 620, 220, 70),
                                QStringLiteral("备案完成"));
        m_canvas->addConnectorBetween(start, 2, review, 0, false);
        m_canvas->addConnectorBetween(review, 2, decision, 0, false);
        Connector *yes = m_canvas->addConnectorBetween(decision, 2, finish, 0, false);
        yes->label = QStringLiteral("通过");
        Connector *no = m_canvas->addConnectorBetween(decision, 1, reject, 3, false);
        no->label = QStringLiteral("驳回");
        no->route = int(RouteStyle::Orthogonal);
        Connector *back = m_canvas->addConnectorBetween(reject, 0, review, 1, false);
        back->route = int(RouteStyle::Orthogonal);
    } else {
        ShapeItem *client = add(shapes::Kind::Rect, QRectF(120, 300, 180, 90),
                                QStringLiteral("客户端"));
        ShapeItem *gateway = add(shapes::Kind::Rect, QRectF(400, 300, 180, 90),
                                 QStringLiteral("API 网关"));
        ShapeItem *svc1 = add(shapes::Kind::Rect, QRectF(700, 200, 200, 90),
                              QStringLiteral("业务服务"));
        ShapeItem *svc2 = add(shapes::Kind::Rect, QRectF(700, 400, 200, 90),
                              QStringLiteral("用户服务"));
        ShapeItem *db = add(shapes::Kind::Cylinder, QRectF(760, 620, 160, 110),
                            QStringLiteral("数据库"));
        m_canvas->addConnectorBetween(client, 1, gateway, 3, false);
        Connector *c1 = m_canvas->addConnectorBetween(gateway, 1, svc1, 3, false);
        c1->route = int(RouteStyle::Orthogonal);
        Connector *c2 = m_canvas->addConnectorBetween(gateway, 1, svc2, 3, false);
        c2->route = int(RouteStyle::Orthogonal);
        Connector *c3 = m_canvas->addConnectorBetween(svc2, 2, db, 0, false);
        c3->route = int(RouteStyle::Curve);
    }
    m_canvas->refreshCounts();
    m_canvas->setModified(true);
    m_canvas->fitToWindow();
    updateTabLabel(m_canvas);
    updateWindowTitle();
}

void MainWindow::doAutosave()
{
    if (!m_canvas || !m_canvas->isModified() || m_autosavePath.isEmpty())
        return;
    const QString dir = QFileInfo(m_autosavePath).absolutePath();
    QDir().mkpath(dir);
    QString error;
    DocumentIO::save(m_canvas->document(), m_autosavePath, &error);
}

void MainWindow::clearAutosave()
{
    if (!m_autosavePath.isEmpty())
        QFile::remove(m_autosavePath);
}

void MainWindow::checkAutosaveRecovery()
{
    if (m_autosavePath.isEmpty() || !QFile::exists(m_autosavePath))
        return;
    const bool restore = Dialog::confirm(
        this, QStringLiteral("恢复未保存的文档"),
        QStringLiteral("检测到上次异常退出时自动保存的文档，是否恢复？"),
        QStringLiteral("恢复"), QStringLiteral("不恢复"));
    if (!restore) {
        clearAutosave();
        return;
    }
    Canvas *canvas = createDocumentTab(true);
    QString error;
    if (canvas && canvas->loadFromFile(m_autosavePath, &error)) {
        canvas->clearFilePath();
        canvas->setModified(true);
        updateTabLabel(canvas);
        updateWindowTitle();
        showTodo(QStringLiteral("已恢复自动保存的文档"));
    }
    clearAutosave();
}

void MainWindow::setGridVisible(bool on)
{
    if (m_canvas)
        m_canvas->setGridVisible(on);
    if (m_ribbonGridButton && m_ribbonGridButton->isChecked() != on) {
        const QSignalBlocker blocker(m_ribbonGridButton);
        m_ribbonGridButton->setChecked(on);
    }
    if (m_railGridButton && m_railGridButton->isChecked() != on) {
        const QSignalBlocker blocker(m_railGridButton);
        m_railGridButton->setChecked(on);
    }
}

void MainWindow::togglePropertyDock()
{
    const bool show = m_propertyButton && m_propertyButton->isChecked();
    setPropertyDrawerOpen(show, true);
}

void MainWindow::syncZoomUi(double zoom)
{
    const int percent = int(std::lround(zoom * 100.0));
    if (m_zoomLabel)
        m_zoomLabel->setText(QStringLiteral("%1%").arg(percent));

    if (m_zoomSlider && m_zoomSlider->value() != percent) {
        const QSignalBlocker blocker(m_zoomSlider);
        m_zoomSlider->setValue(percent);
    }

    if (m_zoomCombo) {
        for (int i = 0; i < m_zoomCombo->count(); ++i) {
            if (m_zoomCombo->itemData(i).toInt() == percent) {
                if (m_zoomCombo->currentIndex() != i) {
                    const QSignalBlocker blocker(m_zoomCombo);
                    m_zoomCombo->setCurrentIndex(i);
                }
                break;
            }
        }
    }
}

void MainWindow::updateWindowTitle()
{
    if (m_activeTab >= 0 && m_activeTab < m_tabEntries.size()
        && m_tabEntries.at(m_activeTab).type == TabEntry::Type::Home) {
        setWindowTitle(QStringLiteral("首页 - 流程图"));
        return;
    }
    const QString path = m_canvas ? m_canvas->filePath() : QString();
    const QString name = path.isEmpty() ? QStringLiteral("未命名") : QFileInfo(path).fileName();
    const QString dirty = (m_canvas && m_canvas->isModified()) ? QStringLiteral(" *") : QString();
    setWindowTitle(QStringLiteral("%1%2 - 流程图").arg(name, dirty));
}

void MainWindow::refreshPageTabs()
{
    if (!m_pageTabs)
        return;
    const QSignalBlocker blocker(m_pageTabs);
    while (m_pageTabs->count() > 0)
        m_pageTabs->removeTab(0);
    if (!m_canvas)
        return;
    const QStringList names = m_canvas->pageNames();
    for (int i = 0; i < names.size(); ++i)
        m_pageTabs->addTab(QStringLiteral("%1. %2").arg(i + 1).arg(names.at(i)));
    m_pageTabs->setCurrentIndex(m_canvas->currentPage());
}

void MainWindow::syncCurrentPageTab(int index)
{
    if (!m_pageTabs || index < 0 || index >= m_pageTabs->count())
        return;
    if (m_pageTabs->currentIndex() == index)
        return;
    const QSignalBlocker blocker(m_pageTabs);
    m_pageTabs->setCurrentIndex(index);
}

void MainWindow::renamePageAt(int index)
{
    if (!m_canvas || index < 0 || index >= m_canvas->pageCount())
        return;
    bool ok = false;
    const QString name = Dialog::inputText(this, QStringLiteral("重命名页面"),
                                           QStringLiteral("页面名称："),
                                           m_canvas->pageName(index), &ok);
    if (ok && !name.trimmed().isEmpty())
        m_canvas->renamePage(index, name);
}

void MainWindow::newDocument()
{
    createDocumentTab(true);
}

void MainWindow::newBlankDocument()
{
    newDocument();
}

void MainWindow::openDocument()
{
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("打开流程图"), QString(),
        QStringLiteral("流程图文件 (*.fg);;SVG 文件 (*.svg);;所有文件 (*)"));
    if (path.isEmpty())
        return;
    loadFileInternal(path);
}

bool MainWindow::openFile(const QString &path)
{
    if (path.isEmpty())
        return false;
    return loadFileInternal(path);
}

bool MainWindow::loadFileInternal(const QString &path)
{
    return openFileInNewTab(path);
}

bool MainWindow::openFileInNewTab(const QString &path)
{
    if (path.isEmpty() || !m_canvasStack || !m_docTabs)
        return false;
    const QString absolute = QFileInfo(path).absoluteFilePath();
    for (int i = 0; i < m_tabEntries.size(); ++i) {
        const TabEntry &entry = m_tabEntries.at(i);
        if (entry.type != TabEntry::Type::Document || !entry.canvas
            || entry.canvas->filePath().isEmpty()) {
            continue;
        }
        if (QFileInfo(entry.canvas->filePath()).absoluteFilePath().compare(
                absolute, Qt::CaseInsensitive) == 0) {
            activateTab(i);
            return true;
        }
    }

    const bool svg = path.endsWith(QStringLiteral(".svg"), Qt::CaseInsensitive);
    Canvas *canvas = createDocumentTab(false);
    if (!canvas)
        return false;
    QString error;
    const bool ok = svg ? canvas->loadFromSvg(path, &error) : canvas->loadFromFile(path, &error);
    if (!ok) {
        Dialog::error(this, QStringLiteral("打开失败"), error);
        const int idx = indexOfCanvas(canvas);
        if (idx >= 0)
            closeTabAt(idx);
        return false;
    }
    if (!svg)
        addRecentFile(path);
    updateTabLabel(canvas);
    const int idx = indexOfCanvas(canvas);
    if (idx >= 0)
        activateTab(idx);
    return true;
}

bool MainWindow::saveDocument()
{
    if (!m_canvas)
        return false;
    if (m_canvas->filePath().isEmpty())
        return saveDocumentAs();

    QString error;
    if (!m_canvas->saveToFile(m_canvas->filePath(), &error)) {
        Dialog::error(this, QStringLiteral("保存失败"), error);
        return false;
    }
    updateTabLabel(m_canvas);
    updateWindowTitle();
    return true;
}

bool MainWindow::saveDocumentAs()
{
    if (!m_canvas)
        return false;

    QString path = m_canvas->filePath();
    if (path.isEmpty())
        path = QStringLiteral("未命名.fg");

    path = QFileDialog::getSaveFileName(this, QStringLiteral("保存流程图"), path,
                                        QStringLiteral("流程图文件 (*.fg)"));
    if (path.isEmpty())
        return false;

    QString error;
    if (!m_canvas->saveToFile(path, &error)) {
        Dialog::error(this, QStringLiteral("保存失败"), error);
        return false;
    }
    addRecentFile(path);
    clearAutosave();
    updateTabLabel(m_canvas);
    updateWindowTitle();
    return true;
}

QString MainWindow::suggestedExportPath(const QString &extension) const
{
    const QString path = m_canvas ? m_canvas->filePath() : QString();
    if (path.isEmpty())
        return QStringLiteral("未命名.%1").arg(extension);
    const QFileInfo info(path);
    return info.absolutePath() + QStringLiteral("/") + info.completeBaseName()
           + QStringLiteral(".") + extension;
}

void MainWindow::exportPng()
{
    if (!m_canvas)
        return;

    Dialog dialog(this);
    dialog.setTitle(QStringLiteral("导出 PNG"));
    dialog.setMinimumWidth(380);
    auto *form = new QFormLayout;
    form->setContentsMargins(0, 0, 0, 0);
    form->setSpacing(10);

    auto *scaleCombo = new QComboBox(&dialog);
    scaleCombo->addItem(QStringLiteral("1x"), 1);
    scaleCombo->addItem(QStringLiteral("2x"), 2);
    scaleCombo->addItem(QStringLiteral("3x"), 3);
    scaleCombo->setCurrentIndex(1);

    auto *scopeCombo = new QComboBox(&dialog);
    scopeCombo->addItem(QStringLiteral("当前页面"), 0);
    scopeCombo->addItem(QStringLiteral("全部页面（每页一个文件）"), 1);
    scopeCombo->addItem(QStringLiteral("全部页面合并为长图"), 2);
    if (m_canvas->pageCount() <= 1)
        scopeCombo->setEnabled(false);

    auto *backgroundCheck = new QCheckBox(QStringLiteral("包含背景色"), &dialog);
    backgroundCheck->setChecked(true);

    form->addRow(QStringLiteral("倍率"), scaleCombo);
    form->addRow(QStringLiteral("范围"), scopeCombo);
    form->addRow(backgroundCheck);
    dialog.contentLayout()->addLayout(form);
    dialog.addButton(QStringLiteral("取消"), Dialog::ButtonRole::Secondary);
    dialog.addButton(QStringLiteral("确定"), Dialog::ButtonRole::Primary);
    if (dialog.exec() != QDialog::Accepted)
        return;

    const int scope = scopeCombo->currentData().toInt();
    const int scale = scaleCombo->currentData().toInt();
    const bool withBackground = backgroundCheck->isChecked();

    QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出 PNG"), suggestedExportPath(QStringLiteral("png")),
        QStringLiteral("PNG 图片 (*.png)"));
    if (path.isEmpty())
        return;
    if (!path.endsWith(QStringLiteral(".png"), Qt::CaseInsensitive))
        path += QStringLiteral(".png");

    QString error;
    const Document &doc = m_canvas->document();
    if (scope == 0) {
        if (!ImageExporter::exportPng(m_canvas->page(), path, scale, withBackground, &error)) {
            Dialog::error(this, QStringLiteral("导出失败"), error);
            return;
        }
        showTodo(QStringLiteral("已导出 %1").arg(QFileInfo(path).fileName()));
    } else if (scope == 1) {
        const QFileInfo info(path);
        int okCount = 0;
        for (int i = 0; i < doc.pageCount(); ++i) {
            const Page *p = doc.page(i);
            if (!p)
                continue;
            const QString pagePath = info.absolutePath() + QLatin1Char('/')
                                     + info.completeBaseName()
                                     + QStringLiteral("_第%1页.png").arg(i + 1);
            if (!ImageExporter::exportPng(*p, pagePath, scale, withBackground, &error)) {
                Dialog::error(this, QStringLiteral("导出失败"), error);
                return;
            }
            ++okCount;
        }
        showTodo(QStringLiteral("已导出 %1 个页面 PNG").arg(okCount));
    } else {
        if (!ImageExporter::exportPngLong(doc, path, scale, withBackground, &error)) {
            Dialog::error(this, QStringLiteral("导出失败"), error);
            return;
        }
        showTodo(QStringLiteral("已导出长图 %1").arg(QFileInfo(path).fileName()));
    }
}

void MainWindow::exportPdf()
{
    if (!m_canvas)
        return;

    bool allPages = true;
    if (m_canvas->pageCount() > 1) {
        Dialog dialog(this);
        dialog.setTitle(QStringLiteral("导出 PDF"));
        dialog.setMinimumWidth(380);
        auto *form = new QFormLayout;
        form->setContentsMargins(0, 0, 0, 0);
        form->setSpacing(10);
        auto *scopeCombo = new QComboBox(&dialog);
        scopeCombo->addItem(QStringLiteral("全部页面（每页对应 PDF 一页）"), -1);
        scopeCombo->addItem(QStringLiteral("仅当前页面"), m_canvas->currentPage());
        form->addRow(QStringLiteral("范围"), scopeCombo);
        dialog.contentLayout()->addLayout(form);
        dialog.addButton(QStringLiteral("取消"), Dialog::ButtonRole::Secondary);
        dialog.addButton(QStringLiteral("确定"), Dialog::ButtonRole::Primary);
        if (dialog.exec() != QDialog::Accepted)
            return;
        const int pageIndex = scopeCombo->currentData().toInt();
        allPages = pageIndex < 0;
        if (!allPages) {
            const QString path = QFileDialog::getSaveFileName(
                this, QStringLiteral("导出 PDF"), suggestedExportPath(QStringLiteral("pdf")),
                QStringLiteral("PDF 文件 (*.pdf)"));
            if (path.isEmpty())
                return;
            QString error;
            if (!PdfExporter::exportPdf(m_canvas->document(), path, &error,
                                        m_canvas->currentPage())) {
                Dialog::error(this, QStringLiteral("导出失败"), error);
                return;
            }
            showTodo(QStringLiteral("已导出 %1").arg(QFileInfo(path).fileName()));
            return;
        }
    }

    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出 PDF"), suggestedExportPath(QStringLiteral("pdf")),
        QStringLiteral("PDF 文件 (*.pdf)"));
    if (path.isEmpty())
        return;

    QString error;
    if (!PdfExporter::exportPdf(m_canvas->document(), path, &error)) {
        Dialog::error(this, QStringLiteral("导出失败"), error);
        return;
    }
    showTodo(QStringLiteral("已导出 %1").arg(QFileInfo(path).fileName()));
}

void MainWindow::copyAsImage()
{
    if (!m_canvas)
        return;
    const QImage image = ImageExporter::renderPage(m_canvas->page(), 2, true);
    if (image.isNull()) {
        Dialog::warning(this, QStringLiteral("复制失败"), QStringLiteral("无法生成图片"));
        return;
    }
    QApplication::clipboard()->setImage(image);
    showTodo(QStringLiteral("已复制当前页面为图片"));
}

void MainWindow::exportSvg()
{
    if (!m_canvas)
        return;

    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出 SVG"), suggestedExportPath(QStringLiteral("svg")),
        QStringLiteral("SVG 矢量图 (*.svg)"));
    if (path.isEmpty())
        return;

    QString error;
    if (!SvgExporter::exportSvg(m_canvas->page(), path, &error)) {
        Dialog::error(this, QStringLiteral("导出失败"), error);
        return;
    }
    showTodo(QStringLiteral("已导出 %1").arg(QFileInfo(path).fileName()));
}

bool MainWindow::maybeSave()
{
    return maybeSaveCanvas(m_canvas);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
#ifdef Q_OS_WIN
    // 关闭按钮默认隐藏到系统托盘（可由托盘菜单关闭该行为）
    if (!m_quitRequested && m_trayIcon && m_trayIcon->isVisible()
        && QSettings().value(QStringLiteral("closeToTray"), true).toBool()) {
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
    QSettings settings;
    settings.setValue(QStringLiteral("windowGeometry"), saveGeometry());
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
    m_trayIcon->setToolTip(QStringLiteral("FlowGraph 流程图"));

    auto *menu = new ContextMenu(this);
    QAction *showAction = menu->addAction(QStringLiteral("显示主窗口"));
    QAction *hideAction = menu->addAction(QStringLiteral("隐藏到托盘"));
    menu->addSeparator();
    QAction *newAction = menu->addAction(QStringLiteral("新建文档"));
    QAction *homeAction = menu->addAction(QStringLiteral("首页"));
    menu->addSeparator();
    m_closeToTrayAction = menu->addAction(QStringLiteral("关闭按钮最小化到托盘"));
    m_closeToTrayAction->setCheckable(true);
    m_closeToTrayAction->setChecked(
        QSettings().value(QStringLiteral("closeToTray"), true).toBool());
    menu->addSeparator();
    QAction *quitAction = menu->addAction(QStringLiteral("退出 FlowGraph"));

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
        QSettings().setValue(QStringLiteral("closeToTray"), checked);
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
        m_trayIcon->showMessage(QStringLiteral("FlowGraph 流程图"),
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

void MainWindow::syncTextUi()
{
    ShapeItem *shape = m_canvas ? m_canvas->singleSelectedShape() : nullptr;
    if (!shape)
        return;

    const ShapeStyle &style = shape->style;

    if (m_fontCombo) {
        const int idx = m_fontCombo->findText(style.textFont.family());
        if (idx >= 0) {
            const QSignalBlocker blocker(m_fontCombo);
            m_fontCombo->setCurrentIndex(idx);
        }
    }
    if (m_sizeCombo) {
        const int px = style.textFont.pixelSize() > 0 ? style.textFont.pixelSize()
                                                      : style.textSize;
        const int idx = m_sizeCombo->findText(QStringLiteral("%1px").arg(px));
        if (idx >= 0) {
            const QSignalBlocker blocker(m_sizeCombo);
            m_sizeCombo->setCurrentIndex(idx);
        }
    }
    if (m_boldButton) {
        const QSignalBlocker blocker(m_boldButton);
        m_boldButton->setChecked(style.textFont.bold());
    }
    if (m_italicButton) {
        const QSignalBlocker blocker(m_italicButton);
        m_italicButton->setChecked(style.textFont.italic());
    }
    if (m_underlineButton) {
        const QSignalBlocker blocker(m_underlineButton);
        m_underlineButton->setChecked(style.textFont.underline());
    }
    if (m_alignCombo) {
        const int align = style.textAlign & Qt::AlignHorizontal_Mask;
        int idx = 1;
        if (align == Qt::AlignLeft)
            idx = 0;
        else if (align == Qt::AlignRight)
            idx = 2;
        const QSignalBlocker blocker(m_alignCombo);
        m_alignCombo->setCurrentIndex(idx);
    }
}

void MainWindow::showEvent(QShowEvent *event)
{
    FramelessWindow::showEvent(event);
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
