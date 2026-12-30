#include "MainWindow.h"
#ifdef Q_OS_MACOS
#include "ui/component/window/MacWindowObserver.h"
#endif

#include "HomePage.h"
#include "ui/component/ai/AiAssistantPanel.h"
#include "LoginPage.h"
#include "ui/component/container/CanvasBoard.h"
#include "ui/component/container/Card.h"
#include "ui/component/popup/ColorPickerDialog.h"
#include "ui/component/popup/ContextMenu.h"
#include "ui/component/popup/Dialog.h"
#include "ui/component/tab/DocumentTabBar.h"
#include "ui/component/button/DropdownButton.h"
#include "ui/component/button/IconButton.h"
#include "ui/component/icon/IconFactory.h"
#include "ui/component/tab/NavTabBar.h"
#include "ui/component/container/RibbonPanel.h"
#include "ui/component/widget/SearchBox.h"
#include "ui/component/widget/ShapePalette.h"
#include "ui/component/icon/SvgIcon.h"
#include "ui/component/editor/Canvas.h"
#include "ui/component/editor/PropertyPanel.h"
#include "core/Document.h"
#include "core/Page.h"
#include "core/Flowchart.h"
#include "core/AiActions.h"
#include "core/ShapeItem.h"
#include "io/DocumentIO.h"
#include "io/ImageExporter.h"
#include "io/GifExporter.h"
#include "io/PdfExporter.h"
#include "io/SvgExporter.h"

#include <QApplication>
#include <QButtonGroup>
#include <QClipboard>
#include <QCloseEvent>
#include <QCursor>
#include <QCheckBox>
#include <QColorDialog>
#include <QDesktopServices>
#include <QDialog>
#include <QProcess>
#include <QUrl>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QJsonDocument>
#include <QFileInfo>
#include <QComboBox>
#include <QKeyEvent>
#include <QPainter>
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
#include <QHideEvent>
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
#include <functional>

namespace {

constexpr int kPropertyCardWidth = 240;
constexpr int kAiCardWidth = 320;
constexpr int kSidebarDefaultWidth = 300;
constexpr int kSidebarMinWidth = 176;
constexpr int kSidebarMaxWidth = 480;
constexpr int kSidebarRailWidth = 44;
constexpr int kSidebarCollapseThreshold = 120;

const char *kStyleSheet = R"(
QWidget#Root { background: #EEEEEE; }
QWidget#TopArea { background: #EEEEEE; }
QWidget#ContentArea { background: #EEEEEE; }
QWidget#RibbonHolder { background: transparent; }
QWidget#SidebarBody { background: transparent; }
QWidget#ScrollContent { background: transparent; }
QScrollArea { background: transparent; border: none; }
QScrollArea > QWidget > QWidget { background: transparent; }

QLabel#SectionHeader { color: #1F2329; font-size: 13px; font-weight: 500; }
QLabel#PanelHint { color: #8F959E; font-size: 12px; }
QLabel#Stat { color: #4E5969; font-size: 13px; }
QLabel#ZoomValue { color: #1F2329; font-size: 13px; }

QLineEdit#SearchBox { background: #FFFFFF; border: 1px solid transparent; border-radius: 6px;
                      padding: 2px 4px; }
QLineEdit#SearchBox:hover { background: #FFFFFF; border-color: #E5E6EB; }
QLineEdit#SearchBox:focus { background: #FFFFFF; border-color: #3668D8; }

QComboBox#RibbonCombo { border: 1px solid transparent; border-radius: 6px; padding: 0px 4px 0px 8px;
                        background: transparent; color: #1F2329; font-size: 13px; }
QComboBox#RibbonCombo:hover { background: #F2F3F5; }
QComboBox#RibbonCombo:on { background: #E5E7EB; border: 1px solid #D9DDE3; color: #1F2329; }
QComboBox#RibbonCombo::drop-down { border: none; width: 20px; }
QComboBox#RibbonCombo::down-arrow { image: url(:/icons/ui/chevron-down.svg); width: 10px; height: 10px; }
QComboBox#RibbonCombo QAbstractItemView { border: 1px solid #E5E6EB; border-radius: 6px;
                                          background: #FFFFFF; selection-background-color: #E8EEFB;
                                          selection-color: #3668D8; outline: none;
                                          padding: 4px; }
QComboBox#RibbonCombo QAbstractItemView::item { min-height: 26px; padding: 2px 8px; }

QPushButton#MoreShapes { background: #3668D8; color: #FFFFFF; border: none; border-radius: 8px;
                         padding: 7px 12px; font-size: 13px; }
QPushButton#MoreShapes:hover { background: #2C57BE; }

QTabBar#PageTabs::tab { background: transparent; padding: 2px 10px; margin: 0px;
                        border: none; color: #4E5969; font-size: 13px; }
QTabBar#PageTabs::tab:selected { color: #3668D8; font-weight: 600; }
QTabBar#PageTabs::tab:hover:!selected { color: #1F2329; }
QToolButton#AddPageButton { border: none; background: transparent; color: #4E5969;
                            font-size: 15px; border-radius: 5px; }
QToolButton#AddPageButton:hover { background: #E2E3E5; color: #3668D8; }

QWidget#DocumentTabBar { background: transparent; }
QWidget#MacTabBarRow { background: #E2E5EA; border-bottom: none; }
QTabBar#DocTabs { background: transparent; }
QTabBar#DocTabs::tab { background: transparent; border: none;
                       padding: 6px 10px 0px 10px; margin: 0px;
                       color: #4E5969; font-size: 12px; }
QTabBar#DocTabs::tab:hover:!selected { background: transparent; color: #1F2329; }
QTabBar#DocTabs::tab:selected { background: transparent; color: #1F2329; font-weight: 600; }
QToolButton#DocTabAddButton { border: none; background: transparent; color: #4E5969;
                              font-size: 12px; border-radius: 0px; padding: 0px 20px 0px 8px; }
QToolButton#DocTabAddButton:hover { background: transparent; color: #1F2329; }
QToolButton#DocTabAddButton::menu-indicator { image: url(:/icons/ui/chevron-down.svg);
                                              width: 10px; height: 10px;
                                              subcontrol-origin: padding;
                                              subcontrol-position: center right;
                                              right: 6px; }
QToolButton#DocTabCloseButton { border: none; background: transparent; color: #86909C;
                                font-size: 13px; border-radius: 4px; padding: 0; }
QToolButton#DocTabCloseButton:hover { background: #E2E3E5; color: #1F2329; }

QStatusBar { background: #FFFFFF; border-top: 1px solid #E9EBF0; min-height: 34px; }
QStatusBar::item { border: none; }
QToolButton#ZoomButton { border: none; background: transparent; color: #4E5969;
                         border-radius: 4px; padding: 0 6px; }
QToolButton#ZoomButton:hover { background: #F2F3F5; color: #3668D8; }
QSlider::groove:horizontal { height: 3px; background: #E5E6EB; border-radius: 1px; }
QSlider::sub-page:horizontal { height: 3px; background: #3668D8; border-radius: 1px; }
QSlider::add-page:horizontal { height: 3px; background: #E5E6EB; border-radius: 1px; }
QSlider::handle:horizontal { width: 12px; height: 12px; margin: -5px 0;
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
QAbstractScrollArea#EditorCanvas { background: #E6E6E6; border: none; }
QAbstractScrollArea#EditorCanvas::corner { background: #E6E6E6; }
QAbstractScrollArea#EditorCanvas QScrollBar:vertical {
    background: #E6E6E6; width: 10px; margin: 0px; padding: 2px 1px;
}
QAbstractScrollArea#EditorCanvas QScrollBar:horizontal {
    background: #E6E6E6; height: 10px; margin: 0px; padding: 1px 2px;
}
QAbstractScrollArea#EditorCanvas QScrollBar::handle:vertical,
QAbstractScrollArea#EditorCanvas QScrollBar::handle:horizontal {
    background: #BEBEBE; border-radius: 3px;
}
QAbstractScrollArea#EditorCanvas QScrollBar::handle:vertical:hover,
QAbstractScrollArea#EditorCanvas QScrollBar::handle:horizontal:hover {
    background: #9E9E9E;
}
QDockWidget { color: #1F2329; }
QDockWidget::title { background: #FFFFFF; padding: 6px 10px; border-bottom: 1px solid #E9EBF0; }
)";

// 在系统文件管理器中定位文件（Windows 资源管理器 / macOS 访达 / Linux 默认文件管理器）
void revealFileInFileManager(const QString &path)
{
    const QFileInfo info(path);
#if defined(Q_OS_WIN)
    QProcess::startDetached(QStringLiteral("explorer.exe"),
                            {QStringLiteral("/select,"),
                             QDir::toNativeSeparators(info.absoluteFilePath())});
#elif defined(Q_OS_MACOS)
    QProcess::startDetached(QStringLiteral("open"),
                            {QStringLiteral("-R"), info.absoluteFilePath()});
#else
    QDesktopServices::openUrl(QUrl::fromLocalFile(info.absolutePath()));
#endif
}

// 菜单颜色色块图标（16px 圆角方块）
QIcon colorSwatchIcon(const QColor &color)
{
    QPixmap pm(32, 32);
    pm.setDevicePixelRatio(2.0);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QPen(QColor(0, 0, 0, 36), 1.0));
    p.setBrush(color);
    p.drawRoundedRect(QRectF(1.5, 1.5, 13, 13), 3, 3);
    return QIcon(pm);
}

// 文件弹出菜单中的图标按钮（图标在上、文字在下）
class PopupTileButton : public QAbstractButton
{
public:
    PopupTileButton(const QString &iconName, const QString &text, QWidget *parent = nullptr)
        : QAbstractButton(parent)
        , m_iconName(iconName)
        , m_text(text)
    {
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
        setFixedSize(76, 64);
        setToolTip(text);
        setAccessibleName(text);
    }

    QSize sizeHint() const override { return QSize(76, 64); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const bool active = m_hover || isDown();
        if (active) {
            p.setPen(Qt::NoPen);
            p.setBrush(isDown() ? QColor(0xE8, 0xEE, 0xFB) : QColor(0xF2, 0xF3, 0xF5));
            p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);
        }

        const QColor ink = active ? svgicons::hoverColor() : svgicons::normalColor();
        const QPixmap icon = svgicons::pixmap(m_iconName, 20, ink);
        const int iw = qRound(icon.width() / icon.devicePixelRatio());
        const int ih = qRound(icon.height() / icon.devicePixelRatio());
        p.drawPixmap(QPointF((width() - iw) / 2.0, 11), icon);

        QFont f = font();
        f.setPixelSize(12);
        p.setFont(f);
        p.setPen(active ? QColor(0x1F, 0x23, 0x29) : QColor(0x4E, 0x59, 0x69));
        p.drawText(QRectF(0, 38, width(), 18), Qt::AlignHCenter | Qt::AlignVCenter, m_text);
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

private:
    QString m_iconName;
    QString m_text;
    bool m_hover = false;
};

// 顶部左侧“文件”图标按钮的弹出菜单：白色圆角卡片 + 文件相关图标按钮网格
class FileMenuPopup : public QWidget
{
public:
    explicit FileMenuPopup(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("FileMenuPopup"));
        setWindowFlags(Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
        setAttribute(Qt::WA_TranslucentBackground, true);
        m_grid = new QGridLayout(this);
        m_grid->setContentsMargins(kMargin + kPad, kMargin + kPad, kMargin + kPad, kMargin + kPad);
        m_grid->setHorizontalSpacing(4);
        m_grid->setVerticalSpacing(4);
    }

    std::function<void(bool)> onVisibilityChanged;

    void addAction(const QString &iconName, const QString &text, std::function<void()> callback)
    {
        auto *tile = new PopupTileButton(iconName, text, this);
        connect(tile, &QAbstractButton::clicked, this, [this, callback] {
            hide();
            if (callback)
                QTimer::singleShot(0, this, callback);
        });
        const int row = m_count / 3;
        const int col = m_count % 3;
        m_grid->addWidget(tile, row, col);
        ++m_count;
        const int rows = (m_count + 2) / 3;
        setFixedSize(2 * kMargin + 2 * kPad + 3 * 76 + 2 * 4,
                     2 * kMargin + 2 * kPad + rows * 64 + (rows - 1) * 4);
    }

    void popupBelow(QWidget *anchor)
    {
        const QPoint bottomLeft = anchor->mapToGlobal(QPoint(0, anchor->height() + 2));
        QPoint pos(bottomLeft.x() - kMargin, bottomLeft.y() - kMargin);
        if (const QScreen *screen = QGuiApplication::screenAt(bottomLeft)) {
            const QRect avail = screen->availableGeometry();
            if (pos.x() + width() > avail.right())
                pos.setX(avail.right() - width());
            if (pos.x() < avail.left())
                pos.setX(avail.left());
            if (pos.y() + height() > avail.bottom())
                pos.setY(avail.bottom() - height());
        }
        move(pos);
        show();
        raise();
        setFocus();
    }

protected:
    void showEvent(QShowEvent *event) override
    {
        QWidget::showEvent(event);
        if (onVisibilityChanged)
            onVisibilityChanged(true);
    }

    void hideEvent(QHideEvent *event) override
    {
        QWidget::hideEvent(event);
        if (onVisibilityChanged)
            onVisibilityChanged(false);
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        const QRectF card = QRectF(rect()).adjusted(kMargin + 0.5, kMargin + 0.5,
                                                    -kMargin - 0.5, -kMargin - 0.5);
        constexpr int layers = 8;
        for (int i = layers; i >= 1; --i) {
            const qreal t = qreal(i) / layers;
            const int alpha = int(8.0 * (1.0 - t) * (1.0 - t) + 0.5);
            p.setBrush(QColor(0x1F, 0x23, 0x29, alpha));
            p.drawRoundedRect(card.adjusted(-t * 4.0, -t * 2.0, t * 4.0, t * 5.0),
                              12 + t * 2, 12 + t * 2);
        }
        p.setBrush(QColor(0xFF, 0xFF, 0xFF));
        p.setPen(QPen(QColor(0xE5, 0xE6, 0xEB), 1));
        p.drawRoundedRect(card, 12, 12);
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Escape) {
            hide();
            return;
        }
        QWidget::keyPressEvent(event);
    }

private:
    static constexpr int kMargin = 8;
    static constexpr int kPad = 10;
    QGridLayout *m_grid = nullptr;
    int m_count = 0;
};

// 图形面板与画布之间的隐形拖动分隔条：支持左右拖动调宽、双击恢复默认宽度
class SidebarResizeHandle : public QWidget
{
public:
    explicit SidebarResizeHandle(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("SidebarResizeHandle"));
        setAttribute(Qt::WA_NoSystemBackground, true);
        setFixedWidth(6);
        setCursor(Qt::SplitHCursor);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
        setToolTip(QStringLiteral("左右拖动调整图形面板宽度（双击恢复默认）"));
    }

    std::function<int()> currentWidth;
    std::function<void(int, bool)> onWidthChanged;
    std::function<void()> onDoubleClicked;

protected:
    void enterEvent(QEnterEvent *event) override
    {
        m_hover = true;
        update();
        QWidget::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override
    {
        m_hover = false;
        update();
        QWidget::leaveEvent(event);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            m_dragging = true;
            m_pressGlobalX = event->globalPosition().toPoint().x();
            m_startWidth = currentWidth ? currentWidth() : kSidebarDefaultWidth;
            update();
            event->accept();
            return;
        }
        QWidget::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (m_dragging && (event->buttons() & Qt::LeftButton)) {
            const int dx = event->globalPosition().toPoint().x() - m_pressGlobalX;
            if (onWidthChanged)
                onWidthChanged(m_startWidth + dx, false);
            event->accept();
            return;
        }
        QWidget::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && m_dragging) {
            const int dx = event->globalPosition().toPoint().x() - m_pressGlobalX;
            m_dragging = false;
            if (onWidthChanged)
                onWidthChanged(m_startWidth + dx, true);
            update();
            event->accept();
            return;
        }
        QWidget::mouseReleaseEvent(event);
    }

    void mouseDoubleClickEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            m_dragging = false;
            if (onDoubleClicked)
                onDoubleClicked();
            update();
            event->accept();
            return;
        }
        QWidget::mouseDoubleClickEvent(event);
    }

    void paintEvent(QPaintEvent *) override
    {
        if (!m_hover && !m_dragging)
            return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(Qt::NoPen);
        p.setBrush(m_dragging ? QColor(0x36, 0x68, 0xD8) : QColor(0xC9, 0xCD, 0xD4));
        const qreal x = (width() - 2.0) / 2.0;
        const qreal top = 12.0;
        const qreal h = qMax(0.0, height() - 24.0);
        p.drawRoundedRect(QRectF(x, top, 2.0, h), 1.0, 1.0);
    }

private:
    bool m_hover = false;
    bool m_dragging = false;
    int m_pressGlobalX = 0;
    int m_startWidth = kSidebarDefaultWidth;
};

// 图形面板内容裁剪宿主：当面板宽度拖入 44px～176px 收起过渡区时，内部容器保持 131px 固定宽并平滑裁剪，
// 避免流式图形库反复重排、子控件挤压与滚动条闪烁导致的卡顿。
class SidebarContentHost : public QWidget
{
public:
    explicit SidebarContentHost(int minInnerWidth, QWidget *parent = nullptr)
        : QWidget(parent)
        , m_minInnerWidth(minInnerWidth)
    {
        setMinimumWidth(0);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
    }

    void setInnerWidget(QWidget *inner)
    {
        m_inner = inner;
        if (m_inner) {
            m_inner->setParent(this);
            syncInnerGeometry();
        }
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        syncInnerGeometry();
    }

    void showEvent(QShowEvent *event) override
    {
        QWidget::showEvent(event);
        syncInnerGeometry();
    }

private:
    void syncInnerGeometry()
    {
        if (!m_inner)
            return;
        const int innerW = qMax(m_minInnerWidth, width());
        const int innerH = qMax(0, height());
        const QRect target(0, 0, innerW, innerH);
        if (m_inner->geometry() != target)
            m_inner->setGeometry(target);
    }

    int m_minInnerWidth = 131;
    QWidget *m_inner = nullptr;
};

} // namespace

MainWindow::~MainWindow() = default;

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
    connect(m_loginPage, &LoginPage::loginSucceeded, this, &MainWindow::finishLogin);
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
    const int savedSidebarW =
        settings.value(QStringLiteral("sidebarWidth"), kSidebarDefaultWidth).toInt();
    m_sidebarExpandedWidth = std::clamp(savedSidebarW, kSidebarMinWidth, kSidebarMaxWidth);
    const bool savedCollapsed = settings.value(QStringLiteral("sidebarCollapsed"), false).toBool();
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

void MainWindow::finishLogin(const QString &username)
{
    if (!m_loginVisible)
        return;
    m_loginVisible = false;
    m_loginUser = username;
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

QWidget *MainWindow::buildRibbonHolder(QWidget *parent)
{
    auto *holder = new QWidget(parent);
    holder->setObjectName(QStringLiteral("RibbonHolder"));
    holder->setFixedHeight(42);
    auto *holderLayout = new QHBoxLayout(holder);
    holderLayout->setContentsMargins(0, 0, 0, 0);
    holderLayout->setSpacing(0);

    // 每个页签独立成页：按当前页宽度自适应，窗口过窄时才出现横向滚动条
    m_ribbonPages.clear();
    QWidget *startPage = buildRibbonStart();
    QWidget *arrangePage = buildRibbonArrange();
    QWidget *pagePage = buildRibbonPage();
    QWidget *exportPage = buildRibbonExport();
    QWidget *aiPage = buildRibbonAi();
    m_ribbonPages << startPage << arrangePage << pagePage << exportPage << aiPage;
    for (QWidget *page : m_ribbonPages) {
        page->setMinimumWidth(page->sizeHint().width());
        page->setFixedHeight(42);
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
            "background:rgba(247,248,250,235);color:#4E5969;font-size:18px;"
            "font-weight:600;padding:0;}"
            "QToolButton:hover{background:#F2F3F5;color:#3668D8;}"
            "QToolButton:disabled{color:#C9CDD4;background:rgba(247,248,250,180);}"));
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
    panel->setFixedHeight(42);
    panel->addStretch(); // 工具栏内容整体居中：从中间向两侧展开

    // ---------------- 撤销 / 重做 ----------------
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
    panel->addSeparator();

    // ---------------- 文本格式 ----------------
    // 字体 / 字号改用与工具栏其余下拉一致的 DropdownButton + 菜单（弹出层出现在按钮下方）
    m_fontCombo = new DropdownButton(panel);
    m_fontCombo->setObjectName(QStringLiteral("FontDropdown"));
    m_fontCombo->setToolTip(QStringLiteral("字体"));
    auto *fontCombo = m_fontCombo;
    const QStringList families = {
#ifdef Q_OS_WIN
        QStringLiteral("微软雅黑"), QStringLiteral("Segoe UI"),
        QStringLiteral("Arial"), QStringLiteral("宋体"), QStringLiteral("黑体")
#else
        QStringLiteral("PingFang SC"), QStringLiteral("微软雅黑"),
        QStringLiteral("Helvetica Neue"), QStringLiteral("Arial"),
        QStringLiteral("Songti SC")
#endif
    };
    auto *fontMenu = new ContextMenu(fontCombo);
    for (const QString &family : families)
        fontMenu->addAction(family);
    fontCombo->setMenu(fontMenu, true);
    fontCombo->setCurrentIndex(0);
    panel->addWidget(fontCombo);

    m_sizeCombo = new DropdownButton(panel);
    m_sizeCombo->setObjectName(QStringLiteral("SizeDropdown"));
    m_sizeCombo->setToolTip(QStringLiteral("字号"));
    auto *sizeCombo = m_sizeCombo;
    const QStringList sizes = {QStringLiteral("10px"),  QStringLiteral("11px"),
                               QStringLiteral("12px"),  QStringLiteral("13px"),
                               QStringLiteral("14px"),  QStringLiteral("16px"),
                               QStringLiteral("18px"),  QStringLiteral("20px"),
                               QStringLiteral("24px"),  QStringLiteral("32px"),
                               QStringLiteral("48px")};
    auto *sizeMenu = new ContextMenu(sizeCombo);
    for (const QString &size : sizes)
        sizeMenu->addAction(size);
    sizeCombo->setMenu(sizeMenu, true);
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

    // 文本对齐下拉按钮（仅图标 + 指示器）
    m_alignDropdown = new DropdownButton(panel);
    m_alignDropdown->setObjectName(QStringLiteral("AlignDropdown"));
    m_alignDropdown->setToolTip(QStringLiteral("文本对齐"));
    m_alignDropdown->setLabel(QStringLiteral("文本对齐"));
    m_alignDropdown->setSelectionUpdatesLabel(false);
    m_alignDropdown->setIconName(QStringLiteral("text-align-center"), 16);
    auto *alignMenu = new ContextMenu(m_alignDropdown);
    struct AlignOption
    {
        const char *icon;
        const char *text;
        Qt::Alignment align;
    };
    const AlignOption alignOptions[] = {
        {"text-align-left", "左对齐", Qt::AlignLeft | Qt::AlignVCenter},
        {"text-align-center", "居中", Qt::AlignHCenter | Qt::AlignVCenter},
        {"text-align-right", "右对齐", Qt::AlignRight | Qt::AlignVCenter},
    };
    for (const AlignOption &option : alignOptions) {
        QAction *action = alignMenu->addAction(
            QIcon(svgicons::pixmap(QString::fromLatin1(option.icon), 16,
                                   svgicons::normalColor())),
            QString::fromUtf8(option.text));
        action->setProperty("fgIcon", QString::fromLatin1(option.icon));
        action->setData(int(option.align));
    }
    m_alignDropdown->setMenu(alignMenu, true);
    m_alignDropdown->setCurrentIndex(1);
    panel->addWidget(m_alignDropdown);
    connect(m_alignDropdown, &DropdownButton::currentIndexChanged, this, [this](int index) {
        if (!m_canvas || !m_alignDropdown || !m_alignDropdown->menu())
            return;
        const QList<QAction *> actions = m_alignDropdown->menu()->actions();
        if (index < 0 || index >= actions.size())
            return;
        const QAction *chosen = actions.at(index);
        m_canvas->setSelectedTextAlign(Qt::Alignment(chosen->data().toInt()));
        m_alignDropdown->setToolTip(QStringLiteral("文本对齐：%1").arg(chosen->text()));
    });

    const auto addPresetColors = [this](QMenu *menu, bool textColor) {
        struct Preset
        {
            QColor color;
            const char *name;
        };
        const Preset presets[] = {
            {QColor(0x1F, 0x23, 0x29), "黑色"},
            {QColor(0x4E, 0x59, 0x69), "深灰"},
            {QColor(0x86, 0x90, 0x9C), "浅灰"},
            {QColor(0xF5, 0x3F, 0x3F), "红色"},
            {QColor(0xFF, 0x7D, 0x00), "橙色"},
            {QColor(0xF7, 0xBA, 0x1E), "黄色"},
            {QColor(0x00, 0xB4, 0x2A), "绿色"},
            {QColor(0x14, 0xC9, 0xC9), "青色"},
            {QColor(0x36, 0x68, 0xD8), "蓝色"},
            {QColor(0x72, 0x2E, 0xD1), "紫色"},
        };
        for (const Preset &preset : presets) {
            const QColor color = preset.color;
            QAction *action = menu->addAction(colorSwatchIcon(color),
                                              QString::fromUtf8(preset.name));
            connect(action, &QAction::triggered, this, [this, textColor, color] {
                if (!m_canvas)
                    return;
                if (textColor) {
                    m_canvas->setSelectedTextColor(color);
                } else if (m_canvas->selectedConnector()) {
                    m_canvas->setConnectorStroke(color);
                } else {
                    m_canvas->setSelectedStroke(color);
                }
            });
        }
        menu->addSeparator();
    };

    // 字体颜色下拉按钮
    m_textColorDropdown = new DropdownButton(panel);
    m_textColorDropdown->setObjectName(QStringLiteral("TextColorDropdown"));
    m_textColorDropdown->setToolTip(QStringLiteral("字体颜色"));
    m_textColorDropdown->setLabel(QStringLiteral("字体颜色"));
    m_textColorDropdown->setIconName(QStringLiteral("text-color"), 16);
    auto *textColorMenu = new ContextMenu(m_textColorDropdown);
    addPresetColors(textColorMenu, true);
    QAction *moreTextColors = textColorMenu->addAction(QStringLiteral("更多颜色…"));
    connect(moreTextColors, &QAction::triggered, this, [this] {
        if (!m_canvas)
            return;
        ShapeItem *shape = m_canvas->singleSelectedShape();
        const QColor initial = shape ? shape->style.textColor : QColor(0x1F, 0x23, 0x29);
        const QColor color = ColorPickerDialog::getColor(this, QStringLiteral("字体颜色"),
                                                         initial, false);
        if (color.isValid())
            m_canvas->setSelectedTextColor(color);
    });
    m_textColorDropdown->setMenu(textColorMenu, false);
    panel->addWidget(m_textColorDropdown);
    panel->addSeparator();

    // ---------------- 线条 / 连接线样式 ----------------
    auto *lineColorDropdown = new DropdownButton(panel);
    lineColorDropdown->setObjectName(QStringLiteral("LineColorDropdown"));
    lineColorDropdown->setToolTip(QStringLiteral("线条颜色"));
    lineColorDropdown->setIconName(QStringLiteral("line-color"), 16);
    lineColorDropdown->setLabel(QStringLiteral("线条颜色"));
    auto *lineColorMenu = new ContextMenu(lineColorDropdown);
    addPresetColors(lineColorMenu, false);
    QAction *moreLineColors = lineColorMenu->addAction(QStringLiteral("更多颜色…"));
    connect(moreLineColors, &QAction::triggered, this, [this] {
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
    lineColorDropdown->setMenu(lineColorMenu, false);
    panel->addWidget(lineColorDropdown);

    auto *widthDropdown = new DropdownButton(panel);
    widthDropdown->setObjectName(QStringLiteral("LineWidthDropdown"));
    widthDropdown->setToolTip(QStringLiteral("线条宽度：1px"));
    widthDropdown->setLabel(QStringLiteral("线条宽度"));
    widthDropdown->setSelectionUpdatesLabel(false);
    auto *widthMenu = new ContextMenu(widthDropdown);
    for (int w = 1; w <= 6; ++w) {
        QAction *action = widthMenu->addAction(QIcon(icons::lineWidth(w, 16)),
                                               QStringLiteral("%1px").arg(w));
        action->setData(w);
        action->setProperty("fgActiveIcon",
                            QVariant::fromValue(QIcon(icons::lineWidth(w, 16,
                                                                       svgicons::hoverColor()))));
    }
    widthDropdown->setMenu(widthMenu, true);
    widthDropdown->setCurrentIndex(0);
    panel->addWidget(widthDropdown);
    connect(widthDropdown, &DropdownButton::currentIndexChanged, this,
            [this, widthDropdown](int index) {
                const int width = index + 1;
                widthDropdown->setToolTip(QStringLiteral("线条宽度：%1px").arg(width));
                if (!m_canvas)
                    return;
                if (m_canvas->selectedConnector())
                    m_canvas->setConnectorLineWidth(width);
                else if (!m_canvas->selectedShapes().isEmpty())
                    m_canvas->setSelectedShapeLineWidth(width);
            });

    auto *styleDropdown = new DropdownButton(panel);
    styleDropdown->setObjectName(QStringLiteral("LineStyleDropdown"));
    styleDropdown->setToolTip(QStringLiteral("线条样式：实线"));
    styleDropdown->setLabel(QStringLiteral("线条样式"));
    styleDropdown->setSelectionUpdatesLabel(false);
    auto *styleMenu = new ContextMenu(styleDropdown);
    struct LineStyleOption
    {
        const char *text;
        Qt::PenStyle style;
    };
    const LineStyleOption lineStyleOptions[] = {
        {"实线", Qt::SolidLine},
        {"虚线", Qt::DashLine},
        {"点线", Qt::DotLine},
    };
    for (const LineStyleOption &option : lineStyleOptions) {
        QAction *action = styleMenu->addAction(QIcon(icons::lineStyle(option.style, 16)),
                                               QString::fromUtf8(option.text));
        action->setData(int(option.style));
        action->setProperty("fgActiveIcon",
                            QVariant::fromValue(QIcon(icons::lineStyle(option.style, 16,
                                                                       svgicons::hoverColor()))));
    }
    styleDropdown->setMenu(styleMenu, true);
    styleDropdown->setCurrentIndex(0);
    panel->addWidget(styleDropdown);
    connect(styleDropdown, &DropdownButton::currentIndexChanged, this,
            [this, styleDropdown](int index) {
                const QString name = index == 1 ? QStringLiteral("虚线")
                                                 : index == 2 ? QStringLiteral("点线")
                                                              : QStringLiteral("实线");
                styleDropdown->setToolTip(QStringLiteral("线条样式：%1").arg(name));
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
    panel->addSeparator();

    // 连接线类型 / 起点箭头 / 终点箭头
    m_connectorRouteDropdown = new DropdownButton(panel);
    m_connectorRouteDropdown->setObjectName(QStringLiteral("ConnectorRouteDropdown"));
    m_connectorRouteDropdown->setToolTip(QStringLiteral("连线类型：折线"));
    m_connectorRouteDropdown->setLabel(QStringLiteral("连线类型"));
    m_connectorRouteDropdown->setSelectionUpdatesLabel(false);
    auto *routeMenu = new ContextMenu(m_connectorRouteDropdown);
    struct RouteOption
    {
        const char *icon;
        const char *text;
    };
    const RouteOption routeOptions[] = {
        {"route-straight", "直线"},
        {"route-elbow", "折线"},
        {"route-curve", "曲线"},
    };
    for (const RouteOption &option : routeOptions) {
        QAction *action = routeMenu->addAction(
            QIcon(svgicons::pixmap(QString::fromLatin1(option.icon), 16,
                                   svgicons::normalColor())),
            QString::fromUtf8(option.text));
        action->setProperty("fgIcon", QString::fromLatin1(option.icon));
    }
    m_connectorRouteDropdown->setMenu(routeMenu, true);
    m_connectorRouteDropdown->setCurrentIndex(1); // 新建连接线默认正交折线
    panel->addWidget(m_connectorRouteDropdown);
    connect(m_connectorRouteDropdown, &DropdownButton::currentIndexChanged, this,
            [this](int index) {
                const QString name = index == 0 ? QStringLiteral("直线")
                                                 : index == 2 ? QStringLiteral("曲线")
                                                              : QStringLiteral("折线");
                m_connectorRouteDropdown->setToolTip(QStringLiteral("连线类型：%1").arg(name));
                if (m_canvas)
                    m_canvas->setConnectorRoute(index);
            });

    const auto makeArrowDropdown = [panel](const QString &label, const QString &tooltip,
                                            int defaultIndex) {
        auto *dropdown = new DropdownButton(panel);
        dropdown->setLabel(label);
        dropdown->setSelectionUpdatesLabel(false);
        dropdown->setToolTip(tooltip);
        auto *menu = new ContextMenu(dropdown);
        struct ArrowOption
        {
            const char *icon;
            const char *text;
        };
        const ArrowOption options[] = {
            {"arrow-none", "无"},
            {"arrow-solid", "实心箭头"},
            {"arrow-hollow", "空心箭头"},
            {"arrow-dot", "圆点"},
        };
        for (const ArrowOption &option : options) {
            QAction *action = menu->addAction(
                QIcon(svgicons::pixmap(QString::fromLatin1(option.icon), 16,
                                       svgicons::normalColor())),
                QString::fromUtf8(option.text));
            action->setProperty("fgIcon", QString::fromLatin1(option.icon));
        }
        dropdown->setMenu(menu, true);
        dropdown->setCurrentIndex(defaultIndex);
        return dropdown;
    };
    auto *startArrowDropdown = makeArrowDropdown(QStringLiteral("起点"),
                                                 QStringLiteral("起点：无"), 0);
    auto *endArrowDropdown = makeArrowDropdown(QStringLiteral("终点"),
                                               QStringLiteral("终点：实心箭头"), 1);
    startArrowDropdown->setObjectName(QStringLiteral("StartArrowDropdown"));
    endArrowDropdown->setObjectName(QStringLiteral("EndArrowDropdown"));
    panel->addWidget(startArrowDropdown);
    panel->addWidget(endArrowDropdown);

    const auto arrowText = [](int index) {
        switch (index) {
        case 1:
            return QStringLiteral("实心箭头");
        case 2:
            return QStringLiteral("空心箭头");
        case 3:
            return QStringLiteral("圆点");
        default:
            return QStringLiteral("无");
        }
    };
    const auto applyArrows = [this, startArrowDropdown, endArrowDropdown, arrowText] {
        startArrowDropdown->setToolTip(
            QStringLiteral("起点：%1").arg(arrowText(startArrowDropdown->currentIndex())));
        endArrowDropdown->setToolTip(
            QStringLiteral("终点：%1").arg(arrowText(endArrowDropdown->currentIndex())));
        if (m_canvas && m_canvas->selectedConnector())
            m_canvas->setConnectorArrows(startArrowDropdown->currentIndex(),
                                         endArrowDropdown->currentIndex());
    };
    connect(startArrowDropdown, &DropdownButton::currentIndexChanged, this, applyArrows);
    connect(endArrowDropdown, &DropdownButton::currentIndexChanged, this, applyArrows);

    connect(fontCombo, &DropdownButton::currentIndexChanged, this, [this](int) {
        if (m_canvas)
            m_canvas->setSelectedTextFamily(m_fontCombo->currentText());
    });
    connect(sizeCombo, &DropdownButton::currentIndexChanged, this, [this](int) {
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

    m_propertyControls << fontCombo << sizeCombo << m_boldButton << m_italicButton
                       << m_underlineButton << m_alignDropdown << m_textColorDropdown
                       << lineColorDropdown << widthDropdown << styleDropdown
                       << m_connectorRouteDropdown << startArrowDropdown << endArrowDropdown;

    // 一键美化：图标 + 文字 + 指示器
    auto *beautify = new DropdownButton(panel);
    beautify->setObjectName(QStringLiteral("BeautifyDropdown"));
    beautify->setToolTip(QStringLiteral("一键美化"));
    beautify->setIconName(QStringLiteral("beautify"), 16);
    beautify->setLabel(QStringLiteral("一键美化"));
    auto *beautifyMenu = new ContextMenu(beautify);
    QAction *simple = beautifyMenu->addAction(QStringLiteral("简约"));
    QAction *business = beautifyMenu->addAction(QStringLiteral("商务"));
    QAction *handmade = beautifyMenu->addAction(QStringLiteral("手绘"));
    connect(simple, &QAction::triggered, this, [this] {
        if (m_canvas)
            m_canvas->applyTheme(0);
    });
    connect(business, &QAction::triggered, this, [this] {
        if (m_canvas)
            m_canvas->applyTheme(1);
    });
    connect(handmade, &QAction::triggered, this, [this] {
        if (m_canvas)
            m_canvas->applyTheme(2);
    });
    beautify->setMenu(beautifyMenu, false);
    panel->addWidget(beautify);
    panel->addStretch();

    return panel;
}

QWidget *MainWindow::buildRibbonArrange()
{
    auto *panel = new RibbonPanel;
    panel->setFixedHeight(42);
    panel->addStretch(); // 工具栏内容整体居中：从中间向两侧展开

    const auto addDropdown = [panel](const QString &objectName, const QString &label,
                                     const QString &iconName, const QString &tooltip) {
        auto *dropdown = new DropdownButton(panel);
        dropdown->setObjectName(objectName);
        dropdown->setLabel(label);
        dropdown->setIconName(iconName, 16);
        dropdown->setToolTip(tooltip);
        auto *menu = new ContextMenu(dropdown);
        dropdown->setMenu(menu, false);
        panel->addWidget(dropdown);
        return dropdown;
    };
    const auto addMenuAction = [](QMenu *menu, const QString &iconName, const QString &text) {
        QAction *action = menu->addAction(
            QIcon(svgicons::pixmap(iconName, 16, svgicons::normalColor())), text);
        action->setProperty("fgIcon", iconName);
        return action;
    };

    // 层级：上移 / 下移 / 置顶 / 置底
    auto *layerDropdown = addDropdown(QStringLiteral("ArrangeLayerDropdown"),
                                      QStringLiteral("层级"), QStringLiteral("layer-top"),
                                      QStringLiteral("层级：上移 / 下移 / 置顶 / 置底"));
    QMenu *layerMenu = layerDropdown->menu();
    connect(addMenuAction(layerMenu, QStringLiteral("layer-up"), QStringLiteral("上移")),
            &QAction::triggered, this, [this] {
                if (m_canvas)
                    m_canvas->raiseSelection();
            });
    connect(addMenuAction(layerMenu, QStringLiteral("layer-down"), QStringLiteral("下移")),
            &QAction::triggered, this, [this] {
                if (m_canvas)
                    m_canvas->lowerSelection();
            });
    connect(addMenuAction(layerMenu, QStringLiteral("layer-top"), QStringLiteral("置顶")),
            &QAction::triggered, this, [this] {
                if (m_canvas)
                    m_canvas->bringSelectionToFront();
            });
    connect(addMenuAction(layerMenu, QStringLiteral("layer-bottom"), QStringLiteral("置底")),
            &QAction::triggered, this, [this] {
                if (m_canvas)
                    m_canvas->sendSelectionToBack();
            });

    // 对齐：左对齐 / 水平居中 / 右对齐 / 顶端对齐 / 垂直居中 / 底端对齐
    auto *alignDropdown = addDropdown(QStringLiteral("ArrangeAlignDropdown"),
                                      QStringLiteral("对齐"), QStringLiteral("align-left"),
                                      QStringLiteral("对齐所选图形"));
    QMenu *alignMenu = alignDropdown->menu();
    struct AlignItem
    {
        const char *icon;
        const char *text;
        Qt::Alignment alignment;
    };
    const AlignItem alignItems[] = {
        {"align-left", "左对齐", Qt::AlignLeft},
        {"align-center-h", "水平居中", Qt::AlignHCenter},
        {"align-right", "右对齐", Qt::AlignRight},
        {"align-top", "顶端对齐", Qt::AlignTop},
        {"align-middle-v", "垂直居中", Qt::AlignVCenter},
        {"align-bottom", "底端对齐", Qt::AlignBottom},
    };
    for (int i = 0; i < int(sizeof(alignItems) / sizeof(alignItems[0])); ++i) {
        if (i == 3)
            alignMenu->addSeparator();
        const AlignItem &item = alignItems[i];
        const Qt::Alignment edge = item.alignment;
        connect(addMenuAction(alignMenu, QString::fromLatin1(item.icon),
                              QString::fromUtf8(item.text)),
                &QAction::triggered, this, [this, edge] {
                    if (m_canvas)
                        m_canvas->alignSelection(edge);
                });
    }

    // 分布：水平等间距 / 垂直等间距
    auto *distributeDropdown = addDropdown(QStringLiteral("ArrangeDistributeDropdown"),
                                           QStringLiteral("分布"), QStringLiteral("distribute-h"),
                                           QStringLiteral("等间距分布所选图形"));
    QMenu *distributeMenu = distributeDropdown->menu();
    connect(addMenuAction(distributeMenu, QStringLiteral("distribute-h"),
                          QStringLiteral("水平等间距")),
            &QAction::triggered, this, [this] {
                if (m_canvas)
                    m_canvas->distributeSelection(true);
            });
    connect(addMenuAction(distributeMenu, QStringLiteral("distribute-v"),
                          QStringLiteral("垂直等间距")),
            &QAction::triggered, this, [this] {
                if (m_canvas)
                    m_canvas->distributeSelection(false);
            });

    // 等大：等宽 / 等高
    auto *equalizeDropdown = addDropdown(QStringLiteral("ArrangeEqualizeDropdown"),
                                         QStringLiteral("等大"), QStringLiteral("equal-width"),
                                         QStringLiteral("统一所选图形的宽度或高度"));
    QMenu *equalizeMenu = equalizeDropdown->menu();
    connect(addMenuAction(equalizeMenu, QStringLiteral("equal-width"), QStringLiteral("等宽")),
            &QAction::triggered, this, [this] {
                if (m_canvas)
                    m_canvas->equalizeSelection(true);
            });
    connect(addMenuAction(equalizeMenu, QStringLiteral("equal-height"), QStringLiteral("等高")),
            &QAction::triggered, this, [this] {
                if (m_canvas)
                    m_canvas->equalizeSelection(false);
            });

    // 组合：组合 / 取消组合
    auto *groupDropdown = addDropdown(QStringLiteral("ArrangeGroupDropdown"),
                                      QStringLiteral("组合"), QStringLiteral("group"),
                                      QStringLiteral("组合 / 取消组合所选图形"));
    QMenu *groupMenu = groupDropdown->menu();
    connect(addMenuAction(groupMenu, QStringLiteral("group"), QStringLiteral("组合")),
            &QAction::triggered, this, [this] {
                if (m_canvas)
                    m_canvas->groupSelection();
            });
    connect(addMenuAction(groupMenu, QStringLiteral("ungroup"), QStringLiteral("取消组合")),
            &QAction::triggered, this, [this] {
                if (m_canvas)
                    m_canvas->ungroupSelection();
            });

    panel->addStretch();
    return panel;
}

QWidget *MainWindow::buildRibbonPage()
{
    auto *panel = new RibbonPanel;
    panel->setFixedHeight(42);
    panel->addStretch(); // 工具栏内容整体居中：从中间向两侧展开

    // 页面大小：语义化标签 + 下拉菜单（自定义 / A3 / A4 / A5）
    m_pageSizeCombo = new DropdownButton(panel);
    m_pageSizeCombo->setObjectName(QStringLiteral("PageSizeDropdown"));
    m_pageSizeCombo->setIconName(QStringLiteral("document"), 16);
    m_pageSizeCombo->setLabel(QStringLiteral("页面大小"));
    m_pageSizeCombo->setSelectionUpdatesLabel(false);
    m_pageSizeCombo->setToolTip(QStringLiteral("页面大小：A4 尺寸"));
    auto *pageSizeMenu = new ContextMenu(m_pageSizeCombo);
    QAction *customSizeAction = pageSizeMenu->addAction(QStringLiteral("自定义…"));
    customSizeAction->setData(QVariant());
    QAction *a3SizeAction = pageSizeMenu->addAction(QStringLiteral("A3 尺寸"));
    a3SizeAction->setData(QVariant::fromValue(QSizeF(1500, 2100)));
    QAction *a4SizeAction = pageSizeMenu->addAction(QStringLiteral("A4 尺寸"));
    a4SizeAction->setData(QVariant::fromValue(QSizeF(1050, 1500)));
    QAction *a5SizeAction = pageSizeMenu->addAction(QStringLiteral("A5 尺寸"));
    a5SizeAction->setData(QVariant::fromValue(QSizeF(750, 1050)));
    m_pageSizeCombo->setMenu(pageSizeMenu, true);
    m_pageSizeCombo->setCurrentIndex(2);
    connect(m_pageSizeCombo, &DropdownButton::currentIndexChanged, this, [this](int) {
        const QString name = m_pageSizeCombo->currentText();
        m_pageSizeCombo->setToolTip(QStringLiteral("页面大小：%1").arg(name));
        const QSizeF size = m_pageSizeCombo->currentData().toSizeF();
        if (!size.isEmpty())
            applyPagePreset(size);
        else
            promptCustomPageSize();
    });
    panel->addWidget(m_pageSizeCombo);

    // 页面方向：横向 / 纵向
    auto *orientation = new DropdownButton(panel);
    orientation->setObjectName(QStringLiteral("PageOrientationDropdown"));
    orientation->setIconName(QStringLiteral("refresh"), 16);
    orientation->setLabel(QStringLiteral("页面方向"));
    orientation->setToolTip(QStringLiteral("切换横向 / 纵向"));
    auto *orientationMenu = new ContextMenu(orientation);
    QAction *landscapeAction = orientationMenu->addAction(QStringLiteral("横向"));
    QAction *portraitAction = orientationMenu->addAction(QStringLiteral("纵向"));
    orientation->setMenu(orientationMenu, false);
    connect(landscapeAction, &QAction::triggered, this, [this] {
        if (!m_canvas)
            return;
        const QSizeF size = m_canvas->pageSize();
        if (size.width() < size.height())
            swapPageOrientation();
    });
    connect(portraitAction, &QAction::triggered, this, [this] {
        if (!m_canvas)
            return;
        const QSizeF size = m_canvas->pageSize();
        if (size.width() > size.height())
            swapPageOrientation();
    });
    panel->addWidget(orientation);

    // 新建页面：图标 + 文字
    IconButton *newPage = iconButton(QStringLiteral("new"), QStringLiteral("新建页面"),
                                     true, QStringLiteral("新建页面"));
    connect(newPage, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->addPage();
    });
    panel->addWidget(newPage);

    // 页面管理：重命名 / 复制 / 移动 / 删除
    auto *pageOps = new DropdownButton(panel);
    pageOps->setObjectName(QStringLiteral("PageOpsDropdown"));
    pageOps->setIconName(QStringLiteral("template"), 16);
    pageOps->setLabel(QStringLiteral("页面管理"));
    pageOps->setToolTip(QStringLiteral("重命名 / 复制 / 移动 / 删除页面"));
    auto *pageMenu = new ContextMenu(pageOps);
    QAction *rename = pageMenu->addAction(QStringLiteral("重命名页面…"));
    QAction *duplicate = pageMenu->addAction(QStringLiteral("复制页面"));
    QAction *moveLeft = pageMenu->addAction(QStringLiteral("左移"));
    QAction *moveRight = pageMenu->addAction(QStringLiteral("右移"));
    pageMenu->addSeparator();
    QAction *remove = pageMenu->addAction(QStringLiteral("删除页面"));
    connect(pageMenu, &QMenu::aboutToShow, this, [this, moveLeft, moveRight, remove] {
        if (!m_canvas)
            return;
        const int current = m_canvas->currentPage();
        moveLeft->setEnabled(current > 0);
        moveRight->setEnabled(current < m_canvas->pageCount() - 1);
        remove->setEnabled(m_canvas->pageCount() > 1);
    });
    connect(rename, &QAction::triggered, this, [this] {
        if (m_canvas)
            renamePageAt(m_canvas->currentPage());
    });
    connect(duplicate, &QAction::triggered, this, [this] {
        if (m_canvas)
            m_canvas->duplicateCurrentPage();
    });
    connect(moveLeft, &QAction::triggered, this, [this] {
        if (m_canvas)
            m_canvas->movePage(m_canvas->currentPage(), m_canvas->currentPage() - 1);
    });
    connect(moveRight, &QAction::triggered, this, [this] {
        if (m_canvas)
            m_canvas->movePage(m_canvas->currentPage(), m_canvas->currentPage() + 1);
    });
    connect(remove, &QAction::triggered, this, [this] {
        if (m_canvas)
            m_canvas->removePage(m_canvas->currentPage());
    });
    pageOps->setMenu(pageMenu, false);
    panel->addWidget(pageOps);
    panel->addSeparator();

    // 背景颜色：预设色板 + 透明背景 + 更多颜色
    auto *background = new DropdownButton(panel);
    background->setObjectName(QStringLiteral("PageBackgroundDropdown"));
    background->setIconName(QStringLiteral("brush"), 16);
    background->setLabel(QStringLiteral("背景颜色"));
    background->setToolTip(QStringLiteral("页面背景颜色"));
    auto *backgroundMenu = new ContextMenu(background);
    struct BackgroundPreset
    {
        QColor color;
        const char *name;
    };
    const BackgroundPreset backgroundPresets[] = {
        {QColor(0xFF, 0xFF, 0xFF), "白色"},
        {QColor(0xF7, 0xF8, 0xFA), "浅灰"},
        {QColor(0xF5, 0xF6, 0xF8), "灰白"},
        {QColor(0xEE, 0xF3, 0xFF), "浅蓝"},
        {QColor(0xE8, 0xF5, 0xEE), "浅绿"},
        {QColor(0xFF, 0xF4, 0xE5), "浅橙"},
        {QColor(0xFF, 0xEC, 0xF0), "浅粉"},
        {QColor(0xF3, 0xEC, 0xFF), "浅紫"},
    };
    for (const BackgroundPreset &preset : backgroundPresets) {
        const QColor color = preset.color;
        QAction *action = backgroundMenu->addAction(colorSwatchIcon(color),
                                                    QString::fromUtf8(preset.name));
        connect(action, &QAction::triggered, this, [this, color] {
            if (m_canvas)
                m_canvas->setPageBackground(color);
        });
    }
    backgroundMenu->addSeparator();
    QAction *transparentAction = backgroundMenu->addAction(QStringLiteral("透明背景"));
    connect(transparentAction, &QAction::triggered, this, [this] {
        if (m_canvas)
            m_canvas->setPageBackground(QColor(0, 0, 0, 0));
    });
    QAction *moreBackground = backgroundMenu->addAction(QStringLiteral("更多颜色…"));
    connect(moreBackground, &QAction::triggered, this, &MainWindow::choosePageBackground);
    background->setMenu(backgroundMenu, false);
    panel->addWidget(background);
    panel->addSeparator();

    // 网格大小：10 / 20 / 40 / 50 px
    auto *gridSizeDropdown = new DropdownButton(panel);
    gridSizeDropdown->setObjectName(QStringLiteral("GridSizeDropdown"));
    gridSizeDropdown->setIconName(QStringLiteral("grid"), 16);
    gridSizeDropdown->setLabel(QStringLiteral("网格大小"));
    gridSizeDropdown->setSelectionUpdatesLabel(false);
    gridSizeDropdown->setToolTip(QStringLiteral("网格大小：20px"));
    auto *gridSizeMenu = new ContextMenu(gridSizeDropdown);
    const QList<int> gridSizes = {10, 20, 40, 50};
    for (int gridSize : gridSizes) {
        QAction *gridSizeAction = gridSizeMenu->addAction(QStringLiteral("%1px").arg(gridSize));
        gridSizeAction->setData(gridSize);
    }
    gridSizeDropdown->setMenu(gridSizeMenu, true);
    gridSizeDropdown->setCurrentIndex(1); // 默认 20px
    connect(gridSizeMenu, &QMenu::triggered, this, [this, gridSizeDropdown](QAction *action) {
        const int gridSize = action->data().toInt();
        if (gridSize <= 0)
            return;
        gridSizeDropdown->setToolTip(QStringLiteral("网格大小：%1px").arg(gridSize));
        if (m_canvas)
            m_canvas->setGridSize(gridSize);
    });
    panel->addWidget(gridSizeDropdown);

    // 显示网格 / 吸附网格：图标 + 文字
    m_ribbonGridButton = iconButton(QStringLiteral("grid"), QStringLiteral("显示/隐藏网格"),
                                    true, QStringLiteral("显示网格"));
    m_ribbonGridButton->setCheckable(true);
    m_ribbonGridButton->setChecked(true);
    connect(m_ribbonGridButton, &IconButton::clicked, this,
            [this](bool checked) { setGridVisible(checked); });
    panel->addWidget(m_ribbonGridButton);

    IconButton *snap = iconButton(QStringLiteral("grid"), QStringLiteral("吸附到网格"),
                                  true, QStringLiteral("吸附网格"));
    snap->setCheckable(true);
    snap->setChecked(true);
    connect(snap, &IconButton::clicked, this, [this](bool checked) {
        if (m_canvas)
            m_canvas->setSnapToGrid(checked);
    });
    panel->addWidget(snap);
    panel->addSeparator();

    // 缩放：适应窗口 / 1:1 / 预设比例
    m_zoomCombo = new DropdownButton(panel);
    m_zoomCombo->setObjectName(QStringLiteral("ZoomDropdown"));
    m_zoomCombo->setIconName(QStringLiteral("fit"), 16);
    m_zoomCombo->setLabel(QStringLiteral("缩放"));
    m_zoomCombo->setToolTip(QStringLiteral("缩放：100%"));
    auto *zoomMenu = new ContextMenu(m_zoomCombo);
    QAction *fitAction = zoomMenu->addAction(QStringLiteral("适应窗口"));
    QAction *actualAction = zoomMenu->addAction(QStringLiteral("1:1"));
    zoomMenu->addSeparator();
    const QList<int> zooms = {25, 50, 75, 125, 150, 200};
    for (int z : zooms) {
        QAction *zoomAction = zoomMenu->addAction(QStringLiteral("%1%").arg(z));
        zoomAction->setData(z);
    }
    m_zoomCombo->setMenu(zoomMenu, false);
    connect(fitAction, &QAction::triggered, this, [this] {
        if (m_canvas)
            m_canvas->fitToWindow();
    });
    connect(actualAction, &QAction::triggered, this, [this] {
        if (m_canvas)
            m_canvas->zoomReset();
    });
    for (QAction *action : zoomMenu->actions()) {
        if (!action || action->isSeparator() || action == fitAction || action == actualAction)
            continue;
        connect(action, &QAction::triggered, this, [this, action] {
            if (!m_canvas)
                return;
            const int percent = action->data().toInt();
            m_canvas->setZoom(percent / 100.0,
                              QPointF(m_canvas->viewport()->rect().center()));
        });
    }
    panel->addWidget(m_zoomCombo);

    panel->addStretch();
    return panel;
}

QWidget *MainWindow::buildRibbonExport()
{
    auto *panel = new RibbonPanel;
    panel->setFixedHeight(42);
    panel->addStretch(); // 工具栏内容整体居中：从中间向两侧展开

    IconButton *exportPngButton = iconButton(QStringLiteral("image"),
                                             QStringLiteral("导出 PNG（可选倍率、当前页/全部页/长图）"),
                                             true, QStringLiteral("导出 PNG"));
    exportPngButton->setObjectName(QStringLiteral("ExportPngButton"));
    connect(exportPngButton, &IconButton::clicked, this, &MainWindow::exportPng);
    panel->addWidget(exportPngButton);

    IconButton *exportPdfButton = iconButton(QStringLiteral("export-pdf"),
                                             QStringLiteral("导出 PDF（多页按页导出）"),
                                             true, QStringLiteral("导出 PDF"));
    exportPdfButton->setObjectName(QStringLiteral("ExportPdfButton"));
    connect(exportPdfButton, &IconButton::clicked, this, &MainWindow::exportPdf);
    panel->addWidget(exportPdfButton);

    IconButton *exportSvgButton = iconButton(QStringLiteral("export-svg"),
                                             QStringLiteral("导出 SVG（当前页面矢量图）"),
                                             true, QStringLiteral("导出 SVG"));
    exportSvgButton->setObjectName(QStringLiteral("ExportSvgButton"));
    connect(exportSvgButton, &IconButton::clicked, this, &MainWindow::exportSvg);
    panel->addWidget(exportSvgButton);

    IconButton *exportGifButton = iconButton(QStringLiteral("anim"),
                                             QStringLiteral("导出 GIF 动图（当前页面循环动画）"),
                                             true, QStringLiteral("导出 GIF"));
    exportGifButton->setObjectName(QStringLiteral("ExportGifButton"));
    connect(exportGifButton, &IconButton::clicked, this, &MainWindow::exportGif);
    panel->addWidget(exportGifButton);

    panel->addSeparator();

    IconButton *copyImageButton = iconButton(QStringLiteral("copy"),
                                             QStringLiteral("将当前页面复制为图片到剪贴板"),
                                             true, QStringLiteral("复制为图片"));
    copyImageButton->setObjectName(QStringLiteral("CopyImageButton"));
    connect(copyImageButton, &IconButton::clicked, this, &MainWindow::copyAsImage);
    panel->addWidget(copyImageButton);

    panel->addStretch();
    return panel;
}

QWidget *MainWindow::buildRibbonAi()
{
    auto *panel = new RibbonPanel;
    panel->setFixedHeight(42);
    panel->addStretch();

    IconButton *aiButton = iconButton(QStringLiteral("beautify"),
                                      QStringLiteral("AI 生成流程图"),
                                      true, QStringLiteral("AI 生成流程图"));
    aiButton->setObjectName(QStringLiteral("AiGenerateButton"));
    connect(aiButton, &IconButton::clicked, this, &MainWindow::promptAiGenerateFlowchart);
    panel->addWidget(aiButton);

    panel->addStretch();
    return panel;
}

// ---------------------------------------------------------------- 左侧

void MainWindow::applySidebarWidthImmediate(int width)
{
    const int w = std::max(kSidebarRailWidth, width);
    m_sidebarWidth = w;
    const bool collapsed = (w <= kSidebarRailWidth);
    m_sidebarCollapsed = collapsed;
    if (m_sidebarContent)
        m_sidebarContent->setVisible(!collapsed);
    if (m_sidebarRailSep)
        m_sidebarRailSep->setVisible(!collapsed);
    if (m_sidebar)
        m_sidebar->setFixedWidth(w);
    positionSidebarSplitter();
}

void MainWindow::animateSidebarToWidth(int targetWidth, bool collapsed)
{
    if (!m_sidebarAnim) {
        m_sidebarAnim = new QVariantAnimation(this);
        m_sidebarAnim->setDuration(160);
        m_sidebarAnim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_sidebarAnim, &QVariantAnimation::valueChanged, this,
                [this](const QVariant &value) { applySidebarWidthImmediate(value.toInt()); });
        connect(m_sidebarAnim, &QVariantAnimation::finished, this, [this] {
            applySidebarWidthImmediate(m_sidebarAnimTargetCollapsed ? kSidebarRailWidth
                                                                    : m_sidebarAnim->endValue().toInt());
        });
    }
    m_sidebarAnim->stop();
    m_sidebarAnimTargetCollapsed = collapsed;
    m_sidebarAnim->setStartValue(m_sidebarWidth);
    m_sidebarAnim->setEndValue(targetWidth);
    m_sidebarAnim->start();
}

void MainWindow::setSidebarWidth(int width, bool persist)
{
    if (m_sidebarAnim)
        m_sidebarAnim->stop();

    int maxAllowed = kSidebarMaxWidth;
    if (this->width() > 0) {
        const int drawerUsed = m_drawerWidth + m_aiDrawerWidth;
        const int dynamicMax = this->width() - drawerUsed - 320;
        if (dynamicMax >= kSidebarMinWidth)
            maxAllowed = std::min(kSidebarMaxWidth, dynamicMax);
    }

    const int clamped = std::clamp(width, kSidebarRailWidth, maxAllowed);

    if (!persist) {
        // 拖动过程中全程线性跟随（44px～maxAllowed），彻底消除 176px～120px 死区停滞感；
        // 程序直接传入 <= 44px（如初始化/自测）同样即时进入折叠态。
        if (clamped >= kSidebarMinWidth)
            m_sidebarExpandedWidth = clamped;
        applySidebarWidthImmediate(clamped);
        return;
    }

    // 松手 / 持久化时：低于折叠阈值平滑吸附至 44px 图标列，介于 120px～176px 平滑回弹至最小展开宽 176px
    if (clamped < kSidebarCollapseThreshold) {
        QSettings settings;
        settings.setValue(QStringLiteral("sidebarCollapsed"), true);
        settings.setValue(QStringLiteral("sidebarWidth"), m_sidebarExpandedWidth);
        if (isVisible() && m_sidebarWidth != kSidebarRailWidth)
            animateSidebarToWidth(kSidebarRailWidth, true);
        else
            applySidebarWidthImmediate(kSidebarRailWidth);
        return;
    }

    if (clamped < kSidebarMinWidth) {
        m_sidebarExpandedWidth = kSidebarMinWidth;
        QSettings settings;
        settings.setValue(QStringLiteral("sidebarCollapsed"), false);
        settings.setValue(QStringLiteral("sidebarWidth"), kSidebarMinWidth);
        if (isVisible() && m_sidebarWidth != kSidebarMinWidth)
            animateSidebarToWidth(kSidebarMinWidth, false);
        else
            applySidebarWidthImmediate(kSidebarMinWidth);
        return;
    }

    m_sidebarExpandedWidth = clamped;
    applySidebarWidthImmediate(clamped);
    QSettings settings;
    settings.setValue(QStringLiteral("sidebarCollapsed"), false);
    settings.setValue(QStringLiteral("sidebarWidth"), clamped);
}

QWidget *MainWindow::buildSidebar()
{
    auto *card = new Card(this);
    card->setFillColor(QColor(0xF7, 0xF8, 0xFA));
    card->setBorderVisible(true);
    card->setCornerRadii(10, 0, 0, 10);
    card->setFixedWidth(m_sidebarWidth);

    auto *outerLayout = new QHBoxLayout(card);
    outerLayout->setContentsMargins(0, 0, 0, 0);
    outerLayout->setSpacing(0);

    // ---------------- 左侧竖向图标栏 ----------------
    auto *rail = new QWidget(card);
    rail->setObjectName(QStringLiteral("SidebarRail"));
    rail->setFixedWidth(44);
    auto *railLayout = new QVBoxLayout(rail);
    railLayout->setContentsMargins(5, 10, 5, 10);
    railLayout->setSpacing(6);

    auto *railGroup = new QButtonGroup(card);
    railGroup->setExclusive(true);

    auto makeRailButton = [rail](const QString &icon, const QString &tip) {
        auto *button = new IconButton(rail);
        button->setIconName(icon, 18);
        button->setToolTip(tip);
        button->setCheckable(true);
        button->setFixedSize(34, 34);
        return button;
    };
    // 顶部：模板；中部：图形（默认选中）；底部：风格
    IconButton *templateRailButton = makeRailButton(QStringLiteral("template"), QStringLiteral("模板"));
    IconButton *shapesRailButton = makeRailButton(QStringLiteral("shapes"), QStringLiteral("图形"));
    IconButton *styleRailButton = makeRailButton(QStringLiteral("beautify"), QStringLiteral("风格"));
    templateRailButton->setObjectName(QStringLiteral("SidebarTemplateRailButton"));
    shapesRailButton->setObjectName(QStringLiteral("SidebarShapesRailButton"));
    styleRailButton->setObjectName(QStringLiteral("SidebarStyleRailButton"));
    railGroup->addButton(templateRailButton, 1);
    railGroup->addButton(shapesRailButton, 0);
    railGroup->addButton(styleRailButton, 2);
    shapesRailButton->setChecked(true);
    railLayout->addWidget(templateRailButton, 0, Qt::AlignHCenter);
    railLayout->addWidget(shapesRailButton, 0, Qt::AlignHCenter);
    railLayout->addWidget(styleRailButton, 0, Qt::AlignHCenter);
    railLayout->addStretch(1);
    outerLayout->addWidget(rail);

    auto *railSep = new QFrame(card);
    railSep->setFixedWidth(1);
    railSep->setStyleSheet(QStringLiteral("background: #E5E6EB; border: none;"));
    m_sidebarRailSep = railSep;
    outerLayout->addWidget(railSep);

    // ---------------- 右侧内容区（带最小内宽裁剪宿主，拖动收起无卡顿） ----------------
    auto *contentHost = new SidebarContentHost(kSidebarMinWidth - kSidebarRailWidth - 1, card);
    m_sidebarContent = contentHost;
    auto *content = new QWidget(contentHost);
    m_sidebarInner = content;
    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(0);
    contentHost->setInnerWidget(content);
    outerLayout->addWidget(contentHost, 1);

    m_sidebarStack = new QStackedWidget(content);
    contentLayout->addWidget(m_sidebarStack, 1);

    connect(railGroup, &QButtonGroup::idClicked, this, [this](int id) {
        if (m_sidebarStack)
            m_sidebarStack->setCurrentIndex(id);
        if (m_sidebarCollapsed)
            setSidebarWidth(m_sidebarExpandedWidth, true);
    });

    // ---------------- 图形库根页（顶部页签 + 子页） ----------------
    auto *libraryRoot = new QWidget(m_sidebarStack);
    auto *rootLayout = new QVBoxLayout(libraryRoot);
    rootLayout->setContentsMargins(6, 4, 0, 0);
    rootLayout->setSpacing(0);

    m_sideTabs = new NavTabBar(libraryRoot);
    m_sideTabs->setObjectName(QStringLiteral("SidebarTabs"));
    m_sideTabs->setAlignment(Qt::AlignLeft);
    m_sideTabs->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    m_sideTabs->addTab(QStringLiteral("图形库"));
    m_sideTabs->addTab(QStringLiteral("我的组件"));
    rootLayout->addWidget(m_sideTabs);

    auto *librarySubStack = new QStackedWidget(libraryRoot);
    rootLayout->addWidget(librarySubStack, 1);

    // --- 图形库子页 ---
    auto *libraryPage = new QWidget(librarySubStack);
    auto *libraryLayout = new QVBoxLayout(libraryPage);
    libraryLayout->setContentsMargins(10, 4, 10, 10);
    libraryLayout->setSpacing(8);

    // 筛选行：单色 ○ ⌄ + 搜索图标
    auto *filterRow = new QWidget(libraryPage);
    auto *filterLayout = new QHBoxLayout(filterRow);
    filterLayout->setContentsMargins(0, 0, 0, 0);
    filterLayout->setSpacing(4);

    auto *colorModeDropdown = new DropdownButton(filterRow);
    colorModeDropdown->setObjectName(QStringLiteral("ShapeColorModeDropdown"));
    colorModeDropdown->setToolTip(QStringLiteral("图形配色"));
    colorModeDropdown->setLabel(QStringLiteral("单色 ○"));
    auto *colorModeMenu = new ContextMenu(colorModeDropdown);
    colorModeMenu->addAction(QStringLiteral("单色 ○"));
    colorModeMenu->addAction(QStringLiteral("彩色 ●"));
    colorModeDropdown->setMenu(colorModeMenu, true);
    colorModeDropdown->setCurrentIndex(0);
    connect(colorModeDropdown, &DropdownButton::currentIndexChanged, this, [this](int index) {
        const bool colored = index == 1;
        if (m_recentPalette)
            m_recentPalette->setColored(colored);
        for (ShapeGroup &group : m_shapeGroups) {
            if (group.palette)
                group.palette->setColored(colored);
        }
    });
    filterLayout->addWidget(colorModeDropdown, 0, Qt::AlignVCenter);
    filterLayout->addStretch(1);

    IconButton *searchToggle = new IconButton(filterRow);
    searchToggle->setObjectName(QStringLiteral("ShapeSearchButton"));
    searchToggle->setIconName(QStringLiteral("search"), 16);
    searchToggle->setToolTip(QStringLiteral("搜索图形"));
    searchToggle->setCheckable(true);
    searchToggle->setFixedSize(28, 28);
    filterLayout->addWidget(searchToggle, 0, Qt::AlignVCenter);
    libraryLayout->addWidget(filterRow);

    // 可折叠搜索框（默认隐藏，点击放大镜展开）
    auto *searchRow = new QWidget(libraryPage);
    auto *searchRowLayout = new QHBoxLayout(searchRow);
    searchRowLayout->setContentsMargins(0, 0, 0, 0);
    searchRowLayout->setSpacing(0);
    m_search = new SearchBox(searchRow);
    m_search->setObjectName(QStringLiteral("SearchBox"));
    m_search->setPlaceholderText(QStringLiteral("搜索图形名称"));
    searchRowLayout->addWidget(m_search);
    searchRow->hide();
    libraryLayout->addWidget(searchRow);
    connect(searchToggle, &IconButton::toggled, this, [this, searchRow](bool on) {
        searchRow->setVisible(on);
        if (!m_search)
            return;
        if (on) {
            m_search->setFocus();
        } else {
            m_search->clear();
        }
    });
    connect(m_search, &QLineEdit::textChanged, this, &MainWindow::filterShapes);

    auto *scroll = new QScrollArea(libraryPage);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *scrollContent = new QWidget(scroll);
    scrollContent->setObjectName(QStringLiteral("ScrollContent"));
    auto *scrollLayout = new QVBoxLayout(scrollContent);
    scrollLayout->setContentsMargins(0, 0, 4, 0);
    scrollLayout->setSpacing(4);

    // 最近使用分组
    m_recentHeader = new QLabel(QStringLiteral("最近使用"), scrollContent);
    m_recentHeader->setObjectName(QStringLiteral("SectionHeader"));
    scrollLayout->addWidget(m_recentHeader);
    m_recentPalette = new ShapePalette({}, 5, scrollContent);
    connect(m_recentPalette, &ShapePalette::shapeActivated, this, [this](shapes::Kind kind) {
        recordRecentShape(kind);
        m_canvas->beginShapeTool(kind);
    });
    scrollLayout->addWidget(m_recentPalette);
    m_recentHeader->hide();
    m_recentPalette->hide();

    addShapeGroup(scrollLayout, QStringLiteral("基础图形"), shapes::basicGroup());
    addShapeGroup(scrollLayout, QStringLiteral("Flowchart 流程图"), shapes::flowchartGroup());

    // 更多图形分组（默认收起，由底部按钮展开）
    const QVector<shapes::Kind> moreKinds = {
        shapes::Kind::Document, shapes::Kind::Cylinder, shapes::Kind::Parallelogram,
        shapes::Kind::Arrow, shapes::Kind::Line, shapes::Kind::Polyline,
        shapes::Kind::ConnectorPoint, shapes::Kind::Text, shapes::Kind::Pentagon,
        shapes::Kind::Hexagon, shapes::Kind::Star, shapes::Kind::Triangle,
    };
    addShapeGroup(scrollLayout, QStringLiteral("更多图形"), moreKinds);
    m_moreGroupIndex = m_shapeGroups.size() - 1;
    m_shapeGroups[m_moreGroupIndex].enabled = false;
    m_shapeGroups[m_moreGroupIndex].header->hide();
    m_shapeGroups[m_moreGroupIndex].palette->hide();
    refreshRecentShapes();

    scrollLayout->addStretch(1);

    scroll->setWidget(scrollContent);
    libraryLayout->addWidget(scroll, 1);

    auto *more = new QPushButton(QStringLiteral("更多图形"), libraryPage);
    more->setObjectName(QStringLiteral("MoreShapes"));
    more->setFixedHeight(36);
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

    librarySubStack->addWidget(libraryPage);

    // --- 我的组件子页（占位） ---
    auto *myComponentsPage = new QWidget(librarySubStack);
    auto *myLayout = new QVBoxLayout(myComponentsPage);
    myLayout->setContentsMargins(18, 24, 18, 24);
    myLayout->setSpacing(8);
    myLayout->addStretch(1);
    auto *myTitle = new QLabel(QStringLiteral("暂无自定义组件"), myComponentsPage);
    myTitle->setObjectName(QStringLiteral("PanelHint"));
    myTitle->setAlignment(Qt::AlignCenter);
    myLayout->addWidget(myTitle);
    auto *myHint = new QLabel(QStringLiteral("「我的组件」功能正在规划中，敬请期待"), myComponentsPage);
    myHint->setObjectName(QStringLiteral("PanelHint"));
    myHint->setAlignment(Qt::AlignCenter);
    myHint->setWordWrap(true);
    myLayout->addWidget(myHint);
    myLayout->addStretch(1);
    librarySubStack->addWidget(myComponentsPage);

    connect(m_sideTabs, &NavTabBar::currentChanged,
            librarySubStack, &QStackedWidget::setCurrentIndex);

    // --- 模板页（左侧顶部图标） ---
    auto *templatePage = new QWidget(m_sidebarStack);
    auto *templateLayout = new QVBoxLayout(templatePage);
    templateLayout->setContentsMargins(16, 16, 16, 16);
    templateLayout->setSpacing(8);
    auto *templateTitle = new QLabel(QStringLiteral("模板"), templatePage);
    templateTitle->setObjectName(QStringLiteral("DialogTitle"));
    templateLayout->addWidget(templateTitle);
    auto *templateHint = new QLabel(QStringLiteral("选择一个内置模板，在新标签页中快速开始"), templatePage);
    templateHint->setObjectName(QStringLiteral("PanelHint"));
    templateHint->setWordWrap(true);
    templateLayout->addWidget(templateHint);
    templateLayout->addSpacing(4);

    struct BuiltinTemplateItem
    {
        const char *icon;
        const char *title;
        int index;
    };
    const BuiltinTemplateItem builtinTemplates[] = {
        {"document", "基本业务流程图", 0},
        {"template", "审批流", 1},
        {"group", "系统架构图", 2},
    };
    for (const BuiltinTemplateItem &item : builtinTemplates) {
        auto *button = new IconButton(templatePage);
        button->setIconName(QString::fromLatin1(item.icon), 16);
        button->setHorizontalPadding(8);
        button->setLabel(QString::fromUtf8(item.title));
        button->setToolTip(QString::fromUtf8(item.title));
        button->setFixedHeight(36);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        const int templateIndex = item.index;
        connect(button, &IconButton::clicked, this,
                [this, templateIndex] { applyBuiltinTemplate(templateIndex); });
        templateLayout->addWidget(button);
    }
    templateLayout->addStretch(1);

    // --- 风格页（左侧底部图标） ---
    auto *stylePage = new QWidget(m_sidebarStack);
    auto *styleLayout = new QVBoxLayout(stylePage);
    styleLayout->setContentsMargins(16, 16, 16, 16);
    styleLayout->setSpacing(8);
    auto *styleTitle = new QLabel(QStringLiteral("风格"), stylePage);
    styleTitle->setObjectName(QStringLiteral("DialogTitle"));
    styleLayout->addWidget(styleTitle);
    auto *styleHint = new QLabel(QStringLiteral("风格与主题设置将在美化功能中接入"), stylePage);
    styleHint->setObjectName(QStringLiteral("PanelHint"));
    styleHint->setWordWrap(true);
    styleLayout->addWidget(styleHint);
    styleLayout->addStretch(1);

    m_sidebarStack->addWidget(libraryRoot);
    m_sidebarStack->addWidget(templatePage);
    m_sidebarStack->addWidget(stylePage);
    m_sidebarStack->setCurrentIndex(0);

    return card;
}

void MainWindow::addShapeGroup(QVBoxLayout *layout, const QString &title,
                               const QVector<shapes::Kind> &kinds)
{
    auto *header = new QPushButton(QStringLiteral("▾  %1").arg(title), layout->parentWidget());
    header->setObjectName(QStringLiteral("ShapeSectionHeader"));
    header->setFlat(true);
    header->setCursor(Qt::PointingHandCursor);
    header->setMinimumWidth(0);
    header->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    header->setStyleSheet(QStringLiteral(
        "QPushButton{border:none;background:transparent;color:#1F2329;"
        "font-size:13px;font-weight:500;text-align:left;padding:6px 0;}"));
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
        if (auto *button = qobject_cast<QPushButton *>(g.header)) {
            button->setText((g.userCollapsed ? QStringLiteral("▸  %1")
                                             : QStringLiteral("▾  %1")).arg(baseTitle));
        }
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
    // 宽度刚好包住一列按钮，高度刚好包住 4 个按钮（属性 / 网格 / 适应窗口 / 循环动画），不再垂直拉伸
    card->setFixedSize(36, 126);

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

    m_railAnimButton = iconButton(QStringLiteral("anim"), QStringLiteral("流程图循环动画"));
    m_railAnimButton->setObjectName(QStringLiteral("CanvasAnimButton"));
    m_railAnimButton->setCheckable(true);
    connect(m_railAnimButton, &IconButton::clicked, this, [this](bool checked) {
        if (m_canvas)
            m_canvas->setFlowAnimationEnabled(checked);
        if (m_railAnimButton) {
            m_railAnimButton->setToolTip(checked ? QStringLiteral("停止循环动画")
                                                 : QStringLiteral("流程图循环动画"));
        }
    });

    layout->addWidget(m_propertyButton, 0, Qt::AlignHCenter);
    layout->addWidget(m_railGridButton, 0, Qt::AlignHCenter);
    layout->addWidget(fit, 0, Qt::AlignHCenter);
    layout->addWidget(m_railAnimButton, 0, Qt::AlignHCenter);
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

void MainWindow::positionSidebarSplitter()
{
    if (!m_sidebarSplitter || !m_sidebar || !m_canvasColumn)
        return;
    if (!m_sidebar->isVisible() || m_sidebar->width() <= 0) {
        m_sidebarSplitter->hide();
        return;
    }
    const QRect sideRect = m_sidebar->geometry();
    const int handleW = m_sidebarSplitter->width();
    // 浮于图形面板与画布接缝正中：视觉 0 间隙，同时保留 6px 拖动调宽热区
    const int x = sideRect.right() + 1 - handleW / 2;
    m_sidebarSplitter->setGeometry(x, sideRect.top(), handleW, sideRect.height());
    m_sidebarSplitter->show();
    m_sidebarSplitter->raise();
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

void MainWindow::ensureRightDrawerAnimation()
{
    if (m_rightDrawerAnim)
        return;
    m_rightDrawerAnim = new QVariantAnimation(this);
    m_rightDrawerAnim->setStartValue(0.0);
    m_rightDrawerAnim->setEndValue(1.0);
    connect(m_rightDrawerAnim, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &value) {
                const qreal t = value.toReal();
                const int startTotal = m_drawerStartPropW + m_drawerStartAiW;
                const int targetTotal = m_drawerTargetPropW + m_drawerTargetAiW;
                const int totalW = int(std::lround(startTotal + (targetTotal - startTotal) * t));

                int propW = 0;
                int aiW = 0;
                const bool switching = (m_drawerStartPropW > 0 && m_drawerTargetAiW > 0)
                                       || (m_drawerStartAiW > 0 && m_drawerTargetPropW > 0);
                if (switching) {
                    // 属性面板 ↔ AI 对话框同帧联动切换：保持右侧总宽度单调平滑过渡（240 ↔ 320），
                    // 画布边界零回弹、零 1px 抖动，同时完成双抽屉滑入/滑出
                    aiW = std::clamp(
                        int(std::lround(m_drawerStartAiW
                                        + (m_drawerTargetAiW - m_drawerStartAiW) * t)),
                        0, totalW);
                    propW = std::clamp(totalW - aiW, 0, kPropertyCardWidth);
                    aiW = std::clamp(totalW - propW, 0, kAiCardWidth);
                } else {
                    propW = std::clamp(
                        int(std::lround(m_drawerStartPropW
                                        + (m_drawerTargetPropW - m_drawerStartPropW) * t)),
                        0, kPropertyCardWidth);
                    aiW = std::clamp(
                        int(std::lround(m_drawerStartAiW
                                        + (m_drawerTargetAiW - m_drawerStartAiW) * t)),
                        0, kAiCardWidth);
                }
                applyRightDrawerWidths(propW, aiW, false);
            });
    connect(m_rightDrawerAnim, &QVariantAnimation::finished, this, [this] {
        applyRightDrawerWidths(m_drawerTargetPropW, m_drawerTargetAiW, true);
        positionFloatingTools();
        if (m_aiDrawerOpen && m_aiDrawerPanel)
            m_aiDrawerPanel->focusInput();
    });
}

void MainWindow::applyRightDrawerWidths(int propW, int aiW, bool finished)
{
    if (m_propertyDrawer) {
        m_drawerWidth = propW;
        if (propW > 0) {
            if (m_propertyDrawer->isHidden())
                m_propertyDrawer->show();
            if (m_propertyDrawer->width() != propW || m_propertyDrawer->maximumWidth() != propW)
                m_propertyDrawer->setFixedWidth(propW);
            positionDrawerCard();
        } else {
            if (m_propertyDrawer->width() != 0 || m_propertyDrawer->maximumWidth() != 0)
                m_propertyDrawer->setFixedWidth(0);
            if (finished)
                m_propertyDrawer->hide();
        }
    }
    if (m_aiDrawer) {
        m_aiDrawerWidth = aiW;
        if (aiW > 0) {
            if (m_aiDrawer->isHidden()) {
                m_aiDrawer->show();
                m_aiDrawer->raise();
            }
            if (m_aiDrawer->width() != aiW || m_aiDrawer->maximumWidth() != aiW)
                m_aiDrawer->setFixedWidth(aiW);
            positionAiDrawerCard();
        } else {
            if (m_aiDrawer->width() != 0 || m_aiDrawer->maximumWidth() != 0)
                m_aiDrawer->setFixedWidth(0);
            if (finished)
                m_aiDrawer->hide();
        }
    }
}

void MainWindow::transitionRightDrawers(bool propertyOpen, bool aiOpen, bool animate)
{
    if (propertyOpen && aiOpen)
        propertyOpen = false;

    m_propertyDrawerOpen = propertyOpen;
    m_aiDrawerOpen = aiOpen;

    if (m_propertyButton && m_propertyButton->isChecked() != propertyOpen) {
        const QSignalBlocker blocker(m_propertyButton);
        m_propertyButton->setChecked(propertyOpen);
    }

    const int targetPropW = (propertyOpen && m_propertyDrawer) ? kPropertyCardWidth : 0;
    const int targetAiW = (aiOpen && m_aiDrawer) ? kAiCardWidth : 0;

    if (m_rightDrawerAnim)
        m_rightDrawerAnim->stop();

    if (aiOpen && m_aiDrawerPanel)
        m_aiDrawerPanel->reloadHistory();

    if (!animate) {
        m_drawerStartPropW = targetPropW;
        m_drawerTargetPropW = targetPropW;
        m_drawerStartAiW = targetAiW;
        m_drawerTargetAiW = targetAiW;
        applyRightDrawerWidths(targetPropW, targetAiW, true);
        if (aiOpen && m_aiDrawerPanel)
            m_aiDrawerPanel->focusInput();
        positionFloatingTools();
        return;
    }

    if (m_drawerWidth == targetPropW && m_aiDrawerWidth == targetAiW) {
        applyRightDrawerWidths(targetPropW, targetAiW, true);
        if (aiOpen && m_aiDrawerPanel)
            m_aiDrawerPanel->focusInput();
        return;
    }

    ensureRightDrawerAnimation();
    m_drawerStartPropW = m_drawerWidth;
    m_drawerTargetPropW = targetPropW;
    m_drawerStartAiW = m_aiDrawerWidth;
    m_drawerTargetAiW = targetAiW;

    if (m_propertyDrawer && (m_drawerStartPropW > 0 || m_drawerTargetPropW > 0)) {
        m_propertyDrawer->setFixedWidth(m_drawerStartPropW);
        m_propertyDrawer->show();
        positionDrawerCard();
    }
    if (m_aiDrawer && (m_drawerStartAiW > 0 || m_drawerTargetAiW > 0)) {
        m_aiDrawer->setFixedWidth(m_drawerStartAiW);
        m_aiDrawer->show();
        m_aiDrawer->raise();
        positionAiDrawerCard();
    }

    const bool switching = (m_drawerStartPropW > 0 && m_drawerTargetAiW > 0)
                           || (m_drawerStartAiW > 0 && m_drawerTargetPropW > 0);
    QEasingCurve curve(QEasingCurve::BezierSpline);
    if (switching)
        curve.addCubicBezierSegment(QPointF(0.25, 0.90), QPointF(0.30, 1.0), QPointF(1.0, 1.0));
    else
        curve.addCubicBezierSegment(QPointF(0.22, 1.0), QPointF(0.36, 1.0), QPointF(1.0, 1.0));

    m_rightDrawerAnim->setDuration(switching ? 260 : 240);
    m_rightDrawerAnim->setEasingCurve(curve);
    m_rightDrawerAnim->setStartValue(0.0);
    m_rightDrawerAnim->setEndValue(1.0);
    m_rightDrawerAnim->start();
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

    ensureRightDrawerAnimation();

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
    const int cardH = std::max(0, m_propertyDrawer->height());
    // 卡片左缘对齐抽屉左缘（x = 0）：展开/收起时整张卡片从窗口右缘丝滑滑入/滑出，不裁剪标题区
    m_propertyPanelCard->setGeometry(0, 0, kPropertyCardWidth, cardH);
    m_propertyPanelCard->show();
}

void MainWindow::buildAiDock()
{
    // AI 对话框作为右侧抽屉内容卡片，由 m_aiDrawer 裁剪动画滑出，交互方式与属性面板一致
    auto *card = new Card(m_aiDrawer ? m_aiDrawer : this);
    card->setFillColor(QColor(0xF5, 0xF5, 0xF5));
    card->setRadius(6);
    card->setFixedWidth(kAiCardWidth);
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(1, 1, 1, 1);
    layout->setSpacing(0);

    m_aiDrawerPanel = new AiAssistantPanel(card, true);
    m_aiDrawerPanel->setObjectName(QStringLiteral("AiDrawerPanel"));
    m_aiDrawerPanel->setCanvasContextProvider(
        [this]() { return m_canvas ? m_canvas->aiCanvasContextJson() : QString(); });
    connect(m_aiDrawerPanel, &AiAssistantPanel::closeRequested, this,
            [this] { setAiDrawerOpen(false, true); });
    connect(m_aiDrawerPanel, &AiAssistantPanel::flowchartInsertRequested, this,
            &MainWindow::insertAiFlowchart);
    connect(m_aiDrawerPanel, &AiAssistantPanel::aiDrawingRequested, this,
            &MainWindow::applyAiDrawingToCurrentCanvas);
    layout->addWidget(m_aiDrawerPanel, 1);
    m_aiDrawerCard = card;

    ensureRightDrawerAnimation();

    if (m_aiDrawer) {
        m_aiDrawer->show();
        m_aiDrawer->raise();
        positionAiDrawerCard();
    }
    setAiDrawerOpen(false, false);
}

void MainWindow::positionAiDrawerCard()
{
    if (!m_aiDrawerCard || !m_aiDrawer)
        return;
    const int cardH = std::max(0, m_aiDrawer->height());
    // 卡片左缘对齐抽屉左缘（x = 0），与属性面板一致实现从右缘整卡滑入/滑出
    m_aiDrawerCard->setGeometry(0, 0, kAiCardWidth, cardH);
    m_aiDrawerCard->show();
}

void MainWindow::setAiDrawerOpen(bool open, bool animate)
{
    if (!m_aiDrawer)
        return;
    if (open)
        transitionRightDrawers(false, true, animate);
    else
        transitionRightDrawers(m_propertyDrawerOpen, false, animate);
}

void MainWindow::setPropertyDrawerOpen(bool open, bool animate)
{
    if (!m_propertyDrawer)
        return;
    if (open)
        transitionRightDrawers(true, false, animate);
    else
        transitionRightDrawers(false, m_aiDrawerOpen, animate);
}

// ---------------------------------------------------------------- 状态栏

void MainWindow::buildStatusBar()
{
    // 状态栏左侧：页面列表图标 + 页面页签 + 新建页面
    m_statusPageTabs = new QWidget(this);
    auto *pageTabsLayout = new QHBoxLayout(m_statusPageTabs);
    pageTabsLayout->setContentsMargins(10, 0, 8, 0);
    pageTabsLayout->setSpacing(2);

    const auto makeStatusSeparator = [](QWidget *parent) {
        auto *line = new QFrame(parent);
        line->setFixedSize(1, 14);
        line->setStyleSheet(QStringLiteral("background: #E5E6EB; border: none;"));
        return line;
    };

    IconButton *pageListButton = new IconButton(m_statusPageTabs);
    pageListButton->setObjectName(QStringLiteral("StatusPageListButton"));
    pageListButton->setIconName(QStringLiteral("layers"), 16);
    pageListButton->setToolTip(QStringLiteral("画布列表"));
    connect(pageListButton, &IconButton::clicked, this, [this, pageListButton] {
        if (!m_canvas)
            return;
        ContextMenu menu(this);
        const int current = m_canvas->currentPage();
        for (int i = 0; i < m_canvas->pageCount(); ++i) {
            QAction *action = menu.addAction(
                QIcon(svgicons::pixmap(QStringLiteral("document"), 14,
                                       i == current ? svgicons::activeColor()
                                                    : svgicons::normalColor())),
                QStringLiteral("画布%1").arg(i + 1));
            if (i == current) {
                QFont f = action->font();
                f.setBold(true);
                action->setFont(f);
            }
            connect(action, &QAction::triggered, this, [this, i] {
                if (m_canvas)
                    m_canvas->setCurrentPage(i);
            });
        }
        menu.addSeparator();
        QAction *add = menu.addAction(QStringLiteral("新建画布"));
        connect(add, &QAction::triggered, this, [this] {
            if (m_canvas)
                m_canvas->addPage();
        });
        menu.exec(pageListButton->mapToGlobal(QPoint(0, 0)));
    });
    pageTabsLayout->addWidget(pageListButton, 0, Qt::AlignVCenter);
    pageTabsLayout->addWidget(makeStatusSeparator(m_statusPageTabs), 0, Qt::AlignVCenter);

    m_pageTabs = new QTabBar(m_statusPageTabs);
    m_pageTabs->setObjectName(QStringLiteral("PageTabs"));
    m_pageTabs->setDrawBase(false);
    m_pageTabs->setExpanding(false);
    m_pageTabs->setUsesScrollButtons(true);
    m_pageTabs->setFocusPolicy(Qt::NoFocus);
    m_pageTabs->setFixedHeight(26);
    pageTabsLayout->addWidget(m_pageTabs, 0, Qt::AlignVCenter);
    pageTabsLayout->addWidget(makeStatusSeparator(m_statusPageTabs), 0, Qt::AlignVCenter);

    IconButton *addPageButton = new IconButton(m_statusPageTabs);
    addPageButton->setObjectName(QStringLiteral("StatusAddPageButton"));
    addPageButton->setIconName(QStringLiteral("plus"), 15);
    addPageButton->setToolTip(QStringLiteral("新建画布"));
    pageTabsLayout->addWidget(addPageButton, 0, Qt::AlignVCenter);
    statusBar()->addWidget(m_statusPageTabs);

    connect(addPageButton, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->addPage();
    });
    connect(m_pageTabs, &QTabBar::currentChanged, this, [this](int index) {
        if (m_canvas && index >= 0 && index != m_canvas->currentPage())
            m_canvas->setCurrentPage(index);
    });
    m_pageTabs->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_pageTabs, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        if (!m_canvas)
            return;
        const int tab = m_pageTabs->tabAt(pos);
        ContextMenu menu(this);
        QAction *add = menu.addAction(QStringLiteral("新建画布"));
        QAction *duplicate = nullptr;
        QAction *moveLeft = nullptr;
        QAction *moveRight = nullptr;
        QAction *remove = nullptr;
        if (tab >= 0) {
            menu.addSeparator();
            duplicate = menu.addAction(QStringLiteral("复制画布"));
            moveLeft = menu.addAction(QStringLiteral("左移"));
            moveLeft->setEnabled(tab > 0);
            moveRight = menu.addAction(QStringLiteral("右移"));
            moveRight->setEnabled(tab < m_canvas->pageCount() - 1);
            remove = menu.addAction(QStringLiteral("删除画布"));
            remove->setEnabled(m_canvas->pageCount() > 1);
        }
        QAction *chosen = menu.exec(m_pageTabs->mapToGlobal(pos));
        if (!chosen)
            return;
        if (chosen == add)
            m_canvas->addPage();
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

    m_hintLabel = new QLabel(this);
    m_hintLabel->setObjectName(QStringLiteral("Hint"));
    m_hintLabel->setStyleSheet(QStringLiteral("color: #3668D8; font-size: 12px;"));
    m_hintLabel->hide();
    statusBar()->addWidget(m_hintLabel, 1);

    m_hintTimer = new QTimer(this);
    m_hintTimer->setSingleShot(true);
    m_hintTimer->setInterval(2600);
    connect(m_hintTimer, &QTimer::timeout, m_hintLabel, &QWidget::hide);

    // 状态栏右侧：字数/图形数 + 适应窗口 + 缩放控件
    auto *rightBox = new QWidget(this);
    auto *rightLayout = new QHBoxLayout(rightBox);
    rightLayout->setContentsMargins(0, 0, 14, 0);
    rightLayout->setSpacing(8);

    m_statChars = new QLabel(QStringLiteral("字数: 0"), rightBox);
    m_statChars->setObjectName(QStringLiteral("Stat"));
    m_statShapes = new QLabel(QStringLiteral("图形数: 0"), rightBox);
    m_statShapes->setObjectName(QStringLiteral("Stat"));
    rightLayout->addWidget(m_statChars, 0, Qt::AlignVCenter);
    rightLayout->addSpacing(8);
    rightLayout->addWidget(m_statShapes, 0, Qt::AlignVCenter);
    rightLayout->addSpacing(8);

    IconButton *fitButton = new IconButton(rightBox);
    fitButton->setObjectName(QStringLiteral("StatusFitButton"));
    fitButton->setIconName(QStringLiteral("fit"), 16);
    fitButton->setToolTip(QStringLiteral("适应窗口"));
    connect(fitButton, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->fitToWindow();
    });
    rightLayout->addWidget(fitButton, 0, Qt::AlignVCenter);
    rightLayout->addWidget(makeStatusSeparator(rightBox), 0, Qt::AlignVCenter);

    auto *zoomBox = new QWidget(rightBox);
    auto *zoomLayout = new QHBoxLayout(zoomBox);
    zoomLayout->setContentsMargins(0, 0, 0, 0);
    zoomLayout->setSpacing(4);

    auto *minus = new IconButton(zoomBox);
    minus->setObjectName(QStringLiteral("StatusZoomOutButton"));
    minus->setIconName(QStringLiteral("minus"), 14);
    minus->setToolTip(QStringLiteral("缩小"));
    minus->setFixedSize(26, 26);

    auto *plus = new IconButton(zoomBox);
    plus->setObjectName(QStringLiteral("StatusZoomInButton"));
    plus->setIconName(QStringLiteral("plus"), 14);
    plus->setToolTip(QStringLiteral("放大"));
    plus->setFixedSize(26, 26);

    m_zoomSlider = new QSlider(Qt::Horizontal, zoomBox);
    m_zoomSlider->setRange(10, 400);
    m_zoomSlider->setFixedWidth(140);
    m_zoomSlider->setValue(100);

    m_zoomLabel = new QLabel(QStringLiteral("100%"), zoomBox);
    m_zoomLabel->setObjectName(QStringLiteral("ZoomValue"));
    m_zoomLabel->setFixedWidth(44);
    m_zoomLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    zoomLayout->addWidget(minus, 0, Qt::AlignVCenter);
    zoomLayout->addWidget(m_zoomSlider, 0, Qt::AlignVCenter);
    zoomLayout->addWidget(plus, 0, Qt::AlignVCenter);
    zoomLayout->addWidget(m_zoomLabel, 0, Qt::AlignVCenter);
    rightLayout->addWidget(zoomBox, 0, Qt::AlignVCenter);

    statusBar()->addPermanentWidget(rightBox);
    m_statusZoomBox = rightBox;

    connect(minus, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->zoomOut();
    });
    connect(plus, &IconButton::clicked, this, [this] {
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
    m_docTabs->setTabIcon(index, QIcon(svgicons::pixmap(QStringLiteral("tab-document"), 15,
                                                        Qt::white)));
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
    Canvas *previousCanvas = m_canvas;
    m_canvas = isHome ? nullptr : entry.canvas;
    // 循环动画仅作用于当前画布：切走时停止旧画布计时器，切回/新文档时按按钮状态同步
    if (previousCanvas && previousCanvas != m_canvas)
        previousCanvas->setFlowAnimationEnabled(false);
    if (m_canvas)
        m_canvas->setFlowAnimationEnabled(m_railAnimButton && m_railAnimButton->isChecked());
    if (!isHome && m_aiDrawerPanel && m_aiDrawerCanvas != m_canvas) {
        m_aiDrawerCanvas = m_canvas;
        m_aiDrawerPanel->resetCanvasSession();
    }
    if (m_canvasStack && entry.page)
        m_canvasStack->setCurrentWidget(entry.page);
    if (m_propertyPanel)
        m_propertyPanel->setCanvas(m_canvas);

    if (isHome) {
        if (m_propertyDrawer && !m_propertyDrawer->isHidden())
            setPropertyDrawerOpen(false, false);
        if (m_aiDrawerOpen || (m_aiDrawer && !m_aiDrawer->isHidden()))
            setAiDrawerOpen(false, false);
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
    if (m_sidebarSplitter) {
        m_sidebarSplitter->setVisible(!isHome);
        m_sidebarSplitter->setEnabled(!isHome);
        if (!isHome)
            QTimer::singleShot(0, this, &MainWindow::positionSidebarSplitter);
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
        m_contentGrid->setContentsMargins(isHome ? 0 : 8, 0, isHome ? 0 : 12, 0);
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
        connect(m_homePage, &HomePage::aiFlowchartInsertRequested, this,
                &MainWindow::insertAiFlowchart);
    }
    TabEntry entry;
    entry.type = TabEntry::Type::Home;
    entry.page = m_homePage;
    m_tabEntries.prepend(entry);
    if (m_docTabs) {
        m_docTabs->insertTab(0, QStringLiteral("首页"));
        m_docTabs->setTabClosable(0, false);
        m_docTabs->setTabIcon(0, QIcon(svgicons::pixmap(QStringLiteral("tab-home"), 15,
                                                        Qt::white)));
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

    Canvas *target = nullptr;
    if (index >= 0 && index < m_tabEntries.size()
        && m_tabEntries.at(index).type == TabEntry::Type::Document) {
        target = m_tabEntries.at(index).canvas;
    }
    const bool isDoc = target != nullptr;
    const QString targetPath = isDoc ? target->filePath() : QString();
    const bool hasFile = isDoc && !targetPath.isEmpty();

    QAction *rename = menu.addAction(QStringLiteral("重命名…"));
    QAction *openLocation = menu.addAction(QStringLiteral("打开文件位置"));
    QAction *copyPath = menu.addAction(QStringLiteral("复制文件路径"));
    rename->setEnabled(isDoc);
    openLocation->setEnabled(hasFile);
    copyPath->setEnabled(hasFile);
    menu.addSeparator();

    QAction *save = menu.addAction(QStringLiteral("保存"));
    QAction *saveAs = menu.addAction(QStringLiteral("另存为…"));
    save->setEnabled(isDoc);
    saveAs->setEnabled(isDoc);
    menu.addSeparator();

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

    if (chosen == rename) {
        if (!target)
            return;
        if (index >= 0 && index != m_activeTab)
            activateTab(index);
        if (!hasFile) {
            // 未保存文档先走另存为，保存后即可对文件重命名
            saveDocumentAs();
            return;
        }
        const QFileInfo info(targetPath);
        bool ok = false;
        QString newName = Dialog::inputText(this, QStringLiteral("重命名文件"),
                                            QStringLiteral("新文件名："),
                                            info.fileName(), &ok);
        if (!ok)
            return;
        newName = newName.trimmed();
        if (newName.isEmpty() || newName == QLatin1String(".")
            || newName == QLatin1String("..")) {
            return;
        }
        if (newName.contains(QLatin1Char('/')) || newName.contains(QLatin1Char('\\'))) {
            Dialog::warning(this, QStringLiteral("重命名失败"),
                            QStringLiteral("文件名不能包含路径分隔符。"));
            return;
        }
        // 保留原扩展名（用户只输入文件主名时自动补全）
        if (!info.suffix().isEmpty() && QFileInfo(newName).suffix().isEmpty())
            newName += QLatin1Char('.') + info.suffix();
        const QString oldPath = info.absoluteFilePath();
        const QString newPath = info.absolutePath() + QLatin1Char('/') + newName;
        if (newPath == oldPath)
            return;
        if (QFile::exists(newPath)) {
            Dialog::warning(this, QStringLiteral("重命名失败"),
                            QStringLiteral("同目录下已存在同名文件：%1").arg(newName));
            return;
        }
        if (!QFile::rename(oldPath, newPath)) {
            Dialog::error(this, QStringLiteral("重命名失败"),
                          QStringLiteral("无法重命名文件，请检查文件权限或是否被占用。"));
            return;
        }
        {
            QSettings settings;
            QStringList files = settings.value(QStringLiteral("recentFiles")).toStringList();
            files.removeAll(oldPath);
            files.removeAll(targetPath);
            settings.setValue(QStringLiteral("recentFiles"), files);
        }
        target->setFilePath(newPath);
        addRecentFile(newPath);
        updateTabLabel(target);
        if (target == m_canvas)
            updateWindowTitle();
        showTodo(QStringLiteral("已重命名为 %1").arg(newName));
        return;
    }

    if (chosen == openLocation) {
        if (!hasFile)
            return;
        if (!QFile::exists(targetPath)) {
            Dialog::warning(this, QStringLiteral("文件不存在"),
                            QStringLiteral("文件已被移动或删除：\n%1").arg(targetPath));
            return;
        }
        revealFileInFileManager(targetPath);
        return;
    }

    if (chosen == copyPath) {
        if (!hasFile)
            return;
        QApplication::clipboard()->setText(targetPath);
        showTodo(QStringLiteral("已复制文件路径"));
        return;
    }

    if (chosen == save || chosen == saveAs) {
        if (index >= 0 && index != m_activeTab)
            activateTab(index);
        if (chosen == save)
            saveDocument();
        else
            saveDocumentAs();
        return;
    }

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

void MainWindow::promptAiGenerateFlowchart()
{
    // 文档视图下点击顶部 AI 页签按钮：从画布右侧弹出 AI 对话框抽屉
    if (!m_canvas) {
        newBlankDocument();
        if (!m_canvas)
            return;
    }
    setAiDrawerOpen(true, true);
}

void MainWindow::insertAiFlowchart(const QString &sourceText)
{
    flowchart::Spec spec;
    QString error;
    if (!flowchart::parseSpec(sourceText, &spec, &error)) {
        Dialog::warning(this, QStringLiteral("无法插入流程图"),
                        error.isEmpty() ? QStringLiteral("未找到可用的流程图数据") : error);
        return;
    }
    // 若当前处于文档画布（从右侧 AI 抽屉插入）则直接插入当前页，否则（首页 AI 面板）新建文档标签
    Canvas *canvas = m_canvas;
    bool createdNewTab = false;
    if (!canvas) {
        canvas = createDocumentTab(true);
        createdNewTab = true;
    }
    if (!canvas)
        return;
    if (!canvas->insertFlowchart(spec, &error)) {
        if (createdNewTab) {
            const int index = indexOfCanvas(canvas);
            if (index >= 0) {
                activateTab(index);
                closeTabAt(index);
            }
        }
        Dialog::warning(this, QStringLiteral("无法插入流程图"),
                        error.isEmpty() ? QStringLiteral("插入流程图失败") : error);
        return;
    }
    canvas->fitToWindow();
    updateTabLabel(canvas);
    updateWindowTitle();
    showTodo(QStringLiteral("AI 流程图已生成：%1 个节点").arg(spec.nodes.size()));
}

void MainWindow::applyAiDrawingToCurrentCanvas(const QString &sourceText)
{
    if (!m_canvas) {
        showTodo(QStringLiteral("当前没有打开的文档画布"));
        return;
    }
    aiactions::Plan plan;
    QString error;
    if (aiactions::parsePlan(sourceText, &plan, &error)) {
        // 破坏性操作（清空画布 / 删除已有图元）执行前二次确认，避免模型输出误删已有内容
        const aiactions::Destruction risk = m_canvas->assessAiDestruction(plan);
        if (risk.destructive()) {
            QStringList parts;
            if (risk.clearsCanvas)
                parts << QStringLiteral("清空当前画布的全部内容");
            if (risk.deletedShapes > 0)
                parts << QStringLiteral("删除 %1 个已有图形（其关联连线一并删除）").arg(risk.deletedShapes);
            if (risk.deletedConnectors > 0)
                parts << QStringLiteral("删除 %1 条已有连线").arg(risk.deletedConnectors);
            const QString message =
                QStringLiteral("AI 请求执行以下破坏性操作：\n\n• %1\n\n是否继续执行？（执行后仍可用 Ctrl+Z 撤销）")
                    .arg(parts.join(QStringLiteral("\n• ")));
            if (!Dialog::confirm(this, QStringLiteral("确认 AI 画布操作"), message,
                                 QStringLiteral("继续执行"), QStringLiteral("取消"))) {
                showTodo(QStringLiteral("已取消 AI 画布操作"));
                return;
            }
        }
        bool structural = false;
        for (const aiactions::Action &action : plan.actions) {
            if (action.op == aiactions::Op::AddShape || action.op == aiactions::Op::AddConnector
                || action.op == aiactions::Op::Clear) {
                structural = true;
                break;
            }
        }
        if (!m_canvas->applyAiActions(plan, &error, true)) {
            showTodo(QStringLiteral("AI 画布指令失败：%1")
                         .arg(error.isEmpty() ? QStringLiteral("无法执行") : error.left(48)));
            return;
        }
        if (structural) {
            m_canvas->fitToWindow();
            updateTabLabel(m_canvas);
            updateWindowTitle();
        }
        showTodo(QStringLiteral("AI 已更新当前画布：%1 项操作").arg(plan.actions.size()));
        return;
    }
    flowchart::Spec spec;
    if (flowchart::parseSpec(sourceText, &spec, &error)) {
        if (!m_canvas->insertFlowchart(spec, &error, true)) {
            showTodo(QStringLiteral("AI 流程图失败：%1")
                         .arg(error.isEmpty() ? QStringLiteral("无法插入") : error.left(48)));
            return;
        }
        m_canvas->fitToWindow();
        updateTabLabel(m_canvas);
        updateWindowTitle();
        showTodo(QStringLiteral("AI 流程图已生成：%1 个节点").arg(spec.nodes.size()));
    }
    // 模型只是回答问题、没有可执行 JSON 时不改动画布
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
    if (m_canvas && m_canvas->selectedConnector() && m_connectorRouteDropdown) {
        const int route = std::clamp(m_canvas->selectedConnector()->route, 0, 2);
        if (m_connectorRouteDropdown->currentIndex() != route) {
            const QSignalBlocker blocker(m_connectorRouteDropdown);
            m_connectorRouteDropdown->setCurrentIndex(route);
        }
    }
}

void MainWindow::setRibbonVisible(bool visible, bool persist)
{
    if (m_ribbonHolder)
        m_ribbonHolder->setVisible(visible);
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

    if (m_zoomCombo)
        m_zoomCombo->setToolTip(QStringLiteral("缩放：%1%").arg(percent));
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
    const int count = m_canvas->pageCount();
    for (int i = 0; i < count; ++i)
        m_pageTabs->addTab(QStringLiteral("画布%1").arg(i + 1));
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

void MainWindow::exportGif()
{
    if (!m_canvas)
        return;

    Dialog dialog(this);
    dialog.setTitle(QStringLiteral("导出 GIF"));
    dialog.setMinimumWidth(380);
    auto *form = new QFormLayout;
    form->setContentsMargins(0, 0, 0, 0);
    form->setSpacing(10);

    auto *scaleCombo = new QComboBox(&dialog);
    scaleCombo->addItem(QStringLiteral("1x"), 1);
    scaleCombo->addItem(QStringLiteral("2x"), 2);
    scaleCombo->addItem(QStringLiteral("3x"), 3);
    scaleCombo->setCurrentIndex(0);
    form->addRow(QStringLiteral("倍率"), scaleCombo);

    auto *hint = new QLabel(QStringLiteral("导出当前页面 1.8 秒循环动画（30 帧，绿色粒子沿连接线流动）"),
                            &dialog);
    hint->setWordWrap(true);
    form->addRow(hint);
    dialog.contentLayout()->addLayout(form);
    dialog.addButton(QStringLiteral("取消"), Dialog::ButtonRole::Secondary);
    dialog.addButton(QStringLiteral("确定"), Dialog::ButtonRole::Primary);
    if (dialog.exec() != QDialog::Accepted)
        return;

    const int scale = scaleCombo->currentData().toInt();
    QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出 GIF"), suggestedExportPath(QStringLiteral("gif")),
        QStringLiteral("GIF 动图 (*.gif)"));
    if (path.isEmpty())
        return;
    if (!path.endsWith(QStringLiteral(".gif"), Qt::CaseInsensitive))
        path += QStringLiteral(".gif");

    QApplication::setOverrideCursor(Qt::WaitCursor);
    QString error;
    const bool ok = GifExporter::exportGif(m_canvas->page(), path, scale, 30, 60, &error);
    QApplication::restoreOverrideCursor();
    if (!ok) {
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
    m_closeToTrayAction->setChecked(
        QSettings().value(QStringLiteral("closeToTray"), true).toBool());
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

void MainWindow::syncTextUi()
{
    ShapeItem *shape = m_canvas ? m_canvas->singleSelectedShape() : nullptr;
    if (!shape)
        return;

    const ShapeStyle &style = shape->style;

    if (m_fontCombo) {
        QString fam = style.textFont.family();
        int idx = m_fontCombo->findText(fam);
        if (idx < 0 && (fam == QStringLiteral("Microsoft YaHei UI")
                        || fam == QStringLiteral("Microsoft YaHei"))) {
            idx = m_fontCombo->findText(QStringLiteral("微软雅黑"));
        }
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
    if (m_alignDropdown) {
        const int align = style.textAlign & Qt::AlignHorizontal_Mask;
        int idx = 1;
        if (align == Qt::AlignLeft)
            idx = 0;
        else if (align == Qt::AlignRight)
            idx = 2;
        const QSignalBlocker blocker(m_alignDropdown);
        m_alignDropdown->setCurrentIndex(idx);
    }
}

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
