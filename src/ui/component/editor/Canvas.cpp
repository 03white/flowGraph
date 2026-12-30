#include "Canvas.h"

#include "ui/component/popup/ContextMenu.h"
#include "core/ViewTransform.h"
#include "io/DocumentIO.h"
#include "io/SvgImporter.h"

#include <QFileInfo>

#include <QContextMenuEvent>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QLineF>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScrollBar>
#include <QTextCursor>
#include <QTextEdit>
#include <QTimer>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

constexpr int kMargin = 40;
constexpr double kMinZoom = 0.10;
constexpr double kMaxZoom = 4.00;
constexpr double kGridMinPixels = 4.0;
constexpr double kWheelZoomFactor = 1.0015;
constexpr double kHandleSize = 8.0;
constexpr double kHandleHitRadius = 6.0;
constexpr double kRotateOffset = 26.0;
constexpr double kMinItemSize = 12.0;
constexpr double kAnchorHoverRadius = 10.0;
constexpr double kAnchorSnapRadius = 18.0;

const QColor kCanvasBg(230, 230, 230);
const QColor kGridColor(0xF2, 0xF3, 0xF5);
const QColor kGridMajorColor(0xE8, 0xEA, 0xEE);
const QColor kPageBorder(0xD8, 0xD8, 0xD8);
const QColor kPageShadow(0x1F, 0x23, 0x29, 5);
const QColor kAccent(0x36, 0x68, 0xD8);
constexpr int kGridMajorStep = 5;

QSizeF defaultSize(shapes::Kind kind)
{
    switch (kind) {
    case shapes::Kind::Line:
        return QSizeF(160, 16);
    case shapes::Kind::Polyline:
        return QSizeF(160, 64);
    case shapes::Kind::Text:
        return QSizeF(120, 40);
    case shapes::Kind::ConnectorPoint:
        return QSizeF(24, 24);
    case shapes::Kind::Ellipse:
        return QSizeF(120, 120);
    case shapes::Kind::Arrow:
        return QSizeF(160, 56);
    default:
        return QSizeF(160, 80);
    }
}

} // namespace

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

void Canvas::paintEvent(QPaintEvent *event)
{
    QPainter p(viewport());
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing
                     | QPainter::SmoothPixmapTransform, true);
    p.fillRect(event->rect(), kCanvasBg);

    const QRectF pageRect = pageRectInView();
    const QRectF viewportRect = QRectF(viewport()->rect());

    p.save();
    p.setClipRect(event->rect());

    if (pageRect.intersects(viewportRect.adjusted(-20, -20, 20, 20))) {
        // 页面纸张阴影：低透明度多层柔和投影，避免过重的灰黑边
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0x1F, 0x23, 0x29, 3));
        for (int i = 7; i >= 1; --i) {
            const QRectF r = pageRect.adjusted(-i * 0.8, -i * 0.8 + 1.0,
                                               i * 0.8, i * 0.8 + 2.0);
            p.drawRoundedRect(r, 3.5, 3.5);
        }

        p.setBrush(page().background);
        p.setPen(Qt::NoPen);
        p.drawRect(pageRect);

        if (page().gridVisible)
            drawGrid(p, pageRect);
    }

    paintItems(p);

    if (pageRect.intersects(viewportRect.adjusted(-20, -20, 20, 20))) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(kPageBorder, 1));
        p.drawRect(pageRect);
    }

    p.restore();

    paintHoverAnchors(p);
    paintConnectorSelection(p);
    paintSelection(p);
    paintRubberBand(p);
    paintDrawPreview(p);
    paintConnectorDraft(p);
    paintGuides(p);
}


void Canvas::drawGrid(QPainter &painter, const QRectF &pageRect)
{
    const double step = page().gridSize * m_zoom;
    if (step < kGridMinPixels)
        return;

    painter.save();
    painter.setClipRect(pageRect);

    QPen minor(kGridColor);
    minor.setWidth(1);
    minor.setCosmetic(true);
    QPen major(kGridMajorColor);
    major.setWidth(1);
    major.setCosmetic(true);

    const int cols = int(std::ceil(page().size.width() / page().gridSize));
    const int rows = int(std::ceil(page().size.height() / page().gridSize));
    const QRectF vis = QRectF(viewport()->rect()).intersected(pageRect);

    for (int i = 1; i < cols; ++i) {
        const double x = pageRect.left() + i * step;
        if (x < vis.left() || x > vis.right())
            continue;
        painter.setPen(i % kGridMajorStep == 0 ? major : minor);
        const double px = std::round(x) + 0.5;
        painter.drawLine(QLineF(px, vis.top(), px, vis.bottom()));
    }
    for (int j = 1; j < rows; ++j) {
        const double y = pageRect.top() + j * step;
        if (y < vis.top() || y > vis.bottom())
            continue;
        painter.setPen(j % kGridMajorStep == 0 ? major : minor);
        const double py = std::round(y) + 0.5;
        painter.drawLine(QLineF(vis.left(), py, vis.right(), py));
    }

    painter.restore();
}

void Canvas::paintItems(QPainter &painter)
{
    if (page().items.isEmpty() && page().connectors.isEmpty())
        return;

    const ViewTransform vt = viewTransform();
    const QRectF visibleWorld = vt.toWorld().mapRect(QRectF(viewport()->rect()));

    painter.save();
    painter.setTransform(vt.toView(), true);

    const qint64 revealNow = m_aiRevealClock.isValid() ? m_aiRevealClock.elapsed() : -1;
    const bool flowAnim = m_flowAnimEnabled && m_flowAnimClock.isValid();
    const qreal flowPhase =
        flowAnim ? qreal(m_flowAnimClock.elapsed() % 1800) / 1800.0 : 0.0;

    // 连接线统一绘制在图元下方
    for (int ci = 0; ci < page().connectors.size(); ++ci) {
        Connector *connector = page().connectors.at(ci);
        if (!connector->boundingRect(page()).intersects(visibleWorld))
            continue;
        if (revealNow >= 0 && m_aiConnectorReveal.contains(connector)) {
            const AiReveal reveal = m_aiConnectorReveal.value(connector);
            if (revealNow < reveal.startMs)
                continue;
            const qreal raw = reveal.duration > 0
                                  ? qBound(0.0, qreal(revealNow - reveal.startMs) / reveal.duration, 1.0)
                                  : 1.0;
            if (raw < 1.0) {
                const qreal eased = 1.0 - std::pow(1.0 - raw, 3.0);
                paintAiConnectorProgress(painter, connector, eased);
                continue;
            }
        }
        connector->paint(&painter, page());
        if (flowAnim)
            paintConnectorFlow(painter, connector, flowPhase, ci);
    }

    for (int si = 0; si < page().items.size(); ++si) {
        ShapeItem *item = page().items.at(si);
        if (item->hidden)
            continue;
        if (!item->boundingRect().intersects(visibleWorld))
            continue;
        if (revealNow >= 0 && m_aiShapeReveal.contains(item)) {
            const AiReveal reveal = m_aiShapeReveal.value(item);
            if (revealNow < reveal.startMs)
                continue;
            const qreal raw = reveal.duration > 0
                                  ? qBound(0.0, qreal(revealNow - reveal.startMs) / reveal.duration, 1.0)
                                  : 1.0;
            if (raw < 1.0) {
                const qreal eased = 1.0 - std::pow(1.0 - raw, 3.0);
                painter.save();
                painter.setOpacity(eased);
                const QPointF center = item->rect.center();
                const qreal scale = 0.80 + 0.20 * eased;
                painter.translate(center);
                painter.scale(scale, scale);
                painter.translate(-center);
                item->paint(&painter, false);
                painter.restore();
                continue;
            }
        }
        item->paint(&painter, item != m_editingItem);
    }

    // 超出页面范围的图元用橙色虚线边界提示，但保留显示不裁剪
    const QRectF pageBounds(QPointF(0, 0), page().size);
    for (ShapeItem *item : page().items) {
        if (item->hidden)
            continue;
        const QRectF b = item->boundingRect();
        if (pageBounds.contains(b))
            continue;
        QPen hintPen(QColor(0xE6, 0x7E, 0x25, 190), 1.2 / m_zoom);
        hintPen.setStyle(Qt::DashLine);
        painter.setPen(hintPen);
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(b.adjusted(-2 / m_zoom, -2 / m_zoom, 2 / m_zoom, 2 / m_zoom));
    }
    painter.restore();
}

QVector<QPointF> Canvas::handlePointsWorld(const ShapeItem *item) const
{
    const QRectF r = item->rect;
    const QTransform t = item->localToWorld();
    QVector<QPointF> points;
    points.reserve(8);
    points << t.map(r.topLeft())
           << t.map(QPointF(r.center().x(), r.top()))
           << t.map(r.topRight())
           << t.map(QPointF(r.right(), r.center().y()))
           << t.map(r.bottomRight())
           << t.map(QPointF(r.center().x(), r.bottom()))
           << t.map(r.bottomLeft())
           << t.map(QPointF(r.left(), r.center().y()));
    return points;
}

QVector<QPointF> Canvas::plusButtonViewPoints(const ShapeItem *item) const
{
    QVector<QPointF> points;
    if (!item)
        return points;
    const ViewTransform vt = viewTransform();
    points.reserve(4);
    for (int i = 0; i < 4; ++i) {
        const QPointF world = item->anchor(i) + item->anchorDirection(i) * (18.0 / m_zoom);
        points << vt.mapToView(world);
    }
    return points;
}

void Canvas::quickAddAdjacent(ShapeItem *item, int anchor)
{
    if (!item || item->locked)
        return;
    const double gap = 60.0;
    const QRectF r = item->rect;
    QRectF nr = r;
    if (anchor == 0)
        nr.moveCenter(QPointF(r.center().x(), r.top() - gap - r.height() / 2.0));
    else if (anchor == 1)
        nr.moveCenter(QPointF(r.right() + gap + r.width() / 2.0, r.center().y()));
    else if (anchor == 2)
        nr.moveCenter(QPointF(r.center().x(), r.bottom() + gap + r.height() / 2.0));
    else
        nr.moveCenter(QPointF(r.left() - gap - r.width() / 2.0, r.center().y()));

    auto *copy = new ShapeItem(item->kind, nr);
    copy->style = item->style;
    copy->rotation = item->rotation;

    auto *connector = new Connector();
    connector->from.itemId = item->id;
    connector->from.anchor = anchor;
    connector->to.itemId = copy->id;
    connector->to.anchor = (anchor + 2) % 4;
    connector->style.stroke = QColor(0x4E, 0x59, 0x69);
    connector->style.lineWidth = m_connWidth;
    connector->style.lineStyle = m_connLineStyle;
    connector->startArrow = m_connStartArrow;
    connector->endArrow = m_connEndArrow;

    m_stack.push(new AddItemsCommand(&page(), {copy}, {connector}));
    setSelection({copy});
    emit notification(QStringLiteral("已在相邻方向生成同类图形"));
    notifyCounts();
}

QPointF Canvas::rotateHandleWorld(const ShapeItem *item) const
{
    const QRectF r = item->rect;
    const QPointF local(r.center().x(), r.top() - kRotateOffset / m_zoom);
    return item->localToWorld().map(local);
}

ShapeItem *Canvas::singleSelection() const
{
    return m_selection.size() == 1 ? *m_selection.constBegin() : nullptr;
}

int Canvas::hitHandle(const QPointF &viewPoint) const
{
    ShapeItem *item = singleSelection();
    if (!item)
        return -1;

    const ViewTransform vt = viewTransform();
    const QVector<QPointF> handles = handlePointsWorld(item);
    for (int i = 0; i < handles.size(); ++i) {
        if (QLineF(vt.mapToView(handles.at(i)), viewPoint).length() <= kHandleHitRadius)
            return i;
    }
    if (QLineF(vt.mapToView(rotateHandleWorld(item)), viewPoint).length() <= kHandleHitRadius + 1)
        return 8;
    return -1;
}

void Canvas::paintSelection(QPainter &painter)
{
    if (m_selection.isEmpty())
        return;

    const ViewTransform vt = viewTransform();
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    ShapeItem *item = singleSelection();
    if (item) {
        QPolygonF viewOutline;
        for (const QPointF &p : item->outline())
            viewOutline << vt.mapToView(p);

        QPen outlinePen(kAccent, 1.4);
        outlinePen.setStyle(Qt::DashLine); // UX-02：选中框使用虚线
        painter.setPen(outlinePen);
        painter.setBrush(Qt::NoBrush);
        painter.drawPolygon(viewOutline);

        const QPointF rotateView = vt.mapToView(rotateHandleWorld(item));
        const QPointF topCenter = vt.mapToView(
            item->localToWorld().map(QPointF(item->rect.center().x(), item->rect.top())));
        painter.setPen(QPen(kAccent, 1.2));
        painter.drawLine(topCenter, rotateView);
        painter.setBrush(Qt::white);
        painter.drawEllipse(rotateView, 4.5, 4.5);

        const QVector<QPointF> handles = handlePointsWorld(item);
        for (const QPointF &world : handles) {
            const QPointF view = vt.mapToView(world);
            const QRectF box(view.x() - kHandleSize / 2, view.y() - kHandleSize / 2,
                             kHandleSize, kHandleSize);
            painter.setPen(QPen(kAccent, 1.2));
            painter.setBrush(Qt::white);
            painter.drawRect(box);
        }

        // 选中图形四边外侧的“＋”快捷生成按钮
        if (!item->locked) {
            const QVector<QPointF> pluses = plusButtonViewPoints(item);
            for (const QPointF &view : pluses) {
                painter.setPen(QPen(kAccent, 1.2));
                painter.setBrush(Qt::white);
                painter.drawEllipse(view, 7.0, 7.0);
                painter.setPen(QPen(kAccent, 1.6));
                painter.drawLine(QPointF(view.x() - 3.5, view.y()), QPointF(view.x() + 3.5, view.y()));
                painter.drawLine(QPointF(view.x(), view.y() - 3.5), QPointF(view.x(), view.y() + 3.5));
            }
        }
    } else {
        QRectF bounds;
        for (ShapeItem *selected : m_selection)
            bounds = bounds.isNull() ? selected->boundingRect() : bounds.united(selected->boundingRect());

        QPen pen(kAccent, 1.2);
        pen.setStyle(Qt::DashLine);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(QRectF(vt.mapToView(bounds.topLeft()),
                                QSizeF(bounds.width() * m_zoom, bounds.height() * m_zoom)));
    }

    painter.restore();
}

void Canvas::paintRubberBand(QPainter &painter)
{
    if (m_mode != Mode::RubberBand || m_rubberRect.isNull())
        return;

    const ViewTransform vt = viewTransform();
    const QRectF viewRect = QRectF(vt.mapToView(m_rubberRect.topLeft()),
                                   QSizeF(m_rubberRect.width() * m_zoom, m_rubberRect.height() * m_zoom));

    QPen pen(kAccent, 1.0);
    pen.setStyle(Qt::DashLine);
    painter.setPen(pen);
    painter.setBrush(QColor(0x36, 0x68, 0xD8, 24));
    painter.drawRect(viewRect);
}

void Canvas::paintDrawPreview(QPainter &painter)
{
    if (m_mode != Mode::Drawing)
        return;

    const ViewTransform vt = viewTransform();
    QRectF world = m_drawPreview.normalized();
    if (world.width() < 2 || world.height() < 2)
        world = QRectF(m_drawStart, QSizeF(0, 0));

    QPen pen(kAccent, 1.0);
    pen.setStyle(Qt::DashLine);
    painter.setPen(pen);
    painter.setBrush(QColor(0x36, 0x68, 0xD8, 18));
    painter.drawRect(QRectF(vt.mapToView(world.topLeft()),
                            QSizeF(world.width() * m_zoom, world.height() * m_zoom)));
}

// ---------------------------------------------------------------- 选择

void Canvas::selectOnly(ShapeItem *item)
{
    QSet<ShapeItem *> selection;
    if (item)
        selection.insert(item);
    setSelection(selection);
}

void Canvas::toggleSelected(ShapeItem *item)
{
    QSet<ShapeItem *> selection = m_selection;
    if (selection.contains(item))
        selection.remove(item);
    else
        selection.insert(item);
    setSelection(selection);
}

QSet<ShapeItem *> Canvas::withGroups(const QSet<ShapeItem *> &selection) const
{
    QSet<ShapeItem *> result = selection;
    QSet<QString> groups;
    for (ShapeItem *item : selection) {
        if (item && !item->groupId.isEmpty())
            groups.insert(item->groupId);
    }
    if (groups.isEmpty())
        return result;
    for (ShapeItem *item : page().items) {
        if (!item->hidden && groups.contains(item->groupId))
            result.insert(item);
    }
    return result;
}

void Canvas::setSelection(const QSet<ShapeItem *> &selection)
{
    const bool hadConnector = m_selectedConnector != nullptr;
    const QSet<ShapeItem *> expanded = withGroups(selection);
    const bool changed = expanded != m_selection || hadConnector;
    m_selection = expanded;
    if (!expanded.isEmpty())
        m_selectedConnector = nullptr;
    if (changed) {
        emit selectionChanged(selectionCount());
        emit inspectorChanged();
    }
    viewport()->update();
}

void Canvas::selectConnector(Connector *connector)
{
    const bool changed = !m_selection.isEmpty() || m_selectedConnector != connector;
    m_selection.clear();
    m_selectedConnector = connector;
    if (changed) {
        emit selectionChanged(selectionCount());
        emit inspectorChanged();
    }
    viewport()->update();
}

int Canvas::nearestAnchor(const ShapeItem *item, const QPointF &worldPoint) const
{
    int best = 0;
    double bestDistance = std::numeric_limits<double>::max();
    for (int i = 0; i < 4; ++i) {
        const double d = QLineF(worldPoint, item->anchor(i)).length();
        if (d < bestDistance) {
            bestDistance = d;
            best = i;
        }
    }
    return best;
}

void Canvas::paintConnectorSelection(QPainter &painter)
{
    if (!m_selectedConnector)
        return;

    const ViewTransform vt = viewTransform();
    const QPointF a = vt.mapToView(m_selectedConnector->startPoint(page()));
    const QPointF b = vt.mapToView(m_selectedConnector->endPoint(page()));

    QColor halo = kAccent;
    halo.setAlpha(60);
    QPen pen(halo, 5.0);
    pen.setStyle(Qt::DashLine);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter.save();
    painter.setTransform(vt.toView(), true);
    painter.setPen(pen);
    painter.drawPath(m_selectedConnector->path(page()));
    painter.restore();

    painter.setPen(QPen(kAccent, 1.6));
    painter.setBrush(Qt::white);
    painter.drawEllipse(a, 3.6, 3.6);
    painter.drawEllipse(b, 3.6, 3.6);

    if (m_selectedConnector->route == int(RouteStyle::Orthogonal)) {
        const QPointF mid = m_selectedConnector->labelAnchor(page());
        const QPointF viewMid = vt.mapToView(mid);
        painter.setPen(QPen(kAccent, 1.4));
        painter.setBrush(Qt::white);
        painter.drawRect(QRectF(viewMid.x() - 4, viewMid.y() - 4, 8, 8));
    }
}

void Canvas::paintHoverAnchors(QPainter &painter)
{
    if (m_mode != Mode::Idle || !m_hoverItem)
        return;
    if (!page().items.contains(m_hoverItem) || m_hoverItem->hidden || m_hoverItem->locked)
        return;
    if (m_tool != Tool::Select && m_tool != Tool::DrawConnector)
        return;

    const ViewTransform vt = viewTransform();
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    for (int i = 0; i < 4; ++i) {
        const QPointF view = vt.mapToView(m_hoverItem->anchor(i));
        const bool active = i == m_hoverAnchor;
        if (active) {
            painter.setPen(QPen(Qt::white, 1.0));
            painter.setBrush(kAccent);
            painter.drawEllipse(view, 6.0, 6.0);
            painter.setPen(Qt::NoPen);
            painter.setBrush(Qt::white);
            painter.drawEllipse(view, 2.0, 2.0);
        } else {
            painter.setPen(QPen(kAccent, 1.4));
            painter.setBrush(Qt::white);
            painter.drawEllipse(view, 3.5, 3.5);
        }
    }
    painter.restore();
}

int Canvas::anchorAtView(const ShapeItem *item, const QPointF &viewPoint) const
{
    if (!item)
        return -1;
    const ViewTransform vt = viewTransform();
    int best = -1;
    double bestDistance = kAnchorHoverRadius + 0.001;
    for (int i = 0; i < 4; ++i) {
        const double d = QLineF(vt.mapToView(item->anchor(i)), viewPoint).length();
        if (d <= bestDistance) {
            bestDistance = d;
            best = i;
        }
    }
    return best;
}

void Canvas::updateHoverAt(const QPointF &viewPoint, const QPointF &world)
{
    if (m_mode != Mode::Idle || m_panning || m_tool == Tool::DrawShape) {
        clearHover();
        return;
    }
    ShapeItem *candidate = page().hitTest(world, 3.0 / m_zoom);
    ShapeItem *newItem = nullptr;
    int newAnchor = -1;
    if (candidate && !candidate->hidden && !candidate->locked) {
        newItem = candidate;
        newAnchor = anchorAtView(candidate, viewPoint);
    }
    if (newItem != m_hoverItem || newAnchor != m_hoverAnchor) {
        m_hoverItem = newItem;
        m_hoverAnchor = newAnchor;
        viewport()->update();
    }
}

void Canvas::clearHover()
{
    if (!m_hoverItem && m_hoverAnchor < 0)
        return;
    m_hoverItem = nullptr;
    m_hoverAnchor = -1;
    viewport()->update();
}

bool Canvas::findConnectorTarget(const QPointF &world, ShapeItem **item, int *anchor) const
{
    if (item)
        *item = nullptr;
    if (anchor)
        *anchor = -1;

    const double snapWorld = kAnchorSnapRadius / m_zoom;
    double bestDistance = snapWorld + 0.001;
    ShapeItem *bestItem = nullptr;
    int bestAnchor = -1;

    // 1. 优先吸附到屏幕距离阈值内最近的锚点
    for (int i = page().items.size() - 1; i >= 0; --i) {
        ShapeItem *candidate = page().items.at(i);
        if (candidate->hidden || candidate == m_connFromItem)
            continue;
        for (int a = 0; a < 4; ++a) {
            const double d = QLineF(world, candidate->anchor(a)).length();
            if (d <= bestDistance) {
                bestDistance = d;
                bestItem = candidate;
                bestAnchor = a;
            }
        }
    }
    if (bestItem) {
        if (item)
            *item = bestItem;
        if (anchor)
            *anchor = bestAnchor;
        return true;
    }

    // 2. 未命中锚点范围时，若位于/靠近某图形则取该图形离鼠标最近的锚点
    ShapeItem *nearShape = page().hitTest(world, 10.0 / m_zoom);
    if (nearShape && !nearShape->hidden && nearShape != m_connFromItem) {
        if (item)
            *item = nearShape;
        if (anchor)
            *anchor = nearestAnchor(nearShape, world);
        return true;
    }
    return false;
}

void Canvas::startConnectorFromAnchor(ShapeItem *item, int anchor, const QPointF &world)
{
    if (!item || anchor < 0)
        return;
    clearHover();
    m_mode = Mode::DrawingConnector;
    m_connDraft = true;
    m_connFromItem = item;
    m_connFromAnchor = anchor;
    m_connFromFree = world;
    m_connHoverItem = nullptr;
    m_connHoverAnchor = -1;
    m_connCurrent = world;
    viewport()->setCursor(Qt::CrossCursor);
    viewport()->update();
}

void Canvas::paintConnectorDraft(QPainter &painter)
{
    if (m_mode != Mode::DrawingConnector)
        return;

    const ViewTransform vt = viewTransform();
    const QPointF startWorld = m_connFromItem ? m_connFromItem->anchor(m_connFromAnchor)
                                              : m_connFromFree;
    const QPointF endWorld = (m_connHoverItem && m_connHoverAnchor >= 0)
                                 ? m_connHoverItem->anchor(m_connHoverAnchor)
                                 : m_connCurrent;

    // 实时预览使用与正式连接线相同的正交路由算法
    Connector draft;
    if (m_connFromItem && m_connFromAnchor >= 0) {
        draft.from.itemId = m_connFromItem->id;
        draft.from.anchor = m_connFromAnchor;
    } else {
        draft.from.freePos = m_connFromFree;
    }
    if (m_connHoverItem && m_connHoverAnchor >= 0) {
        draft.to.itemId = m_connHoverItem->id;
        draft.to.anchor = m_connHoverAnchor;
    } else {
        draft.to.freePos = m_connCurrent;
    }
    draft.route = int(RouteStyle::Orthogonal);
    draft.style.stroke = kAccent;
    draft.style.lineWidth = 1.4;
    draft.style.lineStyle = Qt::DashLine;
    draft.startArrow = 0;
    draft.endArrow = 0;

    painter.save();
    QPen draftPen(kAccent, 1.4);
    draftPen.setCosmetic(true);
    draftPen.setStyle(Qt::DashLine);
    painter.setPen(draftPen);
    painter.setBrush(Qt::NoBrush);
    painter.setTransform(vt.toView(), true);
    painter.drawPath(draft.path(page()));
    painter.restore();

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(QPen(kAccent, 1.2));
    painter.setBrush(Qt::white);
    painter.drawEllipse(vt.mapToView(startWorld), 3.4, 3.4);
    painter.setBrush(kAccent);
    painter.drawEllipse(vt.mapToView(endWorld), 3.0, 3.0);

    if (m_connHoverItem) {
        for (int i = 0; i < 4; ++i) {
            const QPointF view = vt.mapToView(m_connHoverItem->anchor(i));
            const bool active = i == m_connHoverAnchor;
            painter.setPen(QPen(kAccent, 1.2));
            painter.setBrush(active ? QBrush(kAccent) : QBrush(Qt::white));
            painter.drawEllipse(view, active ? 5.0 : 3.4, active ? 5.0 : 3.4);
        }
    }
    painter.restore();
}

void Canvas::notifyCounts()
{
    emit itemCountChanged(page().items.size());
    emit textCountChanged(textCharCount());
    emit selectionChanged(selectionCount());
    emit inspectorChanged();
    viewport()->update();
}

void Canvas::notifyInspector()
{
    emit inspectorChanged();
    viewport()->update();
}

void Canvas::refreshCounts()
{
    notifyCounts();
}

void Canvas::setModified(bool modified)
{
    if (m_modified == modified)
        return;
    m_modified = modified;
    emit modifiedChanged(modified);
}

void Canvas::setFilePath(const QString &path)
{
    if (m_filePath == path)
        return;
    m_filePath = path;
    emit filePathChanged(m_filePath);
}

void Canvas::clearFilePath()
{
    if (m_filePath.isEmpty())
        return;
    m_filePath.clear();
    emit filePathChanged(m_filePath);
}

bool Canvas::saveToFile(const QString &path, QString *error)
{
    if (!DocumentIO::save(m_doc, path, error))
        return false;

    const bool pathChanged = m_filePath != path;
    m_filePath = path;
    if (pathChanged)
        emit filePathChanged(path);
    setModified(false);
    emit notification(QStringLiteral("已保存到 %1").arg(QFileInfo(path).fileName()));
    return true;
}

bool Canvas::loadFromFile(const QString &path, QString *error)
{
    Document loaded;
    if (!DocumentIO::load(path, &loaded, error))
        return false;

    clearHover();
    m_doc.replaceWith(loaded);
    m_selection.clear();
    m_selectedConnector = nullptr;

    m_suppressModified = true;
    m_stack.clear();
    m_suppressModified = false;
    m_pageViews.clear();

    const bool pathChanged = m_filePath != path;
    m_filePath = path;
    if (pathChanged)
        emit filePathChanged(path);

    setModified(false);
    updateScrollBars();
    fitToWindow();
    emit pagesChanged();
    emit currentPageChanged(m_doc.currentIndex());
    notifyCounts();
    emit notification(QStringLiteral("已打开 %1").arg(QFileInfo(path).fileName()));
    return true;
}

bool Canvas::loadFromSvg(const QString &path, QString *error)
{
    Page parsed;
    if (!SvgImporter::load(path, &parsed, error))
        return false;

    // 把导入结果包装成单页文档
    auto *imported = new Page();
    imported->replaceWith(parsed);

    Document temp;
    temp.clearAll();
    temp.insertPage(imported, 0);
    clearHover();
    m_doc.replaceWith(temp);

    m_selection.clear();
    m_selectedConnector = nullptr;

    m_suppressModified = true;
    m_stack.clear();
    m_suppressModified = false;
    m_pageViews.clear();

    // SVG 是导入源，不当作当前文件：另存为 .fg 才不会覆盖原 SVG
    const bool hadPath = !m_filePath.isEmpty();
    m_filePath.clear();
    if (hadPath)
        emit filePathChanged(m_filePath);

    updateScrollBars();
    fitToWindow();
    emit pagesChanged();
    emit currentPageChanged(m_doc.currentIndex());
    notifyCounts();
    setModified(true);
    emit notification(QStringLiteral("已导入 %1").arg(QFileInfo(path).fileName()));
    return true;
}

bool Canvas::loadPageJson(const QJsonObject &pageObject, QString *error)
{
    Page parsed;
    if (!DocumentIO::pageFromJson(pageObject, &parsed, error))
        return false;
    auto *imported = new Page();
    imported->replaceWith(parsed);

    Document temp;
    temp.clearAll();
    temp.insertPage(imported, 0);
    clearHover();
    m_doc.replaceWith(temp);

    m_selection.clear();
    m_selectedConnector = nullptr;
    m_suppressModified = true;
    m_stack.clear();
    m_suppressModified = false;
    m_pageViews.clear();

    updateScrollBars();
    fitToWindow();
    emit pagesChanged();
    emit currentPageChanged(m_doc.currentIndex());
    notifyCounts();
    setModified(true);
    return true;
}

void Canvas::newDocument()
{
    Document blank;
    clearHover();
    m_doc.replaceWith(blank);
    m_selection.clear();
    m_selectedConnector = nullptr;

    m_suppressModified = true;
    m_stack.clear();
    m_suppressModified = false;
    m_pageViews.clear();

    const bool hadPath = !m_filePath.isEmpty();
    m_filePath.clear();
    if (hadPath)
        emit filePathChanged(m_filePath);

    setModified(false);
    updateScrollBars();
    fitToWindow();
    emit pagesChanged();
    emit currentPageChanged(m_doc.currentIndex());
    notifyCounts();
    emit notification(QStringLiteral("新建文档"));
}


ShapeItem *Canvas::addShape(shapes::Kind kind, const QRectF &rect, bool select)
{
    auto *item = new ShapeItem(kind, rect);
    applyTextDefaults(item);
    page().add(item);
    if (select)
        selectOnly(item);
    else
        viewport()->update();
    emit itemCountChanged(page().items.size());
    return item;
}

Connector *Canvas::addConnectorBetween(ShapeItem *from, int fromAnchor,
                                       ShapeItem *to, int toAnchor, bool select)
{
    if (!from || !to)
        return nullptr;

    auto *connector = new Connector();
    connector->from.itemId = from->id;
    connector->from.anchor = fromAnchor;
    connector->to.itemId = to->id;
    connector->to.anchor = toAnchor;
    connector->style.stroke = QColor(0x4E, 0x59, 0x69);
    connector->style.lineWidth = m_connWidth;
    connector->style.lineStyle = m_connLineStyle;
    connector->startArrow = m_connStartArrow;
    connector->endArrow = m_connEndArrow;
    page().addConnector(connector);
    if (select)
        selectConnector(connector);
    else
        viewport()->update();
    return connector;
}

bool Canvas::insertFlowchart(const flowchart::Spec &spec, QString *error, bool animate)
{
    if (spec.nodes.isEmpty()) {
        if (error)
            *error = QStringLiteral("流程图没有节点");
        return false;
    }
    if (m_editingItem)
        commitTextEditing();

    // 先按内容自然尺寸排版；空白页按内容自适应页面尺寸并居中，已有内容的页面
    // 将新流程图放置在现有内容下方（水平居中对齐），必要时扩展页面。
    const QSizeF currentSize = page().size;
    const bool pageWasEmpty = page().items.isEmpty() && page().connectors.isEmpty();
    flowchart::Layout layout = flowchart::layoutSpec(spec, QSizeF(0, 0));
    QRectF contentBounds;
    for (const flowchart::PositionedNode &node : layout.nodes) {
        contentBounds = contentBounds.isNull() ? node.rect : contentBounds.united(node.rect);
    }
    QSizeF targetSize = currentSize;
    double offsetX = 0.0;
    double offsetY = 0.0;
    if (pageWasEmpty) {
        const double minWidth = spec.leftToRight ? 980.0 : 760.0;
        const double minHeight = spec.leftToRight ? 560.0 : 620.0;
        targetSize = QSizeF(qMax(layout.requiredSize.width(), minWidth),
                            qMax(layout.requiredSize.height(), minHeight));
        offsetX = (targetSize.width() - layout.requiredSize.width()) / 2.0;
        offsetY = (targetSize.height() - layout.requiredSize.height()) / 2.0;
    } else {
        QRectF existingBounds;
        for (ShapeItem *existing : page().items) {
            const QRectF bounds = existing->boundingRect();
            existingBounds = existingBounds.isNull() ? bounds : existingBounds.united(bounds);
        }
        if (!existingBounds.isNull() && !contentBounds.isNull()) {
            const double gap = 80.0;
            const double desiredX = qMax(60.0, existingBounds.center().x() - contentBounds.width() / 2.0);
            const double desiredY = qMax(60.0, existingBounds.bottom() + gap);
            offsetX = desiredX - contentBounds.left();
            offsetY = desiredY - contentBounds.top();
            const double requiredW = qMax(layout.requiredSize.width(),
                                          desiredX + contentBounds.width() + 60.0);
            const double requiredH = qMax(layout.requiredSize.height(),
                                          desiredY + contentBounds.height() + 60.0);
            targetSize = QSizeF(qMax(currentSize.width(), requiredW),
                                qMax(currentSize.height(), requiredH));
        } else {
            targetSize = QSizeF(qMax(currentSize.width(), layout.requiredSize.width()),
                                qMax(currentSize.height(), layout.requiredSize.height()));
            offsetX = (targetSize.width() - layout.requiredSize.width()) / 2.0;
            offsetY = (targetSize.height() - layout.requiredSize.height()) / 2.0;
        }
    }
    const bool sizeChanged = targetSize != currentSize;
    if (sizeChanged) {
        if (pageWasEmpty) {
            resetPageSize(targetSize);
        } else {
            // 已有内容的页面不调用 resetPageSize（会清空撤销栈），直接扩展页面尺寸
            page().size = targetSize;
            updateScrollBars();
            emit pagesChanged();
        }
    }
    for (flowchart::PositionedNode &node : layout.nodes)
        node.rect.translate(offsetX, offsetY);

    QHash<QString, ShapeItem *> itemById;
    QVector<ShapeItem *> shapes;
    shapes.reserve(layout.nodes.size());
    for (const flowchart::PositionedNode &positioned : layout.nodes) {
        auto *item = new ShapeItem(positioned.kind, positioned.rect);
        const QString type = positioned.node.type;
        ShapeStyle style = item->style;
        style.shadow = false;
        style.lineWidth = 1.5;
        style.textColor = QColor(0x1F, 0x23, 0x29);
        style.textAlign = Qt::AlignCenter;
        QFont textFont = font();
        textFont.setPixelSize(14);
        style.textFont = textFont;
        style.textSize = 14;
        if (type == QLatin1String("start-end")) {
            style.fill = QColor(0xEA, 0xF2, 0xFF);
            style.stroke = QColor(0x4A, 0x7A, 0xF0);
            style.radius = positioned.rect.height() / 2.0;
        } else if (type == QLatin1String("decision")) {
            style.fill = QColor(0xFF, 0xF7, 0xE6);
            style.stroke = QColor(0xF0, 0xA0, 0x20);
            style.radius = 4.0;
        } else if (type == QLatin1String("io")) {
            style.fill = QColor(0xEA, 0xF7, 0xEF);
            style.stroke = QColor(0x2B, 0xA4, 0x71);
            style.radius = 4.0;
        } else if (type == QLatin1String("document")) {
            style.fill = QColor(0xF3, 0xEE, 0xFF);
            style.stroke = QColor(0x7B, 0x61, 0xFF);
            style.radius = 6.0;
        } else if (type == QLatin1String("database")) {
            style.fill = QColor(0xEA, 0xF4, 0xFF);
            style.stroke = QColor(0x3B, 0x7D, 0xD8);
            style.radius = 6.0;
        } else if (type == QLatin1String("ellipse")) {
            style.fill = QColor(0xF5, 0xF6, 0xF8);
            style.stroke = QColor(0x86, 0x90, 0x9C);
            style.radius = 12.0;
        } else {
            style.fill = QColor(0xFF, 0xFF, 0xFF);
            style.stroke = QColor(0xC9, 0xCD, 0xD4);
            style.radius = 8.0;
        }
        item->style = style;
        item->setText(positioned.node.label);
        itemById.insert(positioned.node.id, item);
        shapes.append(item);
    }

    QVector<Connector *> connectors;
    connectors.reserve(layout.edges.size());
    for (const flowchart::PositionedEdge &positioned : layout.edges) {
        ShapeItem *from = itemById.value(positioned.edge.from);
        ShapeItem *to = itemById.value(positioned.edge.to);
        if (!from || !to)
            continue;
        auto *connector = new Connector();
        connector->id = Connector::makeId();
        connector->from.itemId = from->id;
        connector->from.anchor = positioned.fromAnchor;
        connector->to.itemId = to->id;
        connector->to.anchor = positioned.toAnchor;
        connector->style.stroke = QColor(0x6B, 0x77, 0x8C);
        connector->style.lineWidth = 1.5;
        connector->style.lineStyle = Qt::SolidLine;
        connector->startArrow = int(ArrowStyle::None);
        connector->endArrow = int(ArrowStyle::Solid);
        connector->route = int(RouteStyle::Orthogonal);
        connector->label = positioned.edge.label;
        connector->labelBg = QColor(0xFF, 0xFF, 0xFF, 230);
        connectors.append(connector);
    }

    m_stack.push(new AddItemsCommand(&page(), shapes, connectors));

    m_selection.clear();
    if (!animate) {
        for (ShapeItem *shape : shapes)
            m_selection.insert(shape);
    }
    m_selectedConnector = nullptr;

    if (pageWasEmpty && !spec.title.trimmed().isEmpty())
        page().name = spec.title.trimmed().left(32);
    if (sizeChanged) {
        updateScrollBars();
        emit pagesChanged();
    }
    notifyCounts();
    setModified(true);
    if (animate)
        startAiReveal(shapes, connectors);
    emit notification(QStringLiteral("已插入 AI 流程图：%1 个节点，%2 条连线")
                          .arg(shapes.size())
                          .arg(connectors.size()));
    return true;
}

bool Canvas::applyAiActions(const aiactions::Plan &plan, QString *error, bool animate)
{
    if (plan.actions.isEmpty()) {
        if (error)
            *error = QStringLiteral("没有可执行的画布指令");
        return false;
    }
    if (m_editingItem)
        commitTextEditing();
    clearAiReveal();
    const bool pageWasEmpty = page().items.isEmpty() && page().connectors.isEmpty();

    auto colorFromJson = [](const QJsonValue &value, const QColor &fallback, bool *explicitNone = nullptr) {
        if (explicitNone)
            *explicitNone = false;
        if (!value.isString())
            return fallback;
        const QString text = value.toString().trimmed();
        if (text.isEmpty())
            return fallback;
        if (text.compare(QLatin1String("none"), Qt::CaseInsensitive) == 0
            || text.compare(QLatin1String("transparent"), Qt::CaseInsensitive) == 0) {
            if (explicitNone)
                *explicitNone = true;
            return QColor(0, 0, 0, 0);
        }
        const QColor color(text);
        return color.isValid() ? color : fallback;
    };

    auto mutateShapeStyleFromJson = [&](ShapeStyle &style, const QJsonObject &obj) {
        if (obj.contains(QStringLiteral("fill"))) {
            bool none = false;
            const QColor c = colorFromJson(obj.value(QStringLiteral("fill")), style.fill, &none);
            if (none) {
                style.filled = false;
            } else {
                style.fill = c;
                style.filled = true;
            }
        }
        if (obj.contains(QStringLiteral("filled")))
            style.filled = obj.value(QStringLiteral("filled")).toBool(style.filled);
        if (obj.contains(QStringLiteral("stroke"))) {
            const QColor c = colorFromJson(obj.value(QStringLiteral("stroke")), style.stroke);
            style.stroke = c;
        }
        if (obj.contains(QStringLiteral("lineWidth")))
            style.lineWidth = std::clamp(obj.value(QStringLiteral("lineWidth")).toDouble(style.lineWidth),
                                         0.2, 20.0);
        if (obj.contains(QStringLiteral("lineStyle")))
            style.lineStyle = aiactions::lineStyleFromName(
                obj.value(QStringLiteral("lineStyle")).toString(), style.lineStyle);
        if (obj.contains(QStringLiteral("radius")))
            style.radius = std::clamp(obj.value(QStringLiteral("radius")).toDouble(style.radius),
                                      0.0, 200.0);
        if (obj.contains(QStringLiteral("shadow")))
            style.shadow = obj.value(QStringLiteral("shadow")).toBool(style.shadow);
        if (obj.contains(QStringLiteral("textColor")))
            style.textColor = colorFromJson(obj.value(QStringLiteral("textColor")), style.textColor);
        else if (obj.contains(QStringLiteral("fontColor")))
            style.textColor = colorFromJson(obj.value(QStringLiteral("fontColor")), style.textColor);
        if (obj.contains(QStringLiteral("fontSize"))) {
            const int size = std::clamp(obj.value(QStringLiteral("fontSize")).toInt(style.textSize),
                                        6, 96);
            style.textSize = size;
            if (!style.textFont.family().isEmpty())
                style.textFont.setPixelSize(size);
        }
        if (obj.contains(QStringLiteral("bold")))
            style.textFont.setBold(obj.value(QStringLiteral("bold")).toBool(false));
        if (obj.contains(QStringLiteral("italic")))
            style.textFont.setItalic(obj.value(QStringLiteral("italic")).toBool(false));
        if (obj.contains(QStringLiteral("textAlign"))) {
            const QString align = obj.value(QStringLiteral("textAlign")).toString().toLower();
            if (align == QLatin1String("left"))
                style.textAlign = Qt::AlignLeft | Qt::AlignVCenter;
            else if (align == QLatin1String("right"))
                style.textAlign = Qt::AlignRight | Qt::AlignVCenter;
            else
                style.textAlign = Qt::AlignCenter;
        }
    };

    auto applyRectFields = [](const QJsonObject &obj, QRectF &rect) {
        double x = rect.x();
        double y = rect.y();
        double w = rect.width();
        double h = rect.height();
        if (obj.contains(QStringLiteral("x")))
            x = obj.value(QStringLiteral("x")).toDouble(x);
        if (obj.contains(QStringLiteral("y")))
            y = obj.value(QStringLiteral("y")).toDouble(y);
        if (obj.contains(QStringLiteral("width")))
            w = std::max(kMinItemSize, obj.value(QStringLiteral("width")).toDouble(w));
        if (obj.contains(QStringLiteral("height")))
            h = std::max(kMinItemSize, obj.value(QStringLiteral("height")).toDouble(h));
        rect = QRectF(x, y, w, h);
    };

    QVector<Command *> commands;
    QVector<ShapeItem *> newShapes;
    QVector<Connector *> newConnectors;
    QVector<ShapeItem *> autoShapes;
    QHash<QString, ShapeItem *> localShapes;
    QHash<QString, Connector *> localConnectors;
    QSet<ShapeItem *> touchedShapes;
    Connector *touchedConnector = nullptr;
    bool pageExpanded = false;
    bool hasClearAction = false;

    for (ShapeItem *item : page().items)
        localShapes.insert(item->id, item);
    for (Connector *connector : page().connectors)
        localConnectors.insert(connector->id, connector);

    auto applyCommandNow = [&](Command *command) {
        if (!command)
            return;
        command->redo();
        commands.append(command);
    };

    auto makeDefaultStyle = [&](ShapeStyle &style) {
        style.shadow = false;
        style.lineWidth = std::max(style.lineWidth, 1.4);
        style.textAlign = Qt::AlignCenter;
        QFont textFont = font();
        textFont.setPixelSize(14);
        style.textFont = textFont;
        style.textSize = 14;
    };

    // 第一遍：创建所有 add_shape，先完成自动摆放，供后续 add_connector 计算锚点
    int localCounter = 0;
    for (const aiactions::Action &action : plan.actions) {
        if (action.op != aiactions::Op::AddShape)
            continue;
        const QJsonObject &obj = action.data;
        QString shapeName = obj.value(QStringLiteral("shape")).toString();
        if (shapeName.isEmpty())
            shapeName = obj.value(QStringLiteral("type")).toString();
        const shapes::Kind kind = aiactions::shapeKindFromName(shapeName);
        QSizeF size = defaultSize(kind);
        if (obj.contains(QStringLiteral("width")))
            size.setWidth(std::max(kMinItemSize, obj.value(QStringLiteral("width")).toDouble(size.width())));
        if (obj.contains(QStringLiteral("height")))
            size.setHeight(std::max(kMinItemSize, obj.value(QStringLiteral("height")).toDouble(size.height())));
        if (kind == shapes::Kind::Ellipse && !obj.contains(QStringLiteral("width"))
            && !obj.contains(QStringLiteral("height"))) {
            size = QSizeF(140, 140);
        }
        auto *item = new ShapeItem(kind, QRectF(QPointF(0, 0), size));
        QString label = obj.value(QStringLiteral("label")).toString();
        if (label.isEmpty())
            label = obj.value(QStringLiteral("text")).toString();
        if (label.isEmpty() && kind == shapes::Kind::Ellipse)
            label = QStringLiteral("圆");
        item->setText(label);
        ShapeStyle style = item->style;
        makeDefaultStyle(style);
        if (kind == shapes::Kind::Rect || kind == shapes::Kind::RoundRect)
            style.fill = QColor(0xFF, 0xFF, 0xFF);
        mutateShapeStyleFromJson(style, obj);
        item->style = style;
        if (obj.contains(QStringLiteral("rotation")))
            item->rotation = obj.value(QStringLiteral("rotation")).toDouble(0.0);

        const bool hasPos = obj.contains(QStringLiteral("x")) && obj.contains(QStringLiteral("y"));
        if (hasPos)
            item->rect.moveTopLeft(QPointF(obj.value(QStringLiteral("x")).toDouble(),
                                           obj.value(QStringLiteral("y")).toDouble()));
        else
            autoShapes.append(item);

        QString localId = action.id;
        if (localId.isEmpty())
            localId = QStringLiteral("ai_%1").arg(++localCounter);
        localShapes.insert(localId, item);
        newShapes.append(item);
    }

    if (!autoShapes.isEmpty()) {
        QRectF existingBounds;
        for (ShapeItem *existing : page().items) {
            if (existing->hidden)
                continue;
            const QRectF b = existing->boundingRect();
            existingBounds = existingBounds.isNull() ? b : existingBounds.united(b);
        }
        const double pageW = page().size.width();
        const double pageH = page().size.height();
        const double gap = 60.0;
        double rowWidth = gap * double(std::max(0, int(autoShapes.size()) - 1));
        double maxHeight = 0.0;
        for (ShapeItem *item : autoShapes) {
            rowWidth += item->rect.width();
            maxHeight = std::max(maxHeight, item->rect.height());
        }
        const double startX = rowWidth <= pageW - 80.0
                                  ? std::max(40.0, (pageW - rowWidth) / 2.0)
                                  : 60.0;
        double y = existingBounds.isNull()
                       ? std::max(60.0, (pageH - maxHeight) / 2.0)
                       : existingBounds.bottom() + 80.0;
        double x = startX;
        double rowHeight = 0.0;
        for (ShapeItem *item : autoShapes) {
            if (x > startX && x + item->rect.width() > pageW - 60.0) {
                x = startX;
                y += rowHeight + gap;
                rowHeight = 0.0;
            }
            item->rect.moveTopLeft(QPointF(x, y));
            x += item->rect.width() + gap;
            rowHeight = std::max(rowHeight, item->rect.height());
        }
    }

    auto autoAnchorsFor = [](const ShapeItem *from, const ShapeItem *to, int *fromAnchor, int *toAnchor) {
        const QPointF delta = to->rect.center() - from->rect.center();
        if (std::abs(delta.x()) > std::abs(delta.y()) * 1.05) {
            *fromAnchor = delta.x() >= 0 ? 1 : 3;
            *toAnchor = delta.x() >= 0 ? 3 : 1;
        } else if (delta.y() >= 0) {
            *fromAnchor = 2;
            *toAnchor = 0;
        } else {
            *fromAnchor = 0;
            *toAnchor = 2;
        }
    };

    auto mutateConnectorFromJson = [&](SetConnectorStyleCommand::Look &look, const QJsonObject &obj) {
        if (obj.contains(QStringLiteral("route")))
            look.route = aiactions::routeFromName(obj.value(QStringLiteral("route")).toString(), look.route);
        if (obj.contains(QStringLiteral("lineWidth")))
            look.style.lineWidth = std::clamp(obj.value(QStringLiteral("lineWidth")).toDouble(look.style.lineWidth),
                                              0.2, 20.0);
        if (obj.contains(QStringLiteral("lineStyle")))
            look.style.lineStyle = aiactions::lineStyleFromName(
                obj.value(QStringLiteral("lineStyle")).toString(), look.style.lineStyle);
        if (obj.contains(QStringLiteral("stroke")))
            look.style.stroke = colorFromJson(obj.value(QStringLiteral("stroke")), look.style.stroke);
        if (obj.contains(QStringLiteral("color")))
            look.style.stroke = colorFromJson(obj.value(QStringLiteral("color")), look.style.stroke);
        if (obj.contains(QStringLiteral("startArrow")))
            look.startArrow = aiactions::arrowFromName(obj.value(QStringLiteral("startArrow")).toString(),
                                                       look.startArrow);
        if (obj.contains(QStringLiteral("endArrow")))
            look.endArrow = aiactions::arrowFromName(obj.value(QStringLiteral("endArrow")).toString(),
                                                     look.endArrow);
        if (obj.contains(QStringLiteral("label")) || obj.contains(QStringLiteral("text")))
            look.label = obj.contains(QStringLiteral("label"))
                             ? obj.value(QStringLiteral("label")).toString()
                             : obj.value(QStringLiteral("text")).toString();
        if (obj.contains(QStringLiteral("labelBg")))
            look.labelBg = colorFromJson(obj.value(QStringLiteral("labelBg")), look.labelBg);
        if (obj.contains(QStringLiteral("bendOffset")))
            look.bendOffset = obj.value(QStringLiteral("bendOffset")).toDouble(look.bendOffset);
    };

    // 第二遍：按指令顺序处理更新/删除/连线/清空
    for (const aiactions::Action &action : plan.actions) {
        const QJsonObject &obj = action.data;
        switch (action.op) {
        case aiactions::Op::AddShape:
            break;
        case aiactions::Op::UpdateShape: {
            ShapeItem *item = localShapes.value(action.id, nullptr);
            if (!item)
                break;
            if (newShapes.contains(item)) {
                ShapeStyle style = item->style;
                mutateShapeStyleFromJson(style, obj);
                item->style = style;
                if (obj.contains(QStringLiteral("label")) || obj.contains(QStringLiteral("text"))) {
                    const QString label = obj.contains(QStringLiteral("label"))
                                              ? obj.value(QStringLiteral("label")).toString()
                                              : obj.value(QStringLiteral("text")).toString();
                    item->setText(label);
                }
                QRectF rect = item->rect;
                applyRectFields(obj, rect);
                item->rect = rect;
                if (obj.contains(QStringLiteral("rotation")))
                    item->rotation = obj.value(QStringLiteral("rotation")).toDouble(item->rotation);
            } else {
                ShapeStyle beforeStyle = item->style;
                ShapeStyle afterStyle = beforeStyle;
                mutateShapeStyleFromJson(afterStyle, obj);
                const bool styleKeys = obj.contains(QStringLiteral("fill"))
                                       || obj.contains(QStringLiteral("filled"))
                                       || obj.contains(QStringLiteral("stroke"))
                                       || obj.contains(QStringLiteral("lineWidth"))
                                       || obj.contains(QStringLiteral("lineStyle"))
                                       || obj.contains(QStringLiteral("radius"))
                                       || obj.contains(QStringLiteral("shadow"))
                                       || obj.contains(QStringLiteral("textColor"))
                                       || obj.contains(QStringLiteral("fontColor"))
                                       || obj.contains(QStringLiteral("fontSize"))
                                       || obj.contains(QStringLiteral("bold"))
                                       || obj.contains(QStringLiteral("italic"))
                                       || obj.contains(QStringLiteral("textAlign"));
                if (styleKeys)
                    applyCommandNow(new SetShapeStyleCommand({item}, {beforeStyle}, {afterStyle}));
                if (obj.contains(QStringLiteral("label")) || obj.contains(QStringLiteral("text"))) {
                    const QString label = obj.contains(QStringLiteral("label"))
                                              ? obj.value(QStringLiteral("label")).toString()
                                              : obj.value(QStringLiteral("text")).toString();
                    if (label != item->text)
                        applyCommandNow(new SetTextCommand(item, item->text, label));
                }
                const bool geometryKeys = obj.contains(QStringLiteral("x"))
                                          || obj.contains(QStringLiteral("y"))
                                          || obj.contains(QStringLiteral("width"))
                                          || obj.contains(QStringLiteral("height"))
                                          || obj.contains(QStringLiteral("rotation"));
                if (geometryKeys) {
                    const ItemGeometry before = captureGeometry(item);
                    QRectF rect = item->rect;
                    applyRectFields(obj, rect);
                    item->rect = rect;
                    if (obj.contains(QStringLiteral("rotation")))
                        item->rotation = obj.value(QStringLiteral("rotation")).toDouble(item->rotation);
                    const ItemGeometry after = captureGeometry(item);
                    if (!sameGeometry(before, after)) {
                        auto *cmd = new TransformCommand(&page(), {item}, {before}, {after}, false);
                        // 上面已直接修改，TransformCommand::redo 会再应用一次相同结果
                        applyCommandNow(cmd);
                    }
                }
            }
            touchedShapes.insert(item);
            break;
        }
        case aiactions::Op::AddConnector: {
            const QString fromId = obj.value(QStringLiteral("from")).toVariant().toString().trimmed();
            const QString toId = obj.value(QStringLiteral("to")).toVariant().toString().trimmed();
            ShapeItem *from = localShapes.value(fromId, nullptr);
            ShapeItem *to = localShapes.value(toId, nullptr);
            if (!from || !to || from == to)
                break;
            auto *connector = new Connector();
            connector->id = Connector::makeId();
            connector->from.itemId = from->id;
            connector->to.itemId = to->id;
            int fromAnchor = -1;
            int toAnchor = -1;
            autoAnchorsFor(from, to, &fromAnchor, &toAnchor);
            connector->from.anchor = aiactions::anchorFromName(
                obj.value(QStringLiteral("fromAnchor")).toVariant().toString(), fromAnchor);
            connector->to.anchor = aiactions::anchorFromName(
                obj.value(QStringLiteral("toAnchor")).toVariant().toString(), toAnchor);
            connector->style.stroke = QColor(0x4E, 0x59, 0x69);
            connector->style.lineWidth = 1.5;
            connector->style.lineStyle = Qt::SolidLine;
            connector->style.textColor = QColor(0x1F, 0x23, 0x29);
            connector->startArrow = int(ArrowStyle::None);
            connector->endArrow = int(ArrowStyle::Solid);
            connector->route = int(RouteStyle::Orthogonal);
            connector->label = obj.value(QStringLiteral("label")).toString();
            SetConnectorStyleCommand::Look look = SetConnectorStyleCommand::capture(connector);
            mutateConnectorFromJson(look, obj);
            connector->style = look.style;
            connector->startArrow = look.startArrow;
            connector->endArrow = look.endArrow;
            connector->route = look.route;
            connector->bendOffset = look.bendOffset;
            connector->label = look.label;
            connector->labelBg = look.labelBg;
            QString localId = action.id;
            if (localId.isEmpty())
                localId = QStringLiteral("ai_conn_%1").arg(++localCounter);
            localConnectors.insert(localId, connector);
            newConnectors.append(connector);
            break;
        }
        case aiactions::Op::UpdateConnector: {
            Connector *connector = localConnectors.value(action.id, nullptr);
            if (!connector)
                break;
            if (newConnectors.contains(connector)) {
                SetConnectorStyleCommand::Look look = SetConnectorStyleCommand::capture(connector);
                mutateConnectorFromJson(look, obj);
                connector->style = look.style;
                connector->startArrow = look.startArrow;
                connector->endArrow = look.endArrow;
                connector->route = look.route;
                connector->bendOffset = look.bendOffset;
                connector->label = look.label;
                connector->labelBg = look.labelBg;
            } else {
                const auto before = SetConnectorStyleCommand::capture(connector);
                auto after = before;
                mutateConnectorFromJson(after, obj);
                applyCommandNow(new SetConnectorStyleCommand(connector, before, after));
            }
            touchedConnector = connector;
            break;
        }
        case aiactions::Op::Delete: {
            ShapeItem *shape = localShapes.value(action.id, nullptr);
            Connector *connector = localConnectors.value(action.id, nullptr);
            if (shape) {
                if (newShapes.contains(shape)) {
                    newShapes.removeAll(shape);
                    for (auto it = localShapes.begin(); it != localShapes.end();) {
                        if (it.value() == shape)
                            it = localShapes.erase(it);
                        else
                            ++it;
                    }
                    delete shape;
                    break;
                }
                QVector<ShapeItem *> delShapes{shape};
                QVector<Connector *> delConnectors;
                for (Connector *c : page().connectors) {
                    if (c->from.itemId == shape->id || c->to.itemId == shape->id)
                        delConnectors.append(c);
                }
                applyCommandNow(new RemoveItemsCommand(&page(), delShapes, delConnectors));
                localShapes.remove(shape->id);
                for (auto it = localShapes.begin(); it != localShapes.end();) {
                    if (it.value() == shape)
                        it = localShapes.erase(it);
                    else
                        ++it;
                }
                for (Connector *c : delConnectors)
                    localConnectors.remove(c->id);
            } else if (connector) {
                if (newConnectors.contains(connector)) {
                    newConnectors.removeAll(connector);
                    for (auto it = localConnectors.begin(); it != localConnectors.end();) {
                        if (it.value() == connector)
                            it = localConnectors.erase(it);
                        else
                            ++it;
                    }
                    delete connector;
                    break;
                }
                applyCommandNow(new RemoveItemsCommand(&page(), {}, {connector}));
                localConnectors.remove(connector->id);
                for (auto it = localConnectors.begin(); it != localConnectors.end();) {
                    if (it.value() == connector)
                        it = localConnectors.erase(it);
                    else
                        ++it;
                }
            }
            break;
        }
        case aiactions::Op::Clear: {
            if (!page().items.isEmpty() || !page().connectors.isEmpty()) {
                applyCommandNow(new RemoveItemsCommand(&page(), page().items, page().connectors));
                hasClearAction = true;
                localShapes.clear();
                localConnectors.clear();
                for (ShapeItem *s : newShapes)
                    localShapes.insert(s->id, s);
                for (const aiactions::Action &a : plan.actions) {
                    Q_UNUSED(a)
                }
            }
            break;
        }
        }
    }

    if (!newShapes.isEmpty() || !newConnectors.isEmpty()) {
        auto *addCommand = new AddItemsCommand(&page(), newShapes, newConnectors);
        applyCommandNow(addCommand);
    }

    // 页面尺寸：空白页按新增内容自适应（避免默认竖版大页把图形缩得很小并居中）；
    // 已有内容的页面仅在放不下时扩展。
    if (!newShapes.isEmpty()) {
        QRectF bounds;
        for (ShapeItem *item : newShapes) {
            const QRectF b = item->boundingRect();
            bounds = bounds.isNull() ? b : bounds.united(b);
        }
        if (!bounds.isNull()) {
            if (pageWasEmpty && !hasClearAction) {
                const double targetW = std::max(760.0, bounds.width() + 120.0);
                const double targetH = std::max(620.0, bounds.height() + 120.0);
                const double dx = (targetW - bounds.width()) / 2.0 - bounds.left();
                const double dy = (targetH - bounds.height()) / 2.0 - bounds.top();
                page().size = QSizeF(targetW, targetH);
                for (ShapeItem *item : newShapes)
                    item->rect.translate(dx, dy);
                pageExpanded = true;
            } else {
                const QSizeF needed(std::max(page().size.width(), bounds.right() + 60.0),
                                    std::max(page().size.height(), bounds.bottom() + 60.0));
                if (needed.width() > page().size.width() + 0.5
                    || needed.height() > page().size.height() + 0.5) {
                    page().size = needed;
                    pageExpanded = true;
                }
            }
        }
    }

    if (commands.isEmpty()) {
        // 链接清理：没有新增图形时删除已创建但未使用的连接线/图形
        qDeleteAll(newShapes);
        qDeleteAll(newConnectors);
        if (error)
            *error = QStringLiteral("未找到可执行的画布目标（请检查图形/连线 ID）");
        return false;
    }

    m_stack.push(new CompositeCommand(commands, true,
                                     plan.title.isEmpty() ? QStringLiteral("AI 画布操作")
                                                          : plan.title));
    // AI 画布操作不保留蓝色选中框/端点手柄，避免遮挡绘制动画与修改后的样式
    m_selection.clear();
    m_selectedConnector = nullptr;

    if (pageExpanded) {
        updateScrollBars();
        emit pagesChanged();
    }
    notifyCounts();
    setModified(true);
    if (animate && (!newShapes.isEmpty() || !newConnectors.isEmpty()))
        startAiReveal(newShapes, newConnectors);

    int addedShapes = newShapes.size();
    int addedConnectors = newConnectors.size();
    if (addedShapes > 0 || addedConnectors > 0) {
        emit notification(QStringLiteral("AI 已绘制到画布：%1 个图形，%2 条连线")
                              .arg(addedShapes)
                              .arg(addedConnectors));
    } else {
        emit notification(QStringLiteral("AI 已更新画布"));
    }
    return true;
}

aiactions::Destruction Canvas::assessAiDestruction(const aiactions::Plan &plan) const
{
    QSet<QString> shapeIds;
    QSet<QString> connectorIds;
    for (const ShapeItem *item : page().items) {
        if (item)
            shapeIds.insert(item->id);
    }
    for (const Connector *connector : page().connectors) {
        if (connector)
            connectorIds.insert(connector->id);
    }
    return aiactions::assessDestruction(plan, shapeIds, connectorIds);
}

QString Canvas::aiCanvasContextJson() const
{
    auto colorStr = [](const QColor &c) {
        if (!c.isValid() || c.alpha() == 0)
            return QStringLiteral("none");
        return c.name(QColor::HexRgb);
    };
    QJsonObject root;
    const Page &p = page();
    QJsonObject pageObj;
    pageObj.insert(QStringLiteral("width"), p.size.width());
    pageObj.insert(QStringLiteral("height"), p.size.height());
    pageObj.insert(QStringLiteral("background"), colorStr(p.background));
    root.insert(QStringLiteral("page"), pageObj);

    QJsonArray shapes;
    for (const ShapeItem *item : p.items) {
        if (!item || item->hidden)
            continue;
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), item->id);
        obj.insert(QStringLiteral("shape"), shapes::typeName(item->kind));
        obj.insert(QStringLiteral("label"), item->text);
        obj.insert(QStringLiteral("x"), item->rect.x());
        obj.insert(QStringLiteral("y"), item->rect.y());
        obj.insert(QStringLiteral("width"), item->rect.width());
        obj.insert(QStringLiteral("height"), item->rect.height());
        if (std::abs(item->rotation) > 0.01)
            obj.insert(QStringLiteral("rotation"), item->rotation);
        obj.insert(QStringLiteral("fill"), item->style.filled ? colorStr(item->style.fill)
                                                              : QStringLiteral("none"));
        obj.insert(QStringLiteral("stroke"), colorStr(item->style.stroke));
        obj.insert(QStringLiteral("lineWidth"), item->style.lineWidth);
        obj.insert(QStringLiteral("radius"), item->style.radius);
        obj.insert(QStringLiteral("textColor"), colorStr(item->style.textColor));
        obj.insert(QStringLiteral("fontSize"), item->style.textSize);
        shapes.append(obj);
    }
    root.insert(QStringLiteral("shapes"), shapes);

    QJsonArray connectors;
    for (const Connector *connector : p.connectors) {
        if (!connector)
            continue;
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), connector->id);
        obj.insert(QStringLiteral("from"), connector->from.itemId);
        obj.insert(QStringLiteral("to"), connector->to.itemId);
        obj.insert(QStringLiteral("fromAnchor"), connector->from.anchor);
        obj.insert(QStringLiteral("toAnchor"), connector->to.anchor);
        obj.insert(QStringLiteral("label"), connector->label);
        obj.insert(QStringLiteral("route"), aiactions::routeName(connector->route));
        obj.insert(QStringLiteral("lineStyle"), aiactions::lineStyleName(connector->style.lineStyle));
        obj.insert(QStringLiteral("lineWidth"), connector->style.lineWidth);
        obj.insert(QStringLiteral("stroke"), colorStr(connector->style.stroke));
        obj.insert(QStringLiteral("startArrow"), aiactions::arrowName(connector->startArrow));
        obj.insert(QStringLiteral("endArrow"), aiactions::arrowName(connector->endArrow));
        connectors.append(obj);
    }
    root.insert(QStringLiteral("connectors"), connectors);
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact));
}

void Canvas::paintConnectorFlow(QPainter &painter, const Connector *connector, qreal phase,
                                int index)
{
    if (!connector)
        return;
    const QPainterPath routePath = connector->path(page());
    if (routePath.length() < 8.0)
        return;
    const qreal stagger = std::fmod(double(index) * 0.17, 1.0);
    const qreal radius = std::max(3.2, connector->style.lineWidth * 1.9);
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    for (int k = 0; k < 2; ++k) {
        const qreal t = std::fmod(phase + stagger + qreal(k) * 0.5, 1.0);
        const qreal fade = qBound(0.0, std::min(t / 0.10, (1.0 - t) / 0.10), 1.0);
        if (fade <= 0.01)
            continue;
        const QPointF pt = routePath.pointAtPercent(0.03 + t * 0.94);
        painter.setOpacity(fade);
        painter.setBrush(QColor(0x22, 0xC5, 0x5E));
        painter.drawEllipse(pt, radius, radius);
    }
    painter.restore();
}

void Canvas::paintAiConnectorProgress(QPainter &painter, Connector *connector, qreal progress)
{
    if (!connector)
        return;
    const QPainterPath fullPath = connector->path(page());
    if (fullPath.elementCount() < 2) {
        connector->paint(&painter, page());
        return;
    }
    const qreal p = qBound(0.0, progress, 1.0);
    QPainterPath partial;
    partial.moveTo(fullPath.pointAtPercent(0.0));
    const int samples = qMax(2, int(std::ceil(80.0 * p)));
    for (int i = 1; i <= samples; ++i)
        partial.lineTo(fullPath.pointAtPercent(p * qreal(i) / samples));
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    QPen glow(QColor(0x4A, 0x7A, 0xF0, 70), connector->style.lineWidth + 5.0);
    glow.setCapStyle(Qt::RoundCap);
    glow.setJoinStyle(Qt::RoundJoin);
    painter.setPen(glow);
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(partial);

    QPen pen(connector->style.stroke, connector->style.lineWidth);
    pen.setStyle(connector->style.lineStyle);
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter.setPen(pen);
    painter.drawPath(partial);

    if (p < 1.0) {
        const QPointF tip = fullPath.pointAtPercent(p);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0x36, 0x68, 0xD8, 90));
        painter.drawEllipse(tip, 8.0, 8.0);
        painter.setBrush(QColor(0x36, 0x68, 0xD8));
        painter.drawEllipse(tip, 3.5, 3.5);
    }
    painter.restore();
}

void Canvas::startAiReveal(const QVector<ShapeItem *> &shapes, const QVector<Connector *> &connectors)
{
    if (shapes.isEmpty() && connectors.isEmpty())
        return;
    m_aiShapeReveal.clear();
    m_aiConnectorReveal.clear();
    m_aiRevealClock.restart();
    qint64 cursor = 0;
    const qint64 shapeStagger = shapes.isEmpty() ? 0 : qBound<qint64>(qint64(28), qint64(1100) / shapes.size(), qint64(110));
    for (int i = 0; i < shapes.size(); ++i) {
        AiReveal reveal;
        reveal.startMs = cursor;
        reveal.duration = 420;
        m_aiShapeReveal.insert(shapes.at(i), reveal);
        cursor += shapeStagger;
    }
    cursor += 120;
    const qint64 connectorStagger = connectors.isEmpty() ? 0 : qBound<qint64>(qint64(24), qint64(900) / connectors.size(), qint64(90));
    for (int i = 0; i < connectors.size(); ++i) {
        AiReveal reveal;
        reveal.startMs = cursor;
        reveal.duration = (connectors.at(i)->route == int(RouteStyle::Straight)) ? 360 : 520;
        m_aiConnectorReveal.insert(connectors.at(i), reveal);
        cursor += connectorStagger;
    }
    m_aiRevealEndMs = cursor + 260;
    if (m_aiRevealTimer)
        m_aiRevealTimer->start();
    viewport()->update();
}

void Canvas::clearAiReveal()
{
    if (m_aiRevealTimer)
        m_aiRevealTimer->stop();
    m_aiShapeReveal.clear();
    m_aiConnectorReveal.clear();
    m_aiRevealClock.invalidate();
    m_aiRevealEndMs = 0;
    viewport()->update();
}

int Canvas::textCharCount() const
{
    int count = 0;
    for (const ShapeItem *item : page().items)
        count += item->text.size();
    return count;
}

ShapeItem *Canvas::singleSelectedShape() const
{
    return singleSelection();
}

void Canvas::applyTextDefaults(ShapeItem *item)
{
    if (!item)
        return;
    item->style.textFont = m_textFont;
    item->style.textSize = m_textSize;
    item->style.textColor = m_textColor;
    item->style.textAlign = m_textAlign;
}

QRectF Canvas::textEditorGeometry(const ShapeItem *item) const
{
    const QTransform t = viewTransform().toView();
    return t.mapRect(item->boundingRect());
}

void Canvas::updateTextEditorStyle()
{
    if (!m_textEditor || !m_editingItem)
        return;

    const ShapeStyle &style = m_editingItem->style;
    QFont f = style.textFont;
    f.setPixelSize(std::max(6, int(std::lround(style.textSize * m_zoom))));
    m_textEditor->setFont(f);
    m_textEditor->setTextColor(style.textColor);
    m_textEditor->setStyleSheet(QStringLiteral(
        "QTextEdit { background: rgba(255,255,255,226); border: 1px solid #3668D8;"
        " border-radius: 3px; padding: 1px 3px; }"));
}

void Canvas::beginTextEditing(ShapeItem *item)
{
    if (!item)
        return;
    if (m_editingItem == item)
        return;
    if (m_editingItem)
        commitTextEditing();

    if (!m_textEditor) {
        m_textEditor = new QTextEdit(viewport());
        m_textEditor->setFrameShape(QFrame::NoFrame);
        m_textEditor->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_textEditor->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_textEditor->setAcceptRichText(false);
        m_textEditor->installEventFilter(this);
    }

    m_editingItem = item;
    m_textEditor->setGeometry(textEditorGeometry(item).toRect().adjusted(-2, -2, 2, 2));
    updateTextEditorStyle();
    m_textEditor->setPlainText(item->text);
    m_textEditor->setAlignment(item->style.textAlign);
    m_textEditor->show();
    m_textEditor->raise();
    m_textEditor->setFocus(Qt::MouseFocusReason);
    m_textEditor->moveCursor(QTextCursor::End);
    emit notification(QStringLiteral("编辑文字：Enter 完成，Ctrl+Enter 换行，Esc 取消"));
    viewport()->update();
}

void Canvas::commitTextEditing()
{
    if (!m_textEditor || !m_editingItem)
        return;

    ShapeItem *item = m_editingItem;
    m_editingItem = nullptr; // 先清空，避免 focusOut 重入
    const QString newText = m_textEditor->toPlainText();
    m_textEditor->hide();

    if (newText != item->text) {
        m_stack.push(new SetTextCommand(item, item->text, newText));
        emit textCountChanged(textCharCount());
    }

    viewport()->setFocus(Qt::OtherFocusReason);
    viewport()->update();
}

void Canvas::cancelTextEditing()
{
    if (!m_textEditor)
        return;
    m_editingItem = nullptr;
    m_textEditor->hide();
    viewport()->setFocus(Qt::OtherFocusReason);
    viewport()->update();
}

void Canvas::editSelectedText()
{
    if (ShapeItem *item = singleSelection())
        beginTextEditing(item);
    else
        emit notification(QStringLiteral("请先选中一个图形再编辑文字"));
}

void Canvas::setSelectedTextFamily(const QString &family)
{
    m_textFont.setFamily(family);
    applyToSelectedShapes([&family](ShapeStyle &style) { style.textFont.setFamily(family); });
}

void Canvas::setSelectedTextSize(int pixelSize)
{
    m_textSize = std::max(6, pixelSize);
    m_textFont.setPixelSize(m_textSize);
    applyToSelectedShapes([this](ShapeStyle &style) {
        style.textSize = m_textSize;
        style.textFont.setPixelSize(m_textSize);
    });
}

void Canvas::setSelectedTextBold(bool on)
{
    m_textFont.setBold(on);
    applyToSelectedShapes([on](ShapeStyle &style) { style.textFont.setBold(on); });
}

void Canvas::setSelectedTextItalic(bool on)
{
    m_textFont.setItalic(on);
    applyToSelectedShapes([on](ShapeStyle &style) { style.textFont.setItalic(on); });
}

void Canvas::setSelectedTextUnderline(bool on)
{
    m_textFont.setUnderline(on);
    applyToSelectedShapes([on](ShapeStyle &style) { style.textFont.setUnderline(on); });
}

void Canvas::setSelectedTextColor(const QColor &color)
{
    if (!color.isValid())
        return;
    m_textColor = color;
    applyToSelectedShapes([&color](ShapeStyle &style) { style.textColor = color; });
}

void Canvas::setSelectedTextAlign(Qt::Alignment align)
{
    m_textAlign = align;
    applyToSelectedShapes([align](ShapeStyle &style) { style.textAlign = align; });
}

bool Canvas::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_textEditor) {
        if (event->type() == QEvent::KeyPress) {
            auto *key = static_cast<QKeyEvent *>(event);
            if (key->key() == Qt::Key_Escape) {
                cancelTextEditing();
                return true;
            }
            if ((key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter)
                && !(key->modifiers() & Qt::ControlModifier)) {
                commitTextEditing();
                return true;
            }
        } else if (event->type() == QEvent::FocusOut) {
            commitTextEditing();
        }
    } else if (watched == viewport()) {
        if (event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove) {
            auto *drag = static_cast<QDragMoveEvent *>(event);
            if (drag->mimeData()->hasFormat(QStringLiteral("application/x-flowgraph-shape"))) {
                drag->acceptProposedAction();
                return true;
            }
        } else if (event->type() == QEvent::Drop) {
            auto *dropEvent = static_cast<QDropEvent *>(event);
            if (dropEvent->mimeData()->hasFormat(QStringLiteral("application/x-flowgraph-shape"))) {
                bool ok = false;
                const int kindValue = dropEvent->mimeData()
                                          ->data(QStringLiteral("application/x-flowgraph-shape"))
                                          .toInt(&ok);
                if (ok && kindValue >= int(shapes::Kind::Rect)
                    && kindValue <= int(shapes::Kind::Path)) {
                    const shapes::Kind kind = static_cast<shapes::Kind>(kindValue);
                    const QPointF world = viewTransform().mapToWorld(dropEvent->position());
                    QSizeF size(160, 80);
                    if (kind == shapes::Kind::Line)
                        size = QSizeF(160, 16);
                    else if (kind == shapes::Kind::Polyline)
                        size = QSizeF(160, 64);
                    else if (kind == shapes::Kind::Text)
                        size = QSizeF(120, 40);
                    else if (kind == shapes::Kind::ConnectorPoint)
                        size = QSizeF(24, 24);
                    else if (kind == shapes::Kind::Ellipse)
                        size = QSizeF(120, 120);
                    else if (kind == shapes::Kind::Arrow)
                        size = QSizeF(160, 56);
                    // 需求：拖拽落点即为图形左上角
                    auto *item = new ShapeItem(kind, QRectF(world, size));
                    applyTextDefaults(item);
                    m_stack.push(new AddItemsCommand(&page(), {item}, {}));
                    setSelection({item});
                    emit notification(QStringLiteral("已添加「%1」").arg(shapes::label(kind)));
                    notifyCounts();
                }
                dropEvent->acceptProposedAction();
                return true;
            }
        }
    }
    return QAbstractScrollArea::eventFilter(watched, event);
}

QPointF Canvas::worldToView(const QPointF &world) const
{
    return viewTransform().mapToView(world);
}

void Canvas::selectItem(ShapeItem *item)
{
    selectOnly(item);
}

void Canvas::selectFirstConnector()
{
    if (!page().connectors.isEmpty())
        selectConnector(page().connectors.first());
}

QVector<ItemGeometry> Canvas::captureGeometryOf(const QVector<ShapeItem *> &items) const
{
    QVector<ItemGeometry> result;
    result.reserve(items.size());
    for (ShapeItem *item : items)
        result.append(captureGeometry(item));
    return result;
}

void Canvas::beginTransformCapture()
{
    m_transformItems.clear();
    for (ShapeItem *item : page().items) {
        if (m_selection.contains(item))
            m_transformItems.append(item);
    }
    m_transformBefore = captureGeometryOf(m_transformItems);
}

void Canvas::pushTransformCommand(bool mergeable)
{
    if (m_transformItems.isEmpty())
        return;

    const QVector<ItemGeometry> after = captureGeometryOf(m_transformItems);
    bool changed = false;
    for (int i = 0; i < after.size(); ++i) {
        if (!sameGeometry(m_transformBefore.at(i), after.at(i))) {
            changed = true;
            break;
        }
    }

    if (changed) {
        m_stack.push(new TransformCommand(&page(), m_transformItems,
                                         m_transformBefore, after, mergeable));
    }

    m_transformItems.clear();
    m_transformBefore.clear();
}

void Canvas::pruneSelection()
{
    QSet<ShapeItem *> valid;
    for (ShapeItem *item : m_selection) {
        if (page().items.contains(item))
            valid.insert(item);
    }
    m_selection = valid;

    if (m_selectedConnector && !page().connectors.contains(m_selectedConnector))
        m_selectedConnector = nullptr;

    notifyCounts();
}

void Canvas::applyToSelectedShapes(const std::function<void(ShapeStyle &)> &mutate)
{
    QVector<ShapeItem *> items;
    for (ShapeItem *item : page().items) {
        if (m_selection.contains(item) && !item->locked)
            items.append(item);
    }
    if (items.isEmpty())
        return;

    QVector<ShapeStyle> before;
    QVector<ShapeStyle> after;
    before.reserve(items.size());
    after.reserve(items.size());
    for (ShapeItem *item : items) {
        before.append(item->style);
        ShapeStyle style = item->style;
        mutate(style);
        after.append(style);
    }

    m_stack.push(new SetShapeStyleCommand(items, before, after));
    notifyInspector();
}

void Canvas::applyToSelectedConnector(
    const std::function<void(SetConnectorStyleCommand::Look &)> &mutate)
{
    if (!m_selectedConnector)
        return;
    const auto before = SetConnectorStyleCommand::capture(m_selectedConnector);
    auto after = before;
    mutate(after);
    m_stack.push(new SetConnectorStyleCommand(m_selectedConnector, before, after));
    notifyInspector();
}

QVector<ShapeItem *> Canvas::selectedShapes() const
{
    QVector<ShapeItem *> result;
    for (ShapeItem *item : page().items) {
        if (m_selection.contains(item))
            result.append(item);
    }
    return result;
}

void Canvas::setSelectedGeometry(const QRectF &rect)
{
    if (m_selection.isEmpty())
        return;
    QVector<ShapeItem *> items;
    for (ShapeItem *item : page().items) {
        if (m_selection.contains(item) && !item->locked)
            items.append(item);
    }
    if (items.isEmpty())
        return;
    const QVector<ItemGeometry> before = captureGeometryOf(items);
    if (items.size() == 1) {
        QRectF r = rect.normalized();
        if (r.width() < kMinItemSize)
            r.setWidth(kMinItemSize);
        if (r.height() < kMinItemSize)
            r.setHeight(kMinItemSize);
        items.first()->rect = r;
    } else {
        ShapeItem *primary = singleSelection();
        if (!primary)
            return;
        const QRectF oldRect = primary->rect;
        if (oldRect.width() <= 1e-6 || oldRect.height() <= 1e-6)
            return;
        const double dx = rect.left() - oldRect.left();
        const double dy = rect.top() - oldRect.top();
        const double sx = rect.width() / oldRect.width();
        const double sy = rect.height() / oldRect.height();
        for (ShapeItem *item : items) {
            QRectF r = item->rect;
            r.moveLeft(oldRect.left() + (r.left() - oldRect.left()) * sx + dx);
            r.moveTop(oldRect.top() + (r.top() - oldRect.top()) * sy + dy);
            r.setWidth(std::max(kMinItemSize, r.width() * sx));
            r.setHeight(std::max(kMinItemSize, r.height() * sy));
            item->rect = r;
        }
    }
    const QVector<ItemGeometry> after = captureGeometryOf(items);
    bool changed = false;
    for (int i = 0; i < after.size(); ++i) {
        if (!sameGeometry(before.at(i), after.at(i))) {
            changed = true;
            break;
        }
    }
    if (changed)
        m_stack.push(new TransformCommand(&page(), items, before, after));
    notifyInspector();
}

void Canvas::setSelectedRotation(double degrees)
{
    if (m_selection.isEmpty())
        return;
    QVector<ShapeItem *> items;
    for (ShapeItem *item : page().items) {
        if (m_selection.contains(item) && !item->locked)
            items.append(item);
    }
    if (items.isEmpty())
        return;
    const QVector<ItemGeometry> before = captureGeometryOf(items);
    double normalized = std::fmod(degrees, 360.0);
    if (normalized < 0)
        normalized += 360.0;
    for (ShapeItem *item : items)
        item->rotation = normalized;
    const QVector<ItemGeometry> after = captureGeometryOf(items);
    m_stack.push(new TransformCommand(&page(), items, before, after));
    notifyInspector();
}

void Canvas::setSelectedFill(const QColor &color)
{
    if (!color.isValid())
        return;
    applyToSelectedShapes([&color](ShapeStyle &style) {
        style.fill = color;
        style.filled = color.alpha() > 0;
    });
}

void Canvas::setSelectedStroke(const QColor &color)
{
    if (!color.isValid())
        return;
    applyToSelectedShapes([&color](ShapeStyle &style) { style.stroke = color; });
}

void Canvas::setSelectedShapeLineWidth(double width)
{
    applyToSelectedShapes([width](ShapeStyle &style) {
        style.lineWidth = std::clamp(width, 0.2, 40.0);
    });
}

void Canvas::setSelectedShapeLineStyle(Qt::PenStyle style)
{
    applyToSelectedShapes([style](ShapeStyle &s) { s.lineStyle = style; });
}

void Canvas::setSelectedFilled(bool filled)
{
    applyToSelectedShapes([filled](ShapeStyle &style) { style.filled = filled; });
}

void Canvas::setSelectedRadius(double radius)
{
    applyToSelectedShapes([radius](ShapeStyle &style) {
        style.radius = std::clamp(radius, 0.0, 200.0);
    });
}

void Canvas::setSelectedShadow(bool on)
{
    applyToSelectedShapes([on](ShapeStyle &style) { style.shadow = on; });
}

void Canvas::setSelectedLocked(bool locked)
{
    QVector<ShapeItem *> items = selectedShapes();
    if (items.isEmpty())
        return;
    QVector<ItemFlagsCommand::Flags> before, after;
    for (ShapeItem *item : items) {
        before.append({item->locked, item->hidden, item->groupId});
        after.append({locked, item->hidden, item->groupId});
    }
    m_stack.push(new ItemFlagsCommand(items, before, after,
                                      locked ? QStringLiteral("锁定图元")
                                             : QStringLiteral("解锁图元")));
    notifyInspector();
}

void Canvas::setSelectedHidden(bool hidden)
{
    QVector<ShapeItem *> items = selectedShapes();
    if (items.isEmpty())
        return;
    QVector<ItemFlagsCommand::Flags> before, after;
    for (ShapeItem *item : items) {
        before.append({item->locked, item->hidden, item->groupId});
        after.append({item->locked, hidden, item->groupId});
    }
    m_stack.push(new ItemFlagsCommand(items, before, after,
                                      hidden ? QStringLiteral("隐藏图元")
                                             : QStringLiteral("显示图元")));
    if (hidden) {
        m_selection.clear();
        emit selectionChanged(selectionCount());
    }
    notifyInspector();
}

void Canvas::groupSelection()
{
    QVector<ShapeItem *> items = selectedShapes();
    if (items.size() < 2) {
        emit notification(QStringLiteral("请选中至少两个图形再组合"));
        return;
    }
    const QString groupId = QStringLiteral("g-") + ShapeItem::makeId();
    QVector<ItemFlagsCommand::Flags> before, after;
    for (ShapeItem *item : items) {
        before.append({item->locked, item->hidden, item->groupId});
        after.append({item->locked, item->hidden, groupId});
    }
    m_stack.push(new ItemFlagsCommand(items, before, after, QStringLiteral("组合")));
    notifyInspector();
    emit notification(QStringLiteral("已组合 %1 个图形").arg(items.size()));
}

void Canvas::ungroupSelection()
{
    QVector<ShapeItem *> items = selectedShapes();
    bool any = false;
    for (ShapeItem *item : items) {
        if (!item->groupId.isEmpty()) {
            any = true;
            break;
        }
    }
    if (!any) {
        emit notification(QStringLiteral("请选中已组合的图形"));
        return;
    }
    QVector<ItemFlagsCommand::Flags> before, after;
    for (ShapeItem *item : items) {
        before.append({item->locked, item->hidden, item->groupId});
        after.append({item->locked, item->hidden, QString()});
    }
    m_stack.push(new ItemFlagsCommand(items, before, after, QStringLiteral("取消组合")));
    notifyInspector();
    emit notification(QStringLiteral("已取消组合"));
}

void Canvas::setSelectedTextContent(const QString &text)
{
    ShapeItem *item = singleSelection();
    if (!item || item->locked)
        return;
    if (item->text != text) {
        m_stack.push(new SetTextCommand(item, item->text, text));
        emit textCountChanged(textCharCount());
        notifyInspector();
    }
}

void Canvas::setConnectorStroke(const QColor &color)
{
    if (!color.isValid())
        return;
    applyToSelectedConnector([&color](SetConnectorStyleCommand::Look &look) {
        look.style.stroke = color;
    });
}

void Canvas::setConnectorRoute(int route)
{
    applyToSelectedConnector([route](SetConnectorStyleCommand::Look &look) {
        look.route = std::clamp(route, 0, 2);
    });
}

void Canvas::setConnectorLabel(const QString &label)
{
    applyToSelectedConnector([&label](SetConnectorStyleCommand::Look &look) {
        look.label = label;
    });
}

void Canvas::setConnectorLabelBg(const QColor &color)
{
    if (!color.isValid())
        return;
    applyToSelectedConnector([&color](SetConnectorStyleCommand::Look &look) {
        look.labelBg = color;
    });
}

void Canvas::undo()
{
    if (!m_stack.canUndo())
        return;
    clearAiReveal();
    clearHover();
    m_stack.undo();
    m_doc.setCurrentIndex(m_doc.currentIndex());
    pruneSelection();
    emit pagesChanged();
    emit currentPageChanged(m_doc.currentIndex());
    emit inspectorChanged();
    updateScrollBars();
    emit notification(QStringLiteral("已撤销"));
}

void Canvas::redo()
{
    if (!m_stack.canRedo())
        return;
    clearAiReveal();
    clearHover();
    m_stack.redo();
    m_doc.setCurrentIndex(m_doc.currentIndex());
    pruneSelection();
    emit pagesChanged();
    emit currentPageChanged(m_doc.currentIndex());
    emit inspectorChanged();
    updateScrollBars();
    emit notification(QStringLiteral("已重做"));
}

void Canvas::setCurrentPage(int index)
{
    if (index < 0 || index >= m_doc.pageCount() || index == m_doc.currentIndex())
        return;
    if (m_editingItem)
        commitTextEditing();
    clearHover();
    m_pageViews.insert(m_doc.currentIndex(), {m_zoom, m_viewOffset, m_viewInitialized});
    m_doc.setCurrentIndex(index);
    m_selection.clear();
    m_selectedConnector = nullptr;
    if (m_pageViews.contains(index) && m_pageViews.value(index).valid) {
        const PageViewState state = m_pageViews.value(index);
        m_zoom = state.zoom;
        m_viewOffset = state.viewOffset;
        m_viewInitialized = true;
        updateScrollBars();
        emit zoomChanged(m_zoom);
    } else {
        centerPage();
    }
    notifyCounts();
    emit currentPageChanged(m_doc.currentIndex());
    viewport()->update();
}

void Canvas::addPage()
{
    auto *p = new Page();
    p->name = m_doc.uniquePageName();
    // 新页继承当前页的页面设置
    p->size = page().size;
    p->background = page().background;
    p->gridSize = page().gridSize;
    p->gridVisible = page().gridVisible;
    p->snapToGrid = page().snapToGrid;

    const int index = m_doc.pageCount();
    m_stack.push(new AddPageCommand(&m_doc, p, index));
    m_doc.setCurrentIndex(index);

    m_selection.clear();
    m_selectedConnector = nullptr;
    updateScrollBars();
    notifyCounts();
    emit pagesChanged();
    emit currentPageChanged(index);
    emit notification(QStringLiteral("已新建页面「%1」").arg(p->name));
}

void Canvas::duplicateCurrentPage()
{
    if (m_editingItem)
        commitTextEditing();

    const QJsonObject json = DocumentIO::pageToJson(page());
    auto *copy = new Page();
    QString error;
    if (!DocumentIO::pageFromJson(json, copy, &error)) {
        delete copy;
        return;
    }
    copy->name = m_doc.uniquePageName();

    const int index = m_doc.pageCount();
    m_stack.push(new AddPageCommand(&m_doc, copy, index));
    m_doc.setCurrentIndex(index);

    m_selection.clear();
    m_selectedConnector = nullptr;
    updateScrollBars();
    notifyCounts();
    emit pagesChanged();
    emit currentPageChanged(index);
    emit notification(QStringLiteral("已复制为「%1」").arg(copy->name));
}

void Canvas::removePage(int index)
{
    if (m_doc.pageCount() <= 1) {
        emit notification(QStringLiteral("至少保留一个页面"));
        return;
    }
    if (index < 0 || index >= m_doc.pageCount())
        return;
    if (m_editingItem)
        commitTextEditing();

    m_stack.push(new RemovePageCommand(&m_doc, index));
    m_doc.setCurrentIndex(std::min(index, m_doc.pageCount() - 1));

    m_selection.clear();
    m_selectedConnector = nullptr;
    updateScrollBars();
    notifyCounts();
    emit pagesChanged();
    emit currentPageChanged(m_doc.currentIndex());
    emit notification(QStringLiteral("已删除页面"));
    setModified(true);
}

void Canvas::renamePage(int index, const QString &name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty() || m_doc.pageName(index) == trimmed)
        return;
    m_stack.push(new RenamePageCommand(&m_doc, index, m_doc.pageName(index), trimmed));
    emit pagesChanged();
    emit inspectorChanged();
    setModified(true);
}

void Canvas::movePage(int from, int to)
{
    if (from < 0 || to < 0 || from >= m_doc.pageCount() || to >= m_doc.pageCount()
        || from == to)
        return;
    m_stack.push(new MovePageCommand(&m_doc, from, to));
    emit pagesChanged();
    emit currentPageChanged(m_doc.currentIndex());
    emit inspectorChanged();
}

void Canvas::selectAll()
{
    QSet<ShapeItem *> all;
    for (ShapeItem *item : page().items)
        all.insert(item);
    setSelection(all);
}

void Canvas::beginShapeTool(shapes::Kind kind)
{
    clearHover();
    m_tool = Tool::DrawShape;
    m_drawKind = kind;
    viewport()->setCursor(Qt::CrossCursor);
    emit notification(QStringLiteral("在画布上拖拽绘制「%1」").arg(shapes::label(kind)));
}

void Canvas::beginConnectorTool()
{
    m_tool = Tool::DrawConnector;
    viewport()->setCursor(Qt::CrossCursor);
    emit notification(QStringLiteral("从一个图形拖到另一个图形创建连接线"));
}

void Canvas::setConnectorLineWidth(double width)
{
    m_connWidth = width;
    applyToSelectedConnector([width](SetConnectorStyleCommand::Look &look) {
        look.style.lineWidth = std::clamp(width, 0.2, 40.0);
    });
}

void Canvas::setConnectorLineStyle(Qt::PenStyle style)
{
    m_connLineStyle = style;
    applyToSelectedConnector([style](SetConnectorStyleCommand::Look &look) {
        look.style.lineStyle = style;
    });
}

void Canvas::setConnectorArrows(int startStyle, int endStyle)
{
    m_connStartArrow = startStyle;
    m_connEndArrow = endStyle;
    applyToSelectedConnector([startStyle, endStyle](SetConnectorStyleCommand::Look &look) {
        look.startArrow = startStyle;
        look.endArrow = endStyle;
    });
}

void Canvas::cancelTool()
{
    clearHover();
    m_tool = Tool::Select;
    m_mode = Mode::Idle;
    m_drawPreview = QRectF();
    m_rubberRect = QRectF();
    m_connDraft = false;
    m_connFromItem = nullptr;
    m_connHoverItem = nullptr;
    m_connHoverAnchor = -1;
    viewport()->setCursor(Qt::ArrowCursor);
    viewport()->update();
}

// ---------------------------------------------------------------- 增删改

void Canvas::deleteSelection()
{
    QVector<ShapeItem *> shapes;
    QVector<Connector *> connectors;

    if (m_selectedConnector)
        connectors.append(m_selectedConnector);

    for (ShapeItem *item : page().items) {
        if (m_selection.contains(item) && !item->locked)
            shapes.append(item);
    }

    // 删除图形时连带删除挂在它上面的连接线
    for (ShapeItem *item : shapes) {
        for (Connector *connector : page().connectorsOf(item->id)) {
            if (!connectors.contains(connector))
                connectors.append(connector);
        }
    }

    if (shapes.isEmpty() && connectors.isEmpty()) {
        emit notification(QStringLiteral("请先选中可删除的图元（锁定的图元无法删除）"));
        return;
    }

    m_stack.push(new RemoveItemsCommand(&page(), shapes, connectors));
    clearHover();
    m_selection.clear();
    m_selectedConnector = nullptr;

    emit notification(QStringLiteral("已删除 %1 个对象").arg(shapes.size() + connectors.size()));
    notifyCounts();
}

void Canvas::copySelection()
{
    if (m_selection.isEmpty()) {
        if (m_selectedConnector)
            emit notification(QStringLiteral("连接线暂不支持复制"));
        return;
    }

    qDeleteAll(m_clipboard);
    m_clipboard.clear();
    qDeleteAll(m_clipboardConnectors);
    m_clipboardConnectors.clear();
    m_clipboardSourceIds.clear();

    QSet<QString> selectedIds;
    for (ShapeItem *item : page().items) {
        if (m_selection.contains(item)) {
            m_clipboard.append(item->clone());
            m_clipboardSourceIds.append(item->id);
            selectedIds.insert(item->id);
        }
    }
    for (Connector *connector : page().connectors) {
        if (selectedIds.contains(connector->from.itemId)
            && selectedIds.contains(connector->to.itemId)) {
            m_clipboardConnectors.append(connector->clone());
        }
    }
    emit notification(QStringLiteral("已复制 %1 个图元").arg(m_clipboard.size()));
}

void Canvas::cutSelection()
{
    if (m_selection.isEmpty())
        return;
    copySelection();
    deleteSelection();
}

void Canvas::pasteClipboard()
{
    if (m_clipboard.isEmpty()) {
        emit notification(QStringLiteral("剪贴板为空"));
        return;
    }

    QVector<ShapeItem *> pasted;
    pasted.reserve(m_clipboard.size());
    QHash<QString, QString> idMap;
    QHash<QString, QString> groupMap;
    for (int i = 0; i < m_clipboard.size(); ++i) {
        ShapeItem *item = m_clipboard.at(i)->clone();
        item->rect.translate(20, 20);
        item->locked = false;
        if (!item->groupId.isEmpty()) {
            if (!groupMap.contains(item->groupId))
                groupMap.insert(item->groupId,
                                QStringLiteral("g-") + ShapeItem::makeId());
            item->groupId = groupMap.value(item->groupId);
        }
        const QString oldId = i < m_clipboardSourceIds.size() ? m_clipboardSourceIds.at(i)
                                                              : QString();
        if (!oldId.isEmpty())
            idMap.insert(oldId, item->id);
        pasted.append(item);
    }

    QVector<Connector *> pastedConnectors;
    for (Connector *source : m_clipboardConnectors) {
        Connector *connector = source->clone();
        connector->id = Connector::makeId();
        if (connector->from.attached()) {
            if (!idMap.contains(connector->from.itemId))
                continue;
            connector->from.itemId = idMap.value(connector->from.itemId);
        } else {
            connector->from.freePos += QPointF(20, 20);
        }
        if (connector->to.attached()) {
            if (!idMap.contains(connector->to.itemId))
                continue;
            connector->to.itemId = idMap.value(connector->to.itemId);
        } else {
            connector->to.freePos += QPointF(20, 20);
        }
        pastedConnectors.append(connector);
    }

    m_stack.push(new AddItemsCommand(&page(), pasted, pastedConnectors));

    QSet<ShapeItem *> selection;
    for (ShapeItem *item : pasted)
        selection.insert(item);
    setSelection(selection);
    emit itemCountChanged(page().items.size());
    emit notification(QStringLiteral("已粘贴 %1 个图元").arg(pasted.size()));
    viewport()->update();
}

void Canvas::duplicateSelection()
{
    if (m_selection.isEmpty())
        return;

    QVector<ShapeItem *> copies;
    QHash<QString, QString> idMap;
    QHash<QString, QString> groupMap;
    QSet<QString> selectedIds;
    for (ShapeItem *source : page().items) {
        if (!m_selection.contains(source))
            continue;
        selectedIds.insert(source->id);
        ShapeItem *item = source->clone();
        item->rect.translate(20, 20);
        item->locked = false;
        if (!item->groupId.isEmpty()) {
            if (!groupMap.contains(item->groupId))
                groupMap.insert(item->groupId,
                                QStringLiteral("g-") + ShapeItem::makeId());
            item->groupId = groupMap.value(item->groupId);
        }
        idMap.insert(source->id, item->id);
        copies.append(item);
    }

    QVector<Connector *> copiesConnectors;
    for (Connector *source : page().connectors) {
        if (!selectedIds.contains(source->from.itemId)
            || !selectedIds.contains(source->to.itemId))
            continue;
        Connector *connector = source->clone();
        connector->id = Connector::makeId();
        connector->from.itemId = idMap.value(connector->from.itemId);
        connector->to.itemId = idMap.value(connector->to.itemId);
        copiesConnectors.append(connector);
    }

    m_stack.push(new AddItemsCommand(&page(), copies, copiesConnectors));

    QSet<ShapeItem *> selection;
    for (ShapeItem *item : copies)
        selection.insert(item);
    setSelection(selection);
    emit itemCountChanged(page().items.size());
    emit inspectorChanged();
    viewport()->update();
}

void Canvas::showAllHidden()
{
    QVector<ShapeItem *> items;
    QVector<ItemFlagsCommand::Flags> before, after;
    for (ShapeItem *item : page().items) {
        if (!item->hidden)
            continue;
        items.append(item);
        before.append({item->locked, true, item->groupId});
        after.append({item->locked, false, item->groupId});
    }
    if (items.isEmpty()) {
        emit notification(QStringLiteral("没有隐藏的图元"));
        return;
    }
    m_stack.push(new ItemFlagsCommand(items, before, after, QStringLiteral("显示全部隐藏图元")));
    notifyInspector();
}

void Canvas::raiseSelection()
{
    if (m_selection.isEmpty())
        return;
    const QVector<ShapeItem *> before = page().items;
    for (int i = page().items.size() - 1; i >= 0; --i) {
        if (m_selection.contains(page().items.at(i)))
            page().raiseOne(page().items.at(i));
    }
    if (page().items != before)
        m_stack.push(new OrderCommand(&page(), before, page().items));
    viewport()->update();
}

void Canvas::lowerSelection()
{
    if (m_selection.isEmpty())
        return;
    const QVector<ShapeItem *> before = page().items;
    for (ShapeItem *item : page().items) {
        if (m_selection.contains(item))
            page().lowerOne(item);
    }
    if (page().items != before)
        m_stack.push(new OrderCommand(&page(), before, page().items));
    viewport()->update();
}

void Canvas::bringSelectionToFront()
{
    if (m_selection.isEmpty())
        return;
    const QVector<ShapeItem *> before = page().items;
    for (ShapeItem *item : m_selection)
        page().bringToFront(item);
    if (page().items != before)
        m_stack.push(new OrderCommand(&page(), before, page().items));
    viewport()->update();
}

void Canvas::sendSelectionToBack()
{
    if (m_selection.isEmpty())
        return;
    const QVector<ShapeItem *> before = page().items;
    QVector<ShapeItem *> ordered;
    for (ShapeItem *item : page().items) {
        if (m_selection.contains(item))
            ordered.append(item);
    }
    for (ShapeItem *item : ordered)
        page().sendToBack(item);
    if (page().items != before)
        m_stack.push(new OrderCommand(&page(), before, page().items));
    viewport()->update();
}

void Canvas::nudgeSelection(const QPointF &delta)
{
    if (m_selection.isEmpty())
        return;

    QVector<ShapeItem *> items;
    for (ShapeItem *item : page().items) {
        if (m_selection.contains(item))
            items.append(item);
    }

    const QVector<ItemGeometry> before = captureGeometryOf(items);
    for (ShapeItem *item : items)
        item->rect.translate(delta);
    const QVector<ItemGeometry> after = captureGeometryOf(items);

    m_stack.push(new TransformCommand(&page(), items, before, after, true));
    viewport()->update();
}

// ---------------------------------------------------------------- 事件

void Canvas::resizeEvent(QResizeEvent *event)
{
    if (m_editingItem)
        commitTextEditing();
    QAbstractScrollArea::resizeEvent(event);
    const QSize vp = viewport()->size();
    if (!vp.isEmpty()) {
        if (!m_viewInitialized) {
            centerPage();
        } else if (!m_lastViewportSize.isEmpty() && vp != m_lastViewportSize) {
            m_viewOffset += QPointF((vp.width() - m_lastViewportSize.width()) / 2.0,
                                    (vp.height() - m_lastViewportSize.height()) / 2.0);
            m_lastViewportSize = vp;
            updateScrollBars();
            viewport()->update();
        } else {
            m_lastViewportSize = vp;
            updateScrollBars();
        }
    }
}

void Canvas::wheelEvent(QWheelEvent *event)
{
    if (m_editingItem)
        commitTextEditing();

    if (event->modifiers() & (Qt::ControlModifier | Qt::MetaModifier)) {
        const double factor = std::pow(kWheelZoomFactor, event->angleDelta().y());
        setZoom(m_zoom * factor, event->position());
        event->accept();
        return;
    }

    const QPoint pixel = event->pixelDelta();
    if (!pixel.isNull()) {
        panBy(QPointF(pixel.x(), pixel.y()));
        event->accept();
        return;
    }

    const QPoint angle = event->angleDelta();
    if (event->modifiers() & Qt::ShiftModifier) {
        const int delta = angle.y() != 0 ? angle.y() : angle.x();
        panBy(QPointF(delta, 0.0));
    } else {
        panBy(QPointF(angle.x(), angle.y()));
    }

    event->accept();
}

void Canvas::mousePressEvent(QMouseEvent *event)
{
    const bool panRequested = event->button() == Qt::MiddleButton
                              || (event->button() == Qt::LeftButton && m_spaceDown);
    if (panRequested) {
        if (m_editingItem)
            commitTextEditing();
        clearHover();
        m_panning = true;
        m_panLastPos = event->position();
        viewport()->setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }

    if (event->button() == Qt::RightButton) {
        m_rightPressed = true;
        m_rightDragged = false;
        m_suppressContextMenu = false;
        m_rightPressPos = event->position();
        m_panLastPos = event->position();
        event->accept();
        return;
    }

    if (event->button() != Qt::LeftButton) {
        QAbstractScrollArea::mousePressEvent(event);
        return;
    }

    setFocus(Qt::MouseFocusReason);

    const ViewTransform vt = viewTransform();
    const QPointF viewPoint = event->position();
    const QPointF world = vt.mapToWorld(viewPoint);

    // 绘制模式
    if (m_tool == Tool::DrawShape) {
        m_mode = Mode::Drawing;
        m_drawStart = world;
        m_drawPreview = QRectF(world, QSizeF(0, 0));
        event->accept();
        return;
    }

    // 连线模式：从图形锚点拖到另一个图形
    if (m_tool == Tool::DrawConnector) {
        clearHover();
        m_mode = Mode::DrawingConnector;
        m_connDraft = true;
        m_connCurrent = world;
        m_connHoverItem = nullptr;
        m_connHoverAnchor = -1;
        if (ShapeItem *source = page().hitTest(world, 3.0 / m_zoom)) {
            m_connFromItem = source;
            m_connFromAnchor = nearestAnchor(source, world);
        } else {
            m_connFromItem = nullptr;
            m_connFromAnchor = -1;
            m_connFromFree = world;
        }
        viewport()->update();
        event->accept();
        return;
    }

    // 控制点优先
    const int handle = hitHandle(viewPoint);
    if (handle >= 0) {
        ShapeItem *item = singleSelection();
        beginTransformCapture();
        m_primaryStartRect = item->rect;
        m_startCenter = item->rect.center();
        m_startRotation = item->rotation;
        m_pressWorld = world;
        if (handle == 8) {
            m_mode = Mode::Rotating;
            m_pressAngle = std::atan2(world.y() - m_startCenter.y(),
                                      world.x() - m_startCenter.x())
                           * 180.0 / M_PI;
        } else {
            m_mode = Mode::Resizing;
            m_activeHandle = handle;
        }
        event->accept();
        return;
    }

    // 点击选中图形四边的“＋”按钮：在该方向生成相邻同类图形并连线
    if (m_tool == Tool::Select && m_selection.size() == 1) {
        if (ShapeItem *single = singleSelection()) {
            if (!single->locked) {
                const QVector<QPointF> pluses = plusButtonViewPoints(single);
                for (int i = 0; i < pluses.size(); ++i) {
                    if (QLineF(pluses.at(i), viewPoint).length() <= 9.0) {
                        quickAddAdjacent(single, i);
                        event->accept();
                        return;
                    }
                }
            }
        }
    }

    // 悬停锚点直接拖出连接线（无需先点“连线”工具）
    if ((m_tool == Tool::Select || m_tool == Tool::DrawConnector) && m_hoverItem
        && m_hoverAnchor >= 0 && !m_hoverItem->hidden && !m_hoverItem->locked
        && !(event->modifiers() & (Qt::ControlModifier | Qt::MetaModifier))) {
        ShapeItem *source = m_hoverItem;
        const int anchor = m_hoverAnchor;
        startConnectorFromAnchor(source, anchor, world);
        event->accept();
        return;
    }

    // 选中正交折线时，拖动中段可调整拐点偏移
    if (m_selectedConnector
        && m_selectedConnector->route == int(RouteStyle::Orthogonal)) {
        const QPointF s = m_selectedConnector->startPoint(page());
        const QPointF e = m_selectedConnector->endPoint(page());
        const double dx = e.x() - s.x();
        const double dy = e.y() - s.y();
        const bool horizontalFirst = m_selectedConnector->from.attached()
                                         ? (m_selectedConnector->from.anchor == 1
                                            || m_selectedConnector->from.anchor == 3)
                                         : std::abs(dx) >= std::abs(dy);
        bool nearMiddle = false;
        if (std::abs(dx) >= 0.5 && std::abs(dy) >= 0.5) {
            const double tol = 8.0 / m_zoom;
            if (horizontalFirst) {
                const double midX = s.x() + dx / 2.0 + m_selectedConnector->bendOffset;
                nearMiddle = std::abs(world.x() - midX) <= tol
                             && world.y() >= std::min(s.y(), e.y()) - tol
                             && world.y() <= std::max(s.y(), e.y()) + tol;
            } else {
                const double midY = s.y() + dy / 2.0 + m_selectedConnector->bendOffset;
                nearMiddle = std::abs(world.y() - midY) <= tol
                             && world.x() >= std::min(s.x(), e.x()) - tol
                             && world.x() <= std::max(s.x(), e.x()) + tol;
            }
        }
        if (nearMiddle) {
            m_mode = Mode::AdjustBend;
            m_pressWorld = world;
            m_bendStartOffset = m_selectedConnector->bendOffset;
            m_bendLookBefore = SetConnectorStyleCommand::capture(m_selectedConnector);
            event->accept();
            return;
        }
    }

    // 命中图元
    ShapeItem *hit = page().hitTest(world, 3.0 / m_zoom);
    if (hit) {
        const bool additive = event->modifiers() & (Qt::ControlModifier | Qt::MetaModifier);
        if (additive)
            toggleSelected(hit);
        else if (!m_selection.contains(hit))
            selectOnly(hit);

        if (hit->locked) {
            event->accept();
            return;
        }

        beginTransformCapture();
        m_mode = Mode::Moving;
        m_pressWorld = world;
        m_startRects.clear();
        for (ShapeItem *item : m_selection) {
            if (!item->locked)
                m_startRects.insert(item, item->rect);
        }
        m_primaryStartRect = hit->rect;
        event->accept();
        return;
    }

    // 未命中图元时再检查连接线
    if (Connector *connector = page().hitTestConnector(world, 6.0 / m_zoom)) {
        selectConnector(connector);
        event->accept();
        return;
    }

    // 空白处：框选
    if (!(event->modifiers() & (Qt::ControlModifier | Qt::MetaModifier)))
        setSelection({});
    m_mode = Mode::RubberBand;
    m_rubberStart = world;
    m_rubberRect = QRectF(world, QSizeF(0, 0));
    event->accept();
}

void Canvas::mouseMoveEvent(QMouseEvent *event)
{
    if (m_panning) {
        const QPointF delta = event->position() - m_panLastPos;
        m_panLastPos = event->position();
        panBy(delta);
        event->accept();
        return;
    }

    if (m_rightPressed && (event->buttons() & Qt::RightButton)) {
        const QPointF pos = event->position();
        if (!m_rightDragged && (pos - m_rightPressPos).manhattanLength() >= 4.0) {
            if (m_editingItem)
                commitTextEditing();
            clearHover();
            m_rightDragged = true;
            m_suppressContextMenu = true;
            viewport()->setCursor(Qt::ClosedHandCursor);
        }
        if (m_rightDragged) {
            const QPointF delta = pos - m_panLastPos;
            m_panLastPos = pos;
            panBy(delta);
            event->accept();
            return;
        }
    }

    const ViewTransform vt = viewTransform();
    const QPointF world = vt.mapToWorld(event->position());

    switch (m_mode) {
    case Mode::Drawing:
        m_drawPreview = QRectF(m_drawStart, world).normalized();
        viewport()->update();
        break;

    case Mode::DrawingConnector: {
        m_connCurrent = world;
        ShapeItem *targetItem = nullptr;
        int targetAnchor = -1;
        if (findConnectorTarget(world, &targetItem, &targetAnchor)) {
            m_connHoverItem = targetItem;
            m_connHoverAnchor = targetAnchor;
        } else {
            m_connHoverItem = nullptr;
            m_connHoverAnchor = -1;
        }
        viewport()->update();
        break;
    }

    case Mode::Moving: {
        QPointF delta = world - m_pressWorld;
        m_guideXValid = false;
        m_guideYValid = false;

        if (!(event->modifiers() & Qt::AltModifier)) {
            const QRectF moved = m_primaryStartRect.translated(delta);
            const double threshold = 5.0 / m_zoom;

            // 智能辅助线：拖动框的左/中/右、上/中/下 吸附到其他图元的对应线
            auto findSnap = [&](bool horizontal, double *adjust, double *guide) -> bool {
                double movedVals[3];
                if (horizontal) {
                    movedVals[0] = moved.left();
                    movedVals[1] = moved.center().x();
                    movedVals[2] = moved.right();
                } else {
                    movedVals[0] = moved.top();
                    movedVals[1] = moved.center().y();
                    movedVals[2] = moved.bottom();
                }

                bool found = false;
                double best = threshold;
                for (ShapeItem *other : page().items) {
                    if (m_selection.contains(other))
                        continue;
                    const QRectF r = other->rect;
                    double otherVals[3];
                    if (horizontal) {
                        otherVals[0] = r.left();
                        otherVals[1] = r.center().x();
                        otherVals[2] = r.right();
                    } else {
                        otherVals[0] = r.top();
                        otherVals[1] = r.center().y();
                        otherVals[2] = r.bottom();
                    }
                    for (double mv : movedVals) {
                        for (double ov : otherVals) {
                            const double diff = ov - mv;
                            if (std::abs(diff) < best) {
                                best = std::abs(diff);
                                *adjust = diff;
                                *guide = ov;
                                found = true;
                            }
                        }
                    }
                }
                return found;
            };

            double adjustX = 0, adjustY = 0, guideX = 0, guideY = 0;
            if (findSnap(true, &adjustX, &guideX)) {
                delta.rx() += adjustX;
                m_guideX = guideX;
                m_guideXValid = true;
            } else if (page().hasSnap()) {
                const double snappedLeft = page().snapped(moved.left());
                delta.rx() += snappedLeft - moved.left();
            }

            if (findSnap(false, &adjustY, &guideY)) {
                delta.ry() += adjustY;
                m_guideY = guideY;
                m_guideYValid = true;
            } else if (page().hasSnap()) {
                const double snappedTop = page().snapped(moved.top());
                delta.ry() += snappedTop - moved.top();
            }
        }

        for (auto it = m_startRects.constBegin(); it != m_startRects.constEnd(); ++it)
            it.key()->rect = it.value().translated(delta);
        viewport()->update();
        break;
    }

    case Mode::Resizing: {
        ShapeItem *item = singleSelection();
        if (!item)
            break;

        // 把鼠标位置换算到"以起始中心为基准、未旋转"的局部坐标
        QTransform inverse;
        inverse.translate(m_startCenter.x(), m_startCenter.y());
        inverse.rotate(-m_startRotation);
        inverse.translate(-m_startCenter.x(), -m_startCenter.y());
        const QPointF local = inverse.map(world);

        QRectF r = m_primaryStartRect;
        switch (m_activeHandle) {
        case 0: r.setTopLeft(local); break;
        case 1: r.setTop(local.y()); break;
        case 2: r.setTopRight(local); break;
        case 3: r.setRight(local.x()); break;
        case 4: r.setBottomRight(local); break;
        case 5: r.setBottom(local.y()); break;
        case 6: r.setBottomLeft(local); break;
        case 7: r.setLeft(local.x()); break;
        default: break;
        }

        r = r.normalized();
        if (r.width() < kMinItemSize)
            r.setWidth(kMinItemSize);
        if (r.height() < kMinItemSize)
            r.setHeight(kMinItemSize);

        if (!(event->modifiers() & Qt::AltModifier))
            r = page().snappedRect(r);

        item->rect = r;
        viewport()->update();
        break;
    }

    case Mode::Rotating: {
        ShapeItem *item = singleSelection();
        if (!item)
            break;
        double angle = std::atan2(world.y() - m_startCenter.y(),
                                  world.x() - m_startCenter.x())
                       * 180.0 / M_PI;
        if (!(event->modifiers() & Qt::AltModifier))
            angle = std::round(angle / 15.0) * 15.0;
        item->rotation = std::fmod(m_startRotation + angle - m_pressAngle + 360.0, 360.0);
        viewport()->update();
        break;
    }

    case Mode::RubberBand:
        m_rubberRect = QRectF(m_rubberStart, world).normalized();
        viewport()->update();
        break;

    case Mode::DragGuideH:
        m_draftGuidePos = world.y();
        viewport()->update();
        break;

    case Mode::DragGuideV:
        m_draftGuidePos = world.x();
        viewport()->update();
        break;

    case Mode::AdjustBend: {
        if (!m_selectedConnector)
            break;
        const QPointF s = m_selectedConnector->startPoint(page());
        const QPointF e = m_selectedConnector->endPoint(page());
        const double dx = e.x() - s.x();
        const double dy = e.y() - s.y();
        const bool horizontalFirst = m_selectedConnector->from.attached()
                                         ? (m_selectedConnector->from.anchor == 1
                                            || m_selectedConnector->from.anchor == 3)
                                         : std::abs(dx) >= std::abs(dy);
        const QPointF delta = world - m_pressWorld;
        m_selectedConnector->bendOffset = m_bendStartOffset
                                          + (horizontalFirst ? delta.x() : delta.y());
        viewport()->update();
        break;
    }

    case Mode::Idle:
        updateHoverAt(event->position(), world);
        updateHoverCursor(event->position());
        break;
    }

    event->accept();
}

void Canvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::RightButton && m_rightPressed) {
        const bool dragged = m_rightDragged;
        m_rightPressed = false;
        m_rightDragged = false;
        if (dragged) {
            m_suppressContextMenu = true;
            viewport()->setCursor(m_spaceDown ? Qt::OpenHandCursor : Qt::ArrowCursor);
        }
        event->accept();
        return;
    }

    if (m_panning) {
        m_panning = false;
        viewport()->setCursor(m_spaceDown ? Qt::OpenHandCursor : Qt::ArrowCursor);
        event->accept();
        return;
    }

    if (m_mode == Mode::Drawing) {
        QRectF rect = m_drawPreview.normalized();
        if (rect.width() < 8 || rect.height() < 8) {
            const QSizeF size = defaultSize(m_drawKind);
            rect = QRectF(m_drawStart - QPointF(size.width() / 2, size.height() / 2), size);
        }
        rect = page().snappedRect(rect);

        auto *item = new ShapeItem(m_drawKind, rect);
        applyTextDefaults(item);
        m_stack.push(new AddItemsCommand(&page(), {item}, {}));
        setSelection({item});
        m_tool = Tool::Select;
        m_mode = Mode::Idle;
        m_drawPreview = QRectF();
        viewport()->setCursor(Qt::ArrowCursor);
        emit notification(QStringLiteral("已添加「%1」").arg(shapes::label(m_drawKind)));
        notifyCounts();
        event->accept();
        return;
    }

    if (m_mode == Mode::DrawingConnector) {
        finishConnector(viewTransform().mapToWorld(event->position()));
        event->accept();
        return;
    }

    if (m_mode == Mode::RubberBand) {
        const QVector<ShapeItem *> hits = page().itemsIntersecting(m_rubberRect);
        QSet<ShapeItem *> selection = (event->modifiers()
                                       & (Qt::ControlModifier | Qt::MetaModifier))
                                          ? m_selection
                                          : QSet<ShapeItem *>();
        for (ShapeItem *item : hits)
            selection.insert(item);
        setSelection(selection);
    }

    if (m_mode == Mode::Moving || m_mode == Mode::Resizing || m_mode == Mode::Rotating)
        pushTransformCommand();
    if (m_mode == Mode::AdjustBend && m_selectedConnector) {
        const auto after = SetConnectorStyleCommand::capture(m_selectedConnector);
        if (std::abs(after.bendOffset - m_bendLookBefore.bendOffset) > 0.01)
            m_stack.push(new SetConnectorStyleCommand(m_selectedConnector, m_bendLookBefore,
                                                      after));
        emit inspectorChanged();
    }
    if (m_mode == Mode::DragGuideH || m_mode == Mode::DragGuideV) {
        const bool horizontal = m_mode == Mode::DragGuideH;
        const double pos = horizontal ? m_draftGuidePos : m_draftGuidePos;
        if (horizontal)
            page().guidesH.append(pos);
        else
            page().guidesV.append(pos);
        m_draftGuideValid = false;
        setModified(true);
        emit inspectorChanged();
    }

    m_guideXValid = false;
    m_guideYValid = false;
    m_mode = Mode::Idle;
    m_activeHandle = -1;
    m_rubberRect = QRectF();
    m_startRects.clear();
    viewport()->update();
    event->accept();
}

void Canvas::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QAbstractScrollArea::mouseDoubleClickEvent(event);
        return;
    }

    const QPointF world = viewTransform().mapToWorld(event->position());
    if (ShapeItem *item = page().hitTest(world, 3.0 / m_zoom)) {
        if (item->locked) {
            emit notification(QStringLiteral("图元已锁定，无法编辑"));
            event->accept();
            return;
        }
        selectOnly(item);
        beginTextEditing(item);
        event->accept();
        return;
    }
    QAbstractScrollArea::mouseDoubleClickEvent(event);
}

void Canvas::updateHoverCursor(const QPointF &viewPoint)
{
    const int handle = hitHandle(viewPoint);
    if (handle == 8) {
        viewport()->setCursor(Qt::CrossCursor);
        return;
    }
    if (handle >= 0) {
        static const Qt::CursorShape shapes[8] = {
            Qt::SizeFDiagCursor, Qt::SizeVerCursor, Qt::SizeBDiagCursor, Qt::SizeHorCursor,
            Qt::SizeFDiagCursor, Qt::SizeVerCursor, Qt::SizeBDiagCursor, Qt::SizeHorCursor};
        viewport()->setCursor(shapes[handle]);
        return;
    }
    // 鼠标靠近可吸附锚点时变为十字形，可直接拉出连接线
    if (m_hoverAnchor >= 0) {
        viewport()->setCursor(Qt::CrossCursor);
        return;
    }
    if (m_tool == Tool::DrawShape) {
        viewport()->setCursor(Qt::CrossCursor);
        return;
    }
    viewport()->setCursor(Qt::ArrowCursor);
}

void Canvas::leaveEvent(QEvent *event)
{
    clearHover();
    if (m_mode == Mode::Idle)
        viewport()->setCursor(m_tool == Tool::DrawShape ? Qt::CrossCursor : Qt::ArrowCursor);
    QAbstractScrollArea::leaveEvent(event);
}

void Canvas::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasFormat(QStringLiteral("application/x-flowgraph-shape")))
        event->acceptProposedAction();
}

void Canvas::dragMoveEvent(QDragMoveEvent *event)
{
    if (event->mimeData()->hasFormat(QStringLiteral("application/x-flowgraph-shape")))
        event->acceptProposedAction();
}

void Canvas::dropEvent(QDropEvent *event)
{
    event->acceptProposedAction();
}

void Canvas::finishConnector(const QPointF &worldPoint)
{
    Q_UNUSED(worldPoint)

    if (!m_connFromItem || !m_connHoverItem) {
        emit notification(QStringLiteral("连接线需要从一个图形连到另一个图形"));
    } else {
        auto *connector = new Connector();
        connector->from.itemId = m_connFromItem->id;
        connector->from.anchor = m_connFromAnchor;
        connector->to.itemId = m_connHoverItem->id;
        connector->to.anchor = m_connHoverAnchor;
        connector->style.stroke = QColor(0x4E, 0x59, 0x69);
        connector->style.lineWidth = m_connWidth;
        connector->style.lineStyle = m_connLineStyle;
        connector->startArrow = m_connStartArrow;
        connector->endArrow = m_connEndArrow;
        m_stack.push(new AddItemsCommand(&page(), {}, {connector}));
        selectConnector(connector);
        emit notification(QStringLiteral("已添加连接线（%1 → %2）")
                              .arg(m_connFromItem->id.left(4), m_connHoverItem->id.left(4)));
    }

    m_connDraft = false;
    m_connFromItem = nullptr;
    m_connHoverItem = nullptr;
    m_connHoverAnchor = -1;
    m_tool = Tool::Select;
    m_mode = Mode::Idle;
    viewport()->setCursor(Qt::ArrowCursor);
    viewport()->update();
}

void Canvas::paintGuides(QPainter &painter)
{
    const ViewTransform vt = viewTransform();
    painter.save();

    // 用户从标尺拖出的参考线
    QPen guidePen(QColor(0x14, 0xC9, 0xC9, 200), 1.0);
    guidePen.setStyle(Qt::DashLine);
    painter.setPen(guidePen);
    for (double x : page().guidesV) {
        const qreal vx = vt.mapToView(QPointF(x, 0)).x();
        painter.drawLine(QPointF(vx, 0), QPointF(vx, viewport()->height()));
    }
    for (double y : page().guidesH) {
        const qreal vy = vt.mapToView(QPointF(0, y)).y();
        painter.drawLine(QPointF(0, vy), QPointF(viewport()->width(), vy));
    }
    if (m_draftGuideValid) {
        QPen draftPen(QColor(0x36, 0x68, 0xD8), 1.2, Qt::SolidLine);
        painter.setPen(draftPen);
        if (m_draftGuideHorizontal) {
            const qreal vy = vt.mapToView(QPointF(0, m_draftGuidePos)).y();
            painter.drawLine(QPointF(0, vy), QPointF(viewport()->width(), vy));
        } else {
            const qreal vx = vt.mapToView(QPointF(m_draftGuidePos, 0)).x();
            painter.drawLine(QPointF(vx, 0), QPointF(vx, viewport()->height()));
        }
    }

    if (m_guideXValid || m_guideYValid) {
        QPen pen(QColor(0x36, 0x68, 0xD8, 170), 1.0);
        pen.setStyle(Qt::DashLine);
        painter.setPen(pen);
        if (m_guideXValid) {
            const qreal x = vt.mapToView(QPointF(m_guideX, 0)).x();
            painter.drawLine(QPointF(x, 0), QPointF(x, viewport()->height()));
        }
        if (m_guideYValid) {
            const qreal y = vt.mapToView(QPointF(0, m_guideY)).y();
            painter.drawLine(QPointF(0, y), QPointF(viewport()->width(), y));
        }
    }
    painter.restore();
}

void Canvas::alignSelection(Qt::Alignment edge)
{
    if (m_selection.size() < 2) {
        emit notification(QStringLiteral("请选中至少两个图形"));
        return;
    }

    beginTransformCapture();
    QRectF bounds;
    for (ShapeItem *item : m_transformItems)
        bounds = bounds.isNull() ? item->rect : bounds.united(item->rect);

    for (ShapeItem *item : m_transformItems) {
        QRectF r = item->rect;
        if (edge == Qt::AlignLeft)
            r.moveLeft(bounds.left());
        else if (edge == Qt::AlignRight)
            r.moveRight(bounds.right());
        else if (edge == Qt::AlignHCenter)
            r.moveCenter(QPointF(bounds.center().x(), r.center().y()));
        else if (edge == Qt::AlignTop)
            r.moveTop(bounds.top());
        else if (edge == Qt::AlignBottom)
            r.moveBottom(bounds.bottom());
        else if (edge == Qt::AlignVCenter)
            r.moveCenter(QPointF(r.center().x(), bounds.center().y()));
        item->rect = r;
    }

    pushTransformCommand();
    viewport()->update();
}

void Canvas::distributeSelection(bool horizontal)
{
    if (m_selection.size() < 3) {
        emit notification(QStringLiteral("等间距需要至少三个图形"));
        return;
    }

    beginTransformCapture();
    QVector<ShapeItem *> ordered = m_transformItems;
    std::sort(ordered.begin(), ordered.end(), [horizontal](const ShapeItem *a,
                                                           const ShapeItem *b) {
        return horizontal ? a->rect.center().x() < b->rect.center().x()
                          : a->rect.center().y() < b->rect.center().y();
    });

    const ShapeItem *first = ordered.first();
    const ShapeItem *last = ordered.last();
    const double span = horizontal ? (last->rect.right() - first->rect.left())
                                   : (last->rect.bottom() - first->rect.top());
    double total = 0;
    for (const ShapeItem *item : ordered)
        total += horizontal ? item->rect.width() : item->rect.height();
    const double gap = (span - total) / (ordered.size() - 1);

    double cursor = horizontal ? first->rect.left() : first->rect.top();
    for (ShapeItem *item : ordered) {
        QRectF r = item->rect;
        if (horizontal) {
            r.moveLeft(cursor);
            cursor += r.width() + gap;
        } else {
            r.moveTop(cursor);
            cursor += r.height() + gap;
        }
        item->rect = r;
    }

    pushTransformCommand();
    viewport()->update();
}

void Canvas::equalizeSelection(bool width)
{
    if (m_selection.size() < 2) {
        emit notification(QStringLiteral("请选中至少两个图形"));
        return;
    }

    beginTransformCapture();
    const double target = width ? m_transformItems.first()->rect.width()
                                : m_transformItems.first()->rect.height();
    for (ShapeItem *item : m_transformItems) {
        QRectF r = item->rect;
        if (width)
            r.setWidth(target);
        else
            r.setHeight(target);
        item->rect = r;
    }

    pushTransformCommand();
    viewport()->update();
}

void Canvas::applyTheme(int theme)
{
    QVector<ShapeItem *> targets;
    for (ShapeItem *item : page().items) {
        if (m_selection.isEmpty() || m_selection.contains(item))
            targets.append(item);
    }
    if (targets.isEmpty()) {
        emit notification(QStringLiteral("当前页面没有图形"));
        return;
    }

    QVector<ShapeStyle> before;
    QVector<ShapeStyle> after;
    for (ShapeItem *item : targets) {
        before.append(item->style);
        ShapeStyle s = item->style;
        switch (theme) {
        case 1: // 商务
            s.fill = QColor(0xE8, 0xEE, 0xFB);
            s.stroke = QColor(0x36, 0x68, 0xD8);
            s.lineWidth = 1.5;
            s.lineStyle = Qt::SolidLine;
            s.radius = 8.0;
            s.shadow = true;
            s.textColor = QColor(0x1F, 0x2A, 0x4D);
            s.textSize = 13;
            s.textFont.setPixelSize(13);
            break;
        case 2: // 手绘
            s.fill = QColor(0xFF, 0xF8, 0xE1);
            s.stroke = QColor(0x8D, 0x6E, 0x63);
            s.lineWidth = 2.0;
            s.lineStyle = Qt::SolidLine;
            s.radius = 14.0;
            s.shadow = false;
            s.textColor = QColor(0x5D, 0x40, 0x37);
            s.textSize = 14;
            s.textFont.setPixelSize(14);
            break;
        default: // 简约
            s.fill = QColor(0xFF, 0xFF, 0xFF);
            s.stroke = QColor(0x4E, 0x59, 0x69);
            s.lineWidth = 1.0;
            s.lineStyle = Qt::SolidLine;
            s.radius = 4.0;
            s.shadow = false;
            s.textColor = QColor(0x1F, 0x23, 0x29);
            s.textSize = 13;
            s.textFont.setPixelSize(13);
            break;
        }
        after.append(s);
    }

    m_stack.push(new SetShapeStyleCommand(targets, before, after));
    viewport()->update();

    static const char *names[] = {"简约", "商务", "手绘"};
    emit notification(QStringLiteral("已应用「%1」主题")
                          .arg(QString::fromUtf8(names[std::clamp(theme, 0, 2)])));
}

void Canvas::keyPressEvent(QKeyEvent *event)
{
    // macOS 上 Qt::MetaModifier 对应 Command 键，统一起到 Ctrl 的作用
    const bool ctrl = event->modifiers() & (Qt::ControlModifier | Qt::MetaModifier);
    const bool shift = event->modifiers() & Qt::ShiftModifier;

    switch (event->key()) {
    case Qt::Key_Space:
        if (!event->isAutoRepeat()) {
            m_spaceDown = true;
            viewport()->setCursor(Qt::OpenHandCursor);
        }
        event->accept();
        return;

    case Qt::Key_F2:
        editSelectedText();
        event->accept();
        return;

    case Qt::Key_Delete:
    case Qt::Key_Backspace:
        deleteSelection();
        event->accept();
        return;

    case Qt::Key_Escape:
        if (m_mode == Mode::Drawing || m_mode == Mode::RubberBand
            || m_mode == Mode::DrawingConnector || m_mode == Mode::DragGuideH
            || m_mode == Mode::DragGuideV) {
            m_draftGuideValid = false;
            cancelTool();
        }
        else if (m_tool != Tool::Select)
            cancelTool();
        else if (m_selectedConnector)
            selectConnector(nullptr);
        else
            setSelection({});
        event->accept();
        return;

    case Qt::Key_A:
        if (ctrl) {
            selectAll();
            event->accept();
            return;
        }
        break;

    case Qt::Key_C:
        if (ctrl) {
            copySelection();
            event->accept();
            return;
        }
        break;

    case Qt::Key_X:
        if (ctrl) {
            cutSelection();
            event->accept();
            return;
        }
        break;

    case Qt::Key_V:
        if (ctrl) {
            pasteClipboard();
            event->accept();
            return;
        }
        break;

    case Qt::Key_D:
        if (ctrl) {
            duplicateSelection();
            event->accept();
            return;
        }
        break;

    case Qt::Key_Z:
        if (ctrl) {
            if (shift)
                redo();
            else
                undo();
            event->accept();
            return;
        }
        break;

    case Qt::Key_Y:
        if (ctrl) {
            redo();
            event->accept();
            return;
        }
        break;

    case Qt::Key_Left:
    case Qt::Key_Right:
    case Qt::Key_Up:
    case Qt::Key_Down: {
        if (m_selection.isEmpty())
            break;
        const double step = shift ? 10.0 : 1.0;
        QPointF delta;
        if (event->key() == Qt::Key_Left)
            delta = QPointF(-step, 0);
        else if (event->key() == Qt::Key_Right)
            delta = QPointF(step, 0);
        else if (event->key() == Qt::Key_Up)
            delta = QPointF(0, -step);
        else
            delta = QPointF(0, step);
        nudgeSelection(delta);
        event->accept();
        return;
    }

    case Qt::Key_Equal:
    case Qt::Key_Plus:
        if (ctrl) {
            zoomIn();
            event->accept();
            return;
        }
        break;

    case Qt::Key_Minus:
        if (ctrl) {
            zoomOut();
            event->accept();
            return;
        }
        break;

    case Qt::Key_0:
        if (ctrl) {
            zoomReset();
            event->accept();
            return;
        }
        break;

    case Qt::Key_9:
        if (ctrl) {
            fitToWindow();
            event->accept();
            return;
        }
        break;

    default:
        break;
    }

    QAbstractScrollArea::keyPressEvent(event);
}

void Canvas::keyReleaseEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
        m_spaceDown = false;
        if (!m_panning)
            viewport()->setCursor(m_tool == Tool::DrawShape ? Qt::CrossCursor : Qt::ArrowCursor);
        event->accept();
        return;
    }
    QAbstractScrollArea::keyReleaseEvent(event);
}

void Canvas::contextMenuEvent(QContextMenuEvent *event)
{
    if (m_suppressContextMenu) {
        m_suppressContextMenu = false;
        event->accept();
        return;
    }
    const QPointF world = viewTransform().mapToWorld(event->pos());

    ShapeItem *hit = page().hitTest(world, 3.0 / m_zoom);
    if (hit) {
        if (!m_selection.contains(hit))
            selectOnly(hit);
    } else if (Connector *connector = page().hitTestConnector(world, 6.0 / m_zoom)) {
        selectConnector(connector);
    }

    ContextMenu menu(this);
    QAction *copy = menu.addAction(QStringLiteral("复制"));
    copy->setShortcut(QKeySequence::Copy);
    copy->setEnabled(!m_selection.isEmpty());

    QAction *cut = menu.addAction(QStringLiteral("剪切"));
    cut->setShortcut(QKeySequence::Cut);
    cut->setEnabled(!m_selection.isEmpty());

    QAction *paste = menu.addAction(QStringLiteral("粘贴"));
    paste->setShortcut(QKeySequence::Paste);
    paste->setEnabled(!m_clipboard.isEmpty());

    QAction *duplicate = menu.addAction(QStringLiteral("复用"));
    duplicate->setShortcut(QKeySequence(QStringLiteral("Ctrl+D")));
    duplicate->setEnabled(!m_selection.isEmpty());

    QAction *remove = menu.addAction(QStringLiteral("删除"));
    remove->setShortcut(QKeySequence::Delete);
    remove->setEnabled(!m_selection.isEmpty());

    QAction *chosen = menu.exec(event->globalPos());
    if (!chosen)
        return;

    if (chosen == copy)
        copySelection();
    else if (chosen == cut)
        cutSelection();
    else if (chosen == paste)
        pasteClipboard();
    else if (chosen == duplicate)
        duplicateSelection();
    else if (chosen == remove)
        deleteSelection();
}
