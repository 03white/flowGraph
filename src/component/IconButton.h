#pragma once

#include <QAbstractButton>
#include <QFont>
#include <QPixmap>

// 工具栏图标按钮：自绘悬停/选中底色，支持纯图标或图标+文字。
class IconButton : public QAbstractButton
{
    Q_OBJECT

public:
    explicit IconButton(QWidget *parent = nullptr);

    void setIconPixmap(const QPixmap &pixmap);
    // 使用 SVG 图标（按正常/悬停/激活/禁用状态自动着色）
    void setIconName(const QString &name, int size = 16);
    void setLabel(const QString &label);
    void setLabelFont(const QFont &font);
    // 首页导航样式：hover/选中共用同一底色，文字与图标颜色保持不变
    void setQuietSelection(bool quiet);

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
    int m_iconSize = 16;
    QString m_label;
    QFont m_labelFont;
    bool m_hover = false;
    bool m_quietSelection = false;
};
