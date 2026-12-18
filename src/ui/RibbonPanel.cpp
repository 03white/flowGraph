#include "RibbonPanel.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QPainter>
#include <QPaintEvent>

namespace {
const QColor kFill(0xFF, 0xFF, 0xFF);
const QColor kBorder(0xF1, 0xF2, 0xF5);
constexpr int kRadius = 12;
constexpr int kShadowTop = 4;    // 卡片上方留白（顶部仅留很窄的圆角余量）
constexpr int kShadowBottom = 6; // 卡片下方留白，用于绘制减淡后的底部投影
constexpr int kSidePadding = 4;
}

RibbonPanel::RibbonPanel(QWidget *parent)
    : QWidget(parent)
{
    m_layout = new QHBoxLayout(this);
    // 左右不留阴影外扩边距，保证卡片可见边缘与图形库/画布列边界严格对齐
    m_layout->setContentsMargins(kSidePadding, kShadowTop + 2,
                                 kSidePadding, kShadowBottom + 4);
    m_layout->setSpacing(0);
}

void RibbonPanel::addWidget(QWidget *widget)
{
    m_layout->addWidget(widget, 0, Qt::AlignVCenter);
}

void RibbonPanel::addSeparator()
{
    auto *line = new QFrame(this);
    line->setFixedSize(1, 20);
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

    // 卡片本体：左右贴齐控件边界，内部内容通过布局边距留白
    const QRectF card = QRectF(rect()).adjusted(0.5, kShadowTop, -0.5, -kShadowBottom);

    // 减淡后的底部柔和投影：层数更少、透明度更低、只向下偏移，避免灰黑色暗边
    constexpr int layers = 14;
    for (int i = layers; i >= 1; --i) {
        const qreal t = qreal(i) / layers; // 1 = 最外层
        const int alpha = int(2.6 * (1.0 - t) * (1.0 - t) + 0.5);
        const qreal dy = 0.6 + (kShadowBottom - 1.0) * t;
        const QRectF shadow = card.translated(0.0, dy);
        p.setBrush(QColor(0x1F, 0x23, 0x29, alpha));
        p.drawRoundedRect(shadow, kRadius, kRadius);
    }

    p.setBrush(kFill);
    p.setPen(QPen(kBorder, 1));
    p.drawRoundedRect(card.adjusted(0, 0, 0, 0), kRadius, kRadius);
}
