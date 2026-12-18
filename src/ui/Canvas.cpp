#include "Canvas.h"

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
#include <QScrollBar>
#include <QTextCursor>
#include <QTextEdit>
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
constexpr double kRulerSize = 20.0;
constexpr double kAnchorHoverRadius = 10.0;
constexpr double kAnchorSnapRadius = 18.0;

const QColor kCanvasBg(0xEE, 0xEE, 0xEE);
const QColor kGridColor(0xF2, 0xF3, 0xF5);
const QColor kGridMajorColor(0xE8, 0xEA, 0xEE);
const QColor kPageBorder(0xE0, 0xE1, 0xE5);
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

    connect(horizontalScrollBar(), &QScrollBar::valueChanged, viewport(), qOverload<>(&QWidget::update));
    connect(verticalScrollBar(), &QScrollBar::valueChanged, viewport(), qOverload<>(&QWidget::update));

    connect(&m_stack, &CommandStack::stateChanged, this, [this] {
        emit undoAvailable(m_stack.canUndo());
        emit redoAvailable(m_stack.canRedo());
        if (!m_suppressModified && (m_stack.canUndo() || m_stack.canRedo()))
            setModified(true);
    });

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

void Canvas::setSnapToGrid(bool on)
{
    setPageSetup(page().size, page().background, page().gridSize, page().gridVisible, on);
}

// ---------------------------------------------------------------- 坐标与滚动

ViewTransform Canvas::viewTransform() const
{
    ViewTransform vt;
    vt.zoom = m_zoom;
    const QPointF extra = centeringExtra();
    vt.offset = QPointF(extra.x() + kMargin - horizontalScrollBar()->value(),
                        extra.y() + kMargin - verticalScrollBar()->value());
    return vt;
}

QPointF Canvas::centeringExtra() const
{
    const QSize vp = viewport()->size();
    const double contentW = page().size.width() * m_zoom + 2 * kMargin;
    const double contentH = page().size.height() * m_zoom + 2 * kMargin;
    return QPointF(std::max(0.0, (vp.width() - contentW) / 2.0),
                   std::max(0.0, (vp.height() - contentH) / 2.0));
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
    const int contentW = int(std::ceil(page().size.width() * m_zoom)) + 2 * kMargin;
    const int contentH = int(std::ceil(page().size.height() * m_zoom)) + 2 * kMargin;

    horizontalScrollBar()->setRange(0, std::max(0, contentW - vp.width()));
    horizontalScrollBar()->setPageStep(vp.width());
    horizontalScrollBar()->setSingleStep(40);

    verticalScrollBar()->setRange(0, std::max(0, contentH - vp.height()));
    verticalScrollBar()->setPageStep(vp.height());
    verticalScrollBar()->setSingleStep(40);
}

void Canvas::centerPage()
{
    const QSize vp = viewport()->size();
    const int contentW = int(std::ceil(page().size.width() * m_zoom)) + 2 * kMargin;
    const int contentH = int(std::ceil(page().size.height() * m_zoom)) + 2 * kMargin;
    horizontalScrollBar()->setValue((contentW - vp.width()) / 2);
    verticalScrollBar()->setValue((contentH - vp.height()) / 2);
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
    updateScrollBars();

    const QPointF extra = centeringExtra();
    const double scrollX = extra.x() + kMargin + worldAtAnchor.x() * m_zoom - anchorView.x();
    const double scrollY = extra.y() + kMargin + worldAtAnchor.y() * m_zoom - anchorView.y();
    horizontalScrollBar()->setValue(int(std::lround(scrollX)));
    verticalScrollBar()->setValue(int(std::lround(scrollY)));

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
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(event->rect(), kCanvasBg);

    const QRectF pageRect = pageRectInView();
    const QRectF viewportRect = QRectF(viewport()->rect());

    p.save();
    p.setClipRect(event->rect());

    if (pageRect.intersects(viewportRect.adjusted(-20, -20, 20, 20))) {
        // 页面纸张阴影：低透明度多层柔和投影，避免过重的灰黑边
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0x1F, 0x23, 0x29, 2));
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
    drawRulers(p);
}

void Canvas::drawRulers(QPainter &painter)
{
    const QRectF topStrip(0, 0, viewport()->width(), kRulerSize);
    const QRectF leftStrip(0, 0, kRulerSize, viewport()->height());
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0xFA, 0xFA, 0xFA, 235));
    painter.drawRect(topStrip);
    painter.drawRect(leftStrip);

    painter.setPen(QPen(QColor(0xE0, 0xE1, 0xE5), 1));
    painter.drawLine(QPointF(0, kRulerSize + 0.5),
                     QPointF(viewport()->width(), kRulerSize + 0.5));
    painter.drawLine(QPointF(kRulerSize + 0.5, 0),
                     QPointF(kRulerSize + 0.5, viewport()->height()));

    // 选择合适的主刻度间距（屏幕像素 >= 50）
    const double candidates[] = {10, 20, 50, 100, 200, 500, 1000, 2000, 5000};
    double step = 100.0;
    for (double candidate : candidates) {
        if (candidate * m_zoom >= 50.0) {
            step = candidate;
            break;
        }
    }
    const ViewTransform vt = viewTransform();
    QFont font = painter.font();
    font.setPixelSize(10);
    painter.setFont(font);

    const double worldLeft = vt.mapToWorld(QPointF(kRulerSize, 0)).x();
    const double worldRight = vt.mapToWorld(QPointF(viewport()->width(), 0)).x();
    const double worldTop = vt.mapToWorld(QPointF(0, kRulerSize)).y();
    const double worldBottom = vt.mapToWorld(QPointF(0, viewport()->height())).y();

    painter.setClipRect(QRectF(kRulerSize, 0, viewport()->width() - kRulerSize, kRulerSize));
    const double startX = std::floor(worldLeft / step) * step;
    const double minor = step / 5.0;
    for (double x = startX; x <= worldRight + step; x += step) {
        const double vx = vt.mapToView(QPointF(x, 0)).x();
        painter.setPen(QPen(QColor(0x86, 0x90, 0x9C), 1));
        painter.drawLine(QPointF(vx + 0.5, kRulerSize - 7), QPointF(vx + 0.5, kRulerSize));
        painter.setPen(QColor(0x4E, 0x59, 0x69));
        painter.drawText(QPointF(vx + 3, kRulerSize - 8), QString::number(int(std::round(x))));
        painter.setPen(QPen(QColor(0xC9, 0xCD, 0xD4), 1));
        for (int k = 1; k < 5; ++k) {
            const double mvx = vt.mapToView(QPointF(x + minor * k, 0)).x();
            painter.drawLine(QPointF(mvx + 0.5, kRulerSize - 4),
                             QPointF(mvx + 0.5, kRulerSize));
        }
    }
    painter.setClipRect(QRectF(0, kRulerSize, kRulerSize, viewport()->height() - kRulerSize));
    const double startY = std::floor(worldTop / step) * step;
    for (double y = startY; y <= worldBottom + step; y += step) {
        const double vy = vt.mapToView(QPointF(0, y)).y();
        painter.setPen(QPen(QColor(0x86, 0x90, 0x9C), 1));
        painter.drawLine(QPointF(kRulerSize - 7, vy + 0.5), QPointF(kRulerSize, vy + 0.5));
        painter.save();
        painter.translate(kRulerSize - 8, vy + 3);
        painter.rotate(-90);
        painter.setPen(QColor(0x4E, 0x59, 0x69));
        painter.drawText(QPointF(0, 0), QString::number(int(std::round(y))));
        painter.restore();
        painter.setPen(QPen(QColor(0xC9, 0xCD, 0xD4), 1));
        for (int k = 1; k < 5; ++k) {
            const double mvy = vt.mapToView(QPointF(0, y + minor * k)).y();
            painter.drawLine(QPointF(kRulerSize - 4, mvy + 0.5),
                             QPointF(kRulerSize, mvy + 0.5));
        }
    }
    painter.restore();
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

    // 连接线统一绘制在图元下方
    for (Connector *connector : page().connectors) {
        if (!connector->boundingRect(page()).intersects(visibleWorld))
            continue;
        connector->paint(&painter, page());
    }

    for (ShapeItem *item : page().items) {
        if (item->hidden)
            continue;
        if (!item->boundingRect().intersects(visibleWorld))
            continue;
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
    m_pageViews.insert(m_doc.currentIndex(),
                       {m_zoom, horizontalScrollBar()->value(), verticalScrollBar()->value()});
    m_doc.setCurrentIndex(index);
    m_selection.clear();
    m_selectedConnector = nullptr;
    if (m_pageViews.contains(index)) {
        const PageViewState state = m_pageViews.value(index);
        m_zoom = state.zoom;
        updateScrollBars();
        horizontalScrollBar()->setValue(state.hScroll);
        verticalScrollBar()->setValue(state.vScroll);
        emit zoomChanged(m_zoom);
    } else {
        updateScrollBars();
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
    updateScrollBars();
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

    const int delta = event->angleDelta().y();
    if (event->modifiers() & Qt::ShiftModifier)
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - delta);
    else
        verticalScrollBar()->setValue(verticalScrollBar()->value() - delta);

    event->accept();
}

void Canvas::mousePressEvent(QMouseEvent *event)
{
    const bool panRequested = event->button() == Qt::MiddleButton
                              || (event->button() == Qt::LeftButton && m_spaceDown);
    if (panRequested) {
        clearHover();
        m_panning = true;
        m_panLastPos = event->position();
        viewport()->setCursor(Qt::ClosedHandCursor);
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

    // 从顶部标尺拖出水平参考线，从左侧标尺拖出垂直参考线
    if (viewPoint.y() <= kRulerSize && viewPoint.x() > kRulerSize) {
        m_mode = Mode::DragGuideH;
        m_draftGuideValid = true;
        m_draftGuideHorizontal = true;
        m_draftGuidePos = world.y();
        m_pressWorld = world;
        viewport()->update();
        event->accept();
        return;
    }
    if (viewPoint.x() <= kRulerSize && viewPoint.y() > kRulerSize) {
        m_mode = Mode::DragGuideV;
        m_draftGuideValid = true;
        m_draftGuideHorizontal = false;
        m_draftGuidePos = world.x();
        m_pressWorld = world;
        viewport()->update();
        event->accept();
        return;
    }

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
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - int(delta.x()));
        verticalScrollBar()->setValue(verticalScrollBar()->value() - int(delta.y()));
        event->accept();
        return;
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
        painter.drawLine(QPointF(vx, kRulerSize), QPointF(vx, viewport()->height()));
    }
    for (double y : page().guidesH) {
        const qreal vy = vt.mapToView(QPointF(0, y)).y();
        painter.drawLine(QPointF(kRulerSize, vy), QPointF(viewport()->width(), vy));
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
    const QPointF world = viewTransform().mapToWorld(event->pos());

    ShapeItem *hit = page().hitTest(world, 3.0 / m_zoom);
    if (hit) {
        if (!m_selection.contains(hit))
            selectOnly(hit);
    } else if (Connector *connector = page().hitTestConnector(world, 6.0 / m_zoom)) {
        selectConnector(connector);
    }

    QMenu menu(this);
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
