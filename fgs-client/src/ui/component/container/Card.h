#pragma once

#include <QWidget>

// 白色圆角卡片容器：工具栏、左侧图形库、右侧按钮栏都用它，保证统一的圆角与描边。
class Card : public QWidget
{
    Q_OBJECT

public:
    explicit Card(QWidget *parent = nullptr);

    void setRadius(int radius);
    void setCornerRadii(int topLeft, int topRight, int bottomRight, int bottomLeft);
    int radius() const { return m_radius; }

    void setFillColor(const QColor &color);
    void setBorderVisible(bool visible);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int m_radius = 10;
    int m_topLeft = 10;
    int m_topRight = 10;
    int m_bottomRight = 10;
    int m_bottomLeft = 10;
    QColor m_fill{0xFF, 0xFF, 0xFF};
    bool m_borderVisible = true;
};
