#include "CanvasCommon.h"

Canvas::Canvas(QWidget *parent)
    : QAbstractScrollArea(parent)
{
    setObjectName(QStringLiteral("EditorCanvas"));
    setAttribute(Qt::WA_StyledBackground, true);
    setFrameShape(QFrame::NoFrame);
    setFocusPolicy(Qt::StrongFocus);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);

    m_textFont = font();
    m_textFont.setPixelSize(m_textSize);

    viewport()->setAutoFillBackground(false);
    viewport()->setMouseTracking(true);
    viewport()->setCursor(Qt::ArrowCursor);
    setAcceptDrops(true);
    viewport()->setAcceptDrops(true);
    viewport()->installEventFilter(this);

    auto syncFromScrollBars = [this] {
        if (m_updatingScrollBars)
            return;
        if (m_editingItem)
            commitTextEditing();
        m_viewOffset = QPointF(-(m_scrollOrigin.x() + horizontalScrollBar()->value()),
                               -(m_scrollOrigin.y() + verticalScrollBar()->value()));
        viewport()->update();
    };
    connect(horizontalScrollBar(), &QScrollBar::valueChanged, this, syncFromScrollBars);
    connect(verticalScrollBar(), &QScrollBar::valueChanged, this, syncFromScrollBars);
    connect(horizontalScrollBar(), &QScrollBar::sliderReleased, this, [this] { updateScrollBars(); });
    connect(verticalScrollBar(), &QScrollBar::sliderReleased, this, [this] { updateScrollBars(); });

    connect(&m_stack, &CommandStack::stateChanged, this, [this] {
        emit undoAvailable(m_stack.canUndo());
        emit redoAvailable(m_stack.canRedo());
        if (!m_suppressModified && (m_stack.canUndo() || m_stack.canRedo()))
            setModified(true);
    });

    m_aiRevealTimer = new QTimer(this);
    m_aiRevealTimer->setInterval(16);
    connect(m_aiRevealTimer, &QTimer::timeout, this, [this] {
        if (!m_aiRevealClock.isValid()) {
            m_aiRevealTimer->stop();
            return;
        }
        if (m_aiRevealClock.elapsed() >= m_aiRevealEndMs) {
            clearAiReveal();
            return;
        }
        viewport()->update();
    });

    m_flowAnimTimer = new QTimer(this);
    m_flowAnimTimer->setInterval(16);
    connect(m_flowAnimTimer, &QTimer::timeout, this, [this] { viewport()->update(); });

    updateScrollBars();
}

Canvas::~Canvas()
{
    // 成员析构顺序：页面先于命令栈，且接收方可能已销毁，先静音
    m_stack.blockSignals(true);
    if (m_textEditor)
        m_textEditor->hide();
    qDeleteAll(m_clipboard);
    m_clipboard.clear();
    qDeleteAll(m_clipboardConnectors);
    m_clipboardConnectors.clear();
}

// ---------------------------------------------------------------- 页面设置

void Canvas::setPageSetup(const QSizeF &size, const QColor &background, double gridSize,
                          bool gridVisible, bool snapToGrid)
{
    PageSetupSnapshot before = capturePageSetup(&page());
    PageSetupSnapshot after = before;
    after.size = QSizeF(std::clamp(size.width(), 100.0, 10000.0),
                        std::clamp(size.height(), 100.0, 10000.0));
    after.background = background;
    after.gridSize = std::clamp(gridSize, 2.0, 500.0);
    after.gridVisible = gridVisible;
    after.snapToGrid = snapToGrid;

    if (std::abs(before.size.width() - after.size.width()) < 1e-6
        && std::abs(before.size.height() - after.size.height()) < 1e-6
        && before.background == after.background && before.gridVisible == after.gridVisible
        && before.snapToGrid == after.snapToGrid
        && std::abs(before.gridSize - after.gridSize) < 1e-6)
        return;

    m_stack.push(new PageSetupCommand(&m_doc, m_doc.currentIndex(), before, after));
    updateScrollBars();
    viewport()->update();
    notifyInspector();
}

void Canvas::setPageSize(const QSizeF &size)
{
    setPageSetup(size, page().background, page().gridSize, page().gridVisible,
                 page().snapToGrid);
}

void Canvas::resetPageSize(const QSizeF &size)
{
    if (m_doc.pageCount() != 1)
        return;
    page().size = QSizeF(std::clamp(size.width(), 100.0, 10000.0),
                         std::clamp(size.height(), 100.0, 10000.0));
    m_suppressModified = true;
    m_stack.clear();
    m_suppressModified = false;
    setModified(false);
    updateScrollBars();
    viewport()->update();
    notifyInspector();
    emit pagesChanged();
}

void Canvas::setPageBackground(const QColor &color)
{
    setPageSetup(page().size, color, page().gridSize, page().gridVisible, page().snapToGrid);
}

void Canvas::setGridSize(double worldUnits)
{
    setPageSetup(page().size, page().background, worldUnits, page().gridVisible,
                 page().snapToGrid);
}

void Canvas::setGridVisible(bool visible)
{
    setPageSetup(page().size, page().background, page().gridSize, visible, page().snapToGrid);
}

void Canvas::setFlowAnimationEnabled(bool enabled)
{
    if (m_flowAnimEnabled == enabled)
        return;
    m_flowAnimEnabled = enabled;
    if (enabled) {
        m_flowAnimClock.restart();
        if (m_flowAnimTimer)
            m_flowAnimTimer->start();
    } else {
        if (m_flowAnimTimer)
            m_flowAnimTimer->stop();
        m_flowAnimClock.invalidate();
    }
    viewport()->update();
}

void Canvas::setSnapToGrid(bool on)
{
    setPageSetup(page().size, page().background, page().gridSize, page().gridVisible, on);
}

// ---------------------------------------------------------------- 坐标与滚动

ViewTransform Canvas::viewTransform() const
{
    ViewTransform vt;
    vt.zoom = m_zoom;
    vt.offset = m_viewOffset;
    return vt;
}

QRectF Canvas::pageRectInView() const
{
    const ViewTransform vt = viewTransform();
    const QPointF topLeft = vt.mapToView(QPointF(0, 0));
    return QRectF(topLeft, page().size * m_zoom);
}

void Canvas::updateScrollBars()
{
    const QSize vp = viewport()->size();
    if (vp.isEmpty())
        return;

    // 无限画布动态滚动范围：覆盖页面、全部可见图元、当前视口，并在四周预留充足探索空间
    QRectF bounds(0.0, 0.0, page().size.width() * m_zoom, page().size.height() * m_zoom);
    for (const ShapeItem *item : page().items) {
        if (!item->hidden) {
            const QRectF b = item->boundingRect();
            bounds = bounds.united(QRectF(b.left() * m_zoom, b.top() * m_zoom,
                                          b.width() * m_zoom, b.height() * m_zoom));
        }
    }
    const QRectF viewArea(-m_viewOffset.x(), -m_viewOffset.y(), vp.width(), vp.height());
    bounds = bounds.united(viewArea);

    const double padX = std::max<double>(vp.width(), 600.0);
    const double padY = std::max<double>(vp.height(), 600.0);
    bounds.adjust(-padX, -padY, padX, padY);

    m_scrollOrigin = bounds.topLeft();
    const int maxH = std::max(0, int(std::ceil(bounds.width() - vp.width())));
    const int maxV = std::max(0, int(std::ceil(bounds.height() - vp.height())));
    const int valH = std::clamp(int(std::lround(-m_viewOffset.x() - m_scrollOrigin.x())), 0, maxH);
    const int valV = std::clamp(int(std::lround(-m_viewOffset.y() - m_scrollOrigin.y())), 0, maxV);

    m_updatingScrollBars = true;
    horizontalScrollBar()->setRange(0, maxH);
    horizontalScrollBar()->setPageStep(vp.width());
    horizontalScrollBar()->setSingleStep(40);
    horizontalScrollBar()->setValue(valH);

    verticalScrollBar()->setRange(0, maxV);
    verticalScrollBar()->setPageStep(vp.height());
    verticalScrollBar()->setSingleStep(40);
    verticalScrollBar()->setValue(valV);
    m_updatingScrollBars = false;
}

void Canvas::centerPage()
{
    const QSize vp = viewport()->size();
    m_viewOffset = QPointF((vp.width() - page().size.width() * m_zoom) / 2.0,
                           (vp.height() - page().size.height() * m_zoom) / 2.0);
    if (!vp.isEmpty()) {
        m_viewInitialized = true;
        m_lastViewportSize = vp;
    }
    updateScrollBars();
}

void Canvas::panBy(const QPointF &viewDelta)
{
    if (viewDelta.isNull())
        return;
    if (m_editingItem)
        commitTextEditing();
    m_viewOffset += viewDelta;
    updateScrollBars();
    viewport()->update();
}

// ---------------------------------------------------------------- 缩放

void Canvas::setZoom(double zoom, const QPointF &anchorView)
{
    if (m_editingItem)
        commitTextEditing();

    const double clamped = std::clamp(zoom, kMinZoom, kMaxZoom);
    if (std::abs(clamped - m_zoom) < 1e-6)
        return;

    const QPointF worldAtAnchor = viewTransform().mapToWorld(anchorView);

    m_zoom = clamped;
    m_viewOffset = anchorView - worldAtAnchor * m_zoom;
    updateScrollBars();

    viewport()->update();
    emit zoomChanged(m_zoom);
}

void Canvas::zoomIn()
{
    setZoom(m_zoom * 1.25, QPointF(viewport()->rect().center()));
}

void Canvas::zoomOut()
{
    setZoom(m_zoom / 1.25, QPointF(viewport()->rect().center()));
}

void Canvas::zoomReset()
{
    setZoom(1.0, QPointF(viewport()->rect().center()));
}

void Canvas::fitToWindow()
{
    const QSize vp = viewport()->size();
    if (page().size.isEmpty() || vp.isEmpty())
        return;

    const double availW = std::max(1.0, double(vp.width() - 2 * kMargin - 16));
    const double availH = std::max(1.0, double(vp.height() - 2 * kMargin - 16));
    const double target = std::min(availW / page().size.width(), availH / page().size.height());

    m_zoom = std::clamp(target, kMinZoom, kMaxZoom);
    updateScrollBars();
    centerPage();
    viewport()->update();
    emit zoomChanged(m_zoom);
}

// ---------------------------------------------------------------- 绘制

QPointF Canvas::worldToView(const QPointF &world) const
{
    return viewTransform().mapToView(world);
}
