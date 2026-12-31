#pragma once

#include <QRectF>
#include <QStringList>
#include <QVector>
#include <QWidget>

class QPropertyAnimation;

// 顶部居中导航标签（开始 / 排列 / 页面），也用于左侧面板的小标签（图形库 / 风格）。
// 自绘而非 QTabBar，便于精确控制文字、悬停底色和带滑动动画的选中指示条。
class NavTabBar : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(QRectF indicatorRect READ indicatorRect WRITE setIndicatorRect)

public:
    explicit NavTabBar(QWidget *parent = nullptr);

    void addTab(const QString &text);
    // 以 SVG 图片（如渐变艺术字）作为页签标签；text 用于几何/可访问性/回退
    void addSvgTab(const QString &svgName, const QString &text, int svgHeight = 18);
    int currentIndex() const { return m_current; }
    void setCurrentIndex(int index);

    // 小号、左对齐（左侧面板使用）
    void setCompact(bool compact);
    void setBarHeight(int height);
    void setAlignment(Qt::Alignment alignment);

    QRectF indicatorRect() const { return m_indicatorRect; }
    void setIndicatorRect(const QRectF &rect);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

signals:
    void currentChanged(int index);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    int tabAt(const QPointF &pos) const;
    int tabWidth(int index) const;
    QVector<QPair<qreal, qreal>> tabGeometry() const;
    QRectF targetIndicatorRect(int index) const;
    void updateIndicator(bool animate);

    QStringList m_tabs;
    QStringList m_tabIcons;
    QVector<int> m_tabIconHeights;
    int m_current = 0;
    int m_hover = -1;
    int m_padding = 14;
    int m_height = 36;
    int m_fontPixel = 13;
    Qt::Alignment m_align = Qt::AlignHCenter;
    bool m_compact = false;
    QRectF m_indicatorRect;
    QPropertyAnimation *m_indicatorAnim = nullptr;
};
