#include "ui/component/container/RibbonPanel.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QPainter>
#include <QPaintEvent>

namespace {
const QColor kFill(0xF7, 0xF8, 0xFA);
const QColor kBorder(0xE9, 0xEB, 0xF0);
constexpr int kRadius = 8;
constexpr int kShadowTop = 3;    // 卡片上方留白，避免投影圆角被顶部裁剪
constexpr int kShadowBottom = 5; // 卡片下方留白，用于绘制紧凑的底部投影
constexpr int kSidePadding = 8;
} // namespace

RibbonPanel::RibbonPanel(QWidget *parent)
    : QWidget(parent)
{
    m_layout = new QHBoxLayout(this);
    // 四周留出阴影边距，保证卡片可见边缘与图形库/画布列边界严格对齐
    m_layout->setContentsMargins(kSidePadding, kShadowTop,
                                 kSidePadding, kShadowBottom);
    m_layout->setSpacing(2);
}

void RibbonPanel::addWidget(QWidget *widget)
{
    m_layout->addWidget(widget, 0, Qt::AlignVCenter);
}

void RibbonPanel::addSeparator()
{
    auto *line = new QFrame(this);
    line->setFixedSize(1, 18);
    line->setStyleSheet(QStringLiteral("background: #E5E6EB; border: none;"));
    m_layout->addSpacing(4);
    m_layout->addWidget(line, 0, Qt::AlignVCenter);
    m_layout->addSpacing(4);
}

void RibbonPanel::addStretch()
{
    m_layout->addStretch(1);
}

void RibbonPanel::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    // 卡片本体：内缩到内容控件边界，内部留白通过布局边距控制
    const QRectF card = QRectF(rect()).adjusted(0.5, kShadowTop, -0.5, -kShadowBottom);

    // 极轻的底部柔和投影：层数更少、透明度更低，只做轻微偏移，避免液黑边
    constexpr int layers = 10;
    for (int i = layers; i >= 1; --i) {
        const qreal t = qreal(i) / layers;
        const int alpha = int(2.2 * (1.0 - t) * (1.0 - t) + 0.5);
        const qreal dy = 0.5 + (kShadowBottom - 1.0) * t;
        const QRectF shadow = card.translated(0.0, dy);
        p.setBrush(QColor(0x1F, 0x23, 0x29, alpha));
        p.drawRoundedRect(shadow, kRadius, kRadius);
    }

    p.setBrush(kFill);
    p.setPen(QPen(kBorder, 1));
    p.drawRoundedRect(card, kRadius, kRadius);
}
