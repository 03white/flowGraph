#pragma once
#include "MainWindow.h"
#ifdef Q_OS_MACOS
#include "ui/component/window/MacWindowObserver.h"
#endif

#include "HomePage.h"
#include "ui/view/AiAssistantPage.h"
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
#include "app/controllers/SettingsController.h"
#include "app/controllers/DocumentController.h"
#include "app/controllers/LoginController.h"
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

