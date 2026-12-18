#include "ShapeItem.h"

#include <QFont>
#include <QPainter>
#include <QPainterPathStroker>
#include <QPolygonF>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextOption>
#include <QUuid>

#include <algorithm>
#include <cmath>

ShapeItem::ShapeItem(shapes::Kind kind, const QRectF &rect)
    : id(makeId())
    , kind(kind)
    , rect(rect.normalized())
{
    // 线类图元默认不填充
    if (isLinear() || kind == shapes::Kind::Text)
        style.filled = false;
    if (kind == shapes::Kind::Path)
        style.filled = true;
}

ShapeItem::~ShapeItem() = default;

ShapeItem *ShapeItem::create(shapes::Kind kind, const QPointF &topLeft, const QSizeF &size)
{
    QSizeF s = size;
    if (s.width() < 8 || s.height() < 8)
        s = QSizeF(160, 80);
    return new ShapeItem(kind, QRectF(topLeft, s));
}

QString ShapeItem::makeId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

void ShapeItem::setCustomPath(const QString &d)
{
    customPathData = d;
    m_customPath = shapes::parseSvgPath(d);
    m_customBounds = m_customPath.boundingRect();
    m_customReady = true;
    if (!m_customBounds.isEmpty())
        customPathBounds = m_customBounds;
}

void ShapeItem::setText(const QString &value)
{
    text = value;
}

bool ShapeItem::fillable() const
{
    return kind != shapes::Kind::Line && kind != shapes::Kind::Polyline
           && kind != shapes::Kind::Text;
}

bool ShapeItem::isLinear() const
{
    return kind == shapes::Kind::Line || kind == shapes::Kind::Polyline;
}

QTransform ShapeItem::localToWorld() const
{
    QTransform t;
    const QPointF c = rect.center();
    t.translate(c.x(), c.y());
    t.rotate(rotation);
    t.translate(-c.x(), -c.y());
    return t;
}

QTransform ShapeItem::worldToLocal() const
{
    return localToWorld().inverted();
}

QPainterPath ShapeItem::localPath() const
{
    if (kind == shapes::Kind::Text)
        return QPainterPath();
    if (kind == shapes::Kind::Path) {
        if (!m_customReady) {
            m_customPath = shapes::parseSvgPath(customPathData);
            m_customBounds = m_customPath.boundingRect();
            m_customReady = true;
        }
        if (m_customPath.isEmpty())
            return QPainterPath();
        const QRectF source = customPathBounds.isEmpty() ? m_customBounds : customPathBounds;
        if (source.width() < 1e-6 || source.height() < 1e-6)
            return m_customPath;
        QTransform t;
        t.translate(rect.left(), rect.top());
        t.scale(rect.width() / source.width(), rect.height() / source.height());
        t.translate(-source.left(), -source.top());
        return t.map(m_customPath);
    }
    if (kind == shapes::Kind::RoundRect) {
        QPainterPath p;
        const double r = std::clamp(style.radius, 0.0,
                                    std::min(rect.width(), rect.height()) / 2.0);
        if (r > 0.0)
            p.addRoundedRect(rect, r, r);
        else
            p.addRect(rect);
        return p;
    }
    return shapes::path(kind, rect);
}

QPainterPath ShapeItem::worldPath() const
{
    return localToWorld().map(localPath());
}

QString ShapeItem::textSignature() const
{
    const QString family = style.textFont.family();
    return QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8|%9")
        .arg(text)
        .arg(family)
        .arg(style.textFont.pixelSize() > 0 ? style.textFont.pixelSize() : style.textSize)
        .arg(style.textFont.bold() ? 1 : 0)
        .arg(style.textFont.italic() ? 1 : 0)
        .arg(style.textFont.underline() ? 1 : 0)
        .arg(style.textColor.rgba())
        .arg(int(style.textAlign))
        .arg(rect.width(), 0, 'f', 2);
}

void ShapeItem::ensureTextDocument() const
{
    const QString signature = textSignature();
    if (m_textDoc && signature == m_textSignature)
        return;

    if (!m_textDoc)
        m_textDoc = std::make_unique<QTextDocument>();

    QTextDocument *doc = m_textDoc.get();
    doc->clear();
    doc->setDocumentMargin(2);

    QFont font = style.textFont;
    if (font.pixelSize() <= 0)
        font.setPixelSize(std::max(6, style.textSize));
    doc->setDefaultFont(font);

    QTextOption option;
    option.setAlignment(style.textAlign);
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    doc->setDefaultTextOption(option);

    doc->setPlainText(text);
    doc->setTextWidth(std::max(4.0, rect.width() - 8.0));

    // 文本自动适配：图形高度不足时按比例缩小字号（最小 6px），仍超出则裁剪
    const double maxHeight = std::max(4.0, rect.height() - 6.0);
    if (doc->size().height() > maxHeight && font.pixelSize() > 6 && !text.isEmpty()) {
        const double ratio = maxHeight / doc->size().height();
        const int shrunk = std::max(6, int(font.pixelSize() * ratio));
        if (shrunk < font.pixelSize()) {
            font.setPixelSize(shrunk);
            doc->setDefaultFont(font);
            QTextCursor all(doc);
            all.select(QTextCursor::Document);
            QTextCharFormat f2;
            f2.setForeground(style.textColor);
            f2.setFont(font);
            all.mergeCharFormat(f2);
            doc->setTextWidth(std::max(4.0, rect.width() - 8.0));
        }
    }

    // 统一设置文字颜色与字体
    QTextCursor cursor(doc);
    cursor.select(QTextCursor::Document);
    QTextCharFormat format;
    format.setForeground(style.textColor);
    format.setFont(font);
    cursor.mergeCharFormat(format);

    m_textSignature = signature;
}

void ShapeItem::paint(QPainter *painter, bool drawText) const
{
    if (hidden)
        return;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QPainterPath path = localPath();
    const QPainterPath world = localToWorld().map(path);

    // 阴影：仅在填充图元上绘制一层柔和投影
    if (style.shadow && kind != shapes::Kind::Text && fillable() && style.filled) {
        QPainterPath shadow = localToWorld().map(path);
        QTransform shift;
        shift.translate(4.0 / 1.0, 5.0 / 1.0);
        shadow = shift.map(shadow);
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(0x1F, 0x23, 0x29, 40));
        painter->drawPath(shadow);
    }

    if (kind != shapes::Kind::Text) {
        if (fillable() && style.filled) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(style.fill);
            painter->drawPath(world);
        }

        QPen pen(style.stroke, style.lineWidth);
        pen.setStyle(style.lineStyle);
        pen.setJoinStyle(Qt::RoundJoin);
        pen.setCapStyle(Qt::RoundCap);
        painter->setPen(pen);
        painter->setBrush(Qt::NoBrush);
        painter->drawPath(world);
    }

    if (drawText && !text.isEmpty() && !rect.isEmpty()) {
        ensureTextDocument();
        const double textWidth = std::max(4.0, rect.width() - 8.0);
        const double textHeight = m_textDoc->size().height();
        const double offsetY = std::max(3.0, (rect.height() - textHeight) / 2.0);

        painter->save();
        painter->setTransform(localToWorld(), true);
        painter->setClipRect(rect.adjusted(2, 2, -2, -2));
        painter->translate(rect.left() + 4.0, rect.top() + offsetY);
        m_textDoc->drawContents(painter, QRectF(0, 0, textWidth, textHeight));
        painter->restore();
    }

    painter->restore();
}

bool ShapeItem::hitTest(const QPointF &worldPoint, double tolerance) const
{
    if (hidden)
        return false;
    const QPointF local = worldToLocal().map(worldPoint);
    if (!rect.adjusted(-tolerance, -tolerance, tolerance, tolerance).contains(local))
        return false;

    if (kind == shapes::Kind::Text)
        return rect.contains(local);

    const QPainterPath path = localPath();
    if (path.isEmpty())
        return false;

    if (fillable() && style.filled && path.contains(local))
        return true;

    QPainterPathStroker stroker;
    stroker.setWidth(std::max(tolerance * 2.0, 6.0));
    return stroker.createStroke(path).contains(local);
}

QRectF ShapeItem::boundingRect() const
{
    return QRectF(localToWorld().mapRect(rect));
}

QPolygonF ShapeItem::outline() const
{
    const QTransform t = localToWorld();
    QPolygonF poly;
    poly << t.map(rect.topLeft()) << t.map(rect.topRight())
         << t.map(rect.bottomRight()) << t.map(rect.bottomLeft());
    return poly;
}

QPointF ShapeItem::anchor(int index) const
{
    QPointF p;
    switch (index) {
    case 0:
        p = QPointF(rect.center().x(), rect.top());
        break;
    case 1:
        p = QPointF(rect.right(), rect.center().y());
        break;
    case 2:
        p = QPointF(rect.center().x(), rect.bottom());
        break;
    default:
        p = QPointF(rect.left(), rect.center().y());
        break;
    }
    return localToWorld().map(p);
}

QPointF ShapeItem::anchorDirection(int index) const
{
    QPointF dir;
    switch (index) {
    case 0: dir = QPointF(0, -1); break;
    case 1: dir = QPointF(1, 0); break;
    case 2: dir = QPointF(0, 1); break;
    default: dir = QPointF(-1, 0); break;
    }
    // 方向向量只需旋转，不参与平移
    QTransform t;
    t.rotate(rotation);
    return t.map(dir);
}

ShapeItem *ShapeItem::clone() const
{
    auto *item = new ShapeItem(kind, rect);
    item->rotation = rotation;
    item->style = style;
    item->text = text;
    item->groupId = groupId;
    item->locked = locked;
    item->hidden = hidden;
    if (!customPathData.isEmpty())
        item->setCustomPath(customPathData);
    item->customPathBounds = customPathBounds;
    return item;
}
