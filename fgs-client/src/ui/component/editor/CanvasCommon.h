#pragma once
#include "Canvas.h"
#include "ui/theme/Theme.h"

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

const QColor kCanvasBg = theme::kCanvasBackground;
const QColor kGridColor(0xF2, 0xF3, 0xF5);
const QColor kGridMajorColor(0xE8, 0xEA, 0xEE);
const QColor kPageBorder(0xD8, 0xD8, 0xD8);
const QColor kPageShadow(0x1F, 0x23, 0x29, 5);
const QColor kAccent = theme::kPrimary;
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

