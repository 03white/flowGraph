#include "CanvasCommon.h"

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
