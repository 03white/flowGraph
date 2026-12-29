#include "ui/component/container/CanvasBoard.h"

#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QShowEvent>
#include <QVBoxLayout>

namespace {

constexpr int kBoardRadius = 11;
const QColor kBoardBg(0xEE, 0xEE, 0xEE);
const QColor kBoardBorder(0xD5, 0xD9, 0xE0);

// 覆盖在画板最上层：用背景色遮掉圆角外的子控件直角，再描一圈圆角边框。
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

        const QRectF outer = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        QPainterPath outerPath;
        outerPath.addRect(outer);
        QPainterPath roundedPath;
        roundedPath.addRoundedRect(outer, kBoardRadius, kBoardRadius);

        // 圆角以外的区域用内容区底色遮罩，遮住画布/页签的直角
        p.setPen(Qt::NoPen);
        p.setBrush(kBoardBg);
        p.drawPath(outerPath.subtracted(roundedPath));

        // 1px 浅色圆角边框
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(kBoardBorder, 1.0));
        p.drawRoundedRect(outer, kBoardRadius, kBoardRadius);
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
