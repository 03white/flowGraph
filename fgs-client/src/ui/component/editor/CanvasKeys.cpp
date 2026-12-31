#include "CanvasCommon.h"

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
