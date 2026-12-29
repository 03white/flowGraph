#pragma once

#include <QAbstractButton>
#include <QFont>
#include <QPixmap>

class QPropertyAnimation;

// 工具栏图标按钮：自绘悬停/选中底色，支持纯图标或图标+文字。
class IconButton : public QAbstractButton
{
    Q_OBJECT
    Q_PROPERTY(qreal selectionProgress READ selectionProgress WRITE setSelectionProgress)
    Q_PROPERTY(qreal iconScale READ iconScale WRITE setIconScale)
    Q_PROPERTY(qreal iconRotation READ iconRotation WRITE setIconRotation)

public:
    explicit IconButton(QWidget *parent = nullptr);

    void setIconPixmap(const QPixmap &pixmap);
    // 使用 SVG 图标（按正常/悬停/激活/禁用状态自动着色）
    void setIconName(const QString &name, int size = 16);
    void setLabel(const QString &label);
    void setLabelFont(const QFont &font);
    // 首页导航样式：hover/选中共用同一底色，文字与图标颜色保持不变
    void setQuietSelection(bool quiet);
    // 首页导航：背景/文字保持原样，选中时图标从线性轮廓渐变为填充态（内部空白被填充）
    void setAnimatedSelection(bool animated);
    // 选中态填充图标（为空时退化为单色颜色插值）
    void setSelectedIconName(const QString &name, int size = 16);
    // 首页导航选中弹起动画 + 可选图标轻旋转角度（0 表示不旋转，AI 星芒使用 20°）
    void setSelectionPopEnabled(bool enabled);
    void setSelectedSpinAngle(qreal degrees);
    qreal selectionProgress() const { return m_selectionProgress; }
    void setSelectionProgress(qreal progress);
    qreal iconScale() const { return m_iconScale; }
    void setIconScale(qreal scale);
    qreal iconRotation() const { return m_iconRotation; }
    void setIconRotation(qreal degrees);
    // 图标+文字按钮的左右内边距（默认 6px；工具栏按钮使用 12px）
    void setHorizontalPadding(int padding);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    int iconWidth() const;

    QPixmap m_pixmap;
    QString m_iconName;
    QString m_selectedIconName;
    int m_selectedIconSize = 16;
    int m_iconSize = 16;
    QString m_label;
    QFont m_labelFont;
    bool m_hover = false;
    bool m_quietSelection = false;
    bool m_animatedSelection = false;
    qreal m_selectionProgress = 0.0;
    QPropertyAnimation *m_selectionAnim = nullptr;
    QPropertyAnimation *m_popAnim = nullptr;
    QPropertyAnimation *m_spinAnim = nullptr;
    bool m_popEnabled = false;
    qreal m_selectedSpinAngle = 0.0;
    qreal m_iconScale = 1.0;
    qreal m_iconRotation = 0.0;
    int m_hPadding = 6;
};
