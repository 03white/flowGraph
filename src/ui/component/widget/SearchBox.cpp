#include "ui/component/widget/SearchBox.h"

#include <QPainter>
#include <QPaintEvent>

SearchBox::SearchBox(QWidget *parent)
    : QLineEdit(parent)
{
    setTextMargins(26, 0, 8, 0);
    setClearButtonEnabled(true);
    setFixedHeight(30);
}

void SearchBox::paintEvent(QPaintEvent *event)
{
    QLineEdit::paintEvent(event);

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    QPen pen(QColor(0x8F, 0x95, 0x9E), 1.4);
    pen.setCapStyle(Qt::RoundCap);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    const qreal cy = height() / 2.0;
    p.drawEllipse(QPointF(13.5, cy - 1), 4.6, 4.6);
    p.drawLine(QPointF(17.2, cy + 2.2), QPointF(20.2, cy + 5.2));
}
