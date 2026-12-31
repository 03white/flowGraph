#include "ui/component/container/CanvasBoard.h"

#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QShowEvent>
#include <QVBoxLayout>

namespace {

constexpr int kBoardRadius = 4;
const QColor kBoardBg(0xEE, 0xEE, 0xEE);
const QColor kBoardBorder(0xDC, 0xDC, 0xDC);

// 覆盖在画板最上层：右侧圆角遮罩 + 顶/右/底 1px 边框；左侧与图形面板无缝贴合（直角、无重复左边框）。
class BoardOverlay : public QWidget
{
public:
    explicit BoardOverlay(QWidget *parent)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_NoSystemBackground, true);
        setFocusPolicy(Qt::NoFocus);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const QRectF full = QRectF(rect());
        const QRectF borderRect = full.adjusted(0.0, 0.5, -0.5, -0.5);
        const qreal r = qMin<qreal>(kBoardRadius, qMin(borderRect.width(), borderRect.height()) / 2.0);

        // 右上、右下圆角区域（左侧贴合图形面板保持直角）
        QPainterPath innerPath;
        innerPath.moveTo(borderRect.left(), borderRect.top());
        innerPath.lineTo(borderRect.right() - r, borderRect.top());
        if (r > 0.0) {
            innerPath.arcTo(QRectF(borderRect.right() - 2.0 * r, borderRect.top(), 2.0 * r, 2.0 * r),
                            90.0, -90.0);
        }
        innerPath.lineTo(borderRect.right(), borderRect.bottom() - r);
        if (r > 0.0) {
            innerPath.arcTo(QRectF(borderRect.right() - 2.0 * r, borderRect.bottom() - 2.0 * r,
                                   2.0 * r, 2.0 * r),
                            0.0, -90.0);
        }
        innerPath.lineTo(borderRect.left(), borderRect.bottom());
        innerPath.closeSubpath();

        QPainterPath outerPath;
        outerPath.addRect(full);

        // 仅遮罩右侧圆角以外的区域，遮住画布直角
        p.setPen(Qt::NoPen);
        p.setBrush(kBoardBg);
        p.drawPath(outerPath.subtracted(innerPath));

        // 顶、右、底 1px 浅色边框（左侧由图形面板右边框承担，避免双线与缝隙）
        QPainterPath strokePath;
        strokePath.moveTo(borderRect.left(), borderRect.top());
        strokePath.lineTo(borderRect.right() - r, borderRect.top());
        if (r > 0.0) {
            strokePath.arcTo(QRectF(borderRect.right() - 2.0 * r, borderRect.top(), 2.0 * r, 2.0 * r),
                             90.0, -90.0);
        }
        strokePath.lineTo(borderRect.right(), borderRect.bottom() - r);
        if (r > 0.0) {
            strokePath.arcTo(QRectF(borderRect.right() - 2.0 * r, borderRect.bottom() - 2.0 * r,
                                    2.0 * r, 2.0 * r),
                             0.0, -90.0);
        }
        strokePath.lineTo(borderRect.left(), borderRect.bottom());

        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(kBoardBorder, 1.0));
        p.drawPath(strokePath);
    }
};

} // namespace

CanvasBoard::CanvasBoard(QWidget *parent)
    : QWidget(parent)
{
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(0);
}

void CanvasBoard::setChromeVisible(bool visible)
{
    m_chromeVisible = visible;
    if (m_overlay) {
        m_overlay->setVisible(visible);
        if (visible) {
            m_overlay->setGeometry(rect());
            m_overlay->raise();
        }
    }
    update();
}

void CanvasBoard::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (!m_overlay) {
        m_overlay = new BoardOverlay(this);
        m_overlay->show();
    }
    m_overlay->setGeometry(rect());
    m_overlay->setVisible(m_chromeVisible);
    if (m_chromeVisible)
        m_overlay->raise();
}

void CanvasBoard::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (!m_overlay) {
        m_overlay = new BoardOverlay(this);
        m_overlay->show();
    }
    m_overlay->setGeometry(rect());
    m_overlay->setVisible(m_chromeVisible);
    if (m_chromeVisible)
        m_overlay->raise();
}
