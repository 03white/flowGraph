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
    void setLabel(const QString &label);
    void setLabelFont(const QFont &font);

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
    QString m_label;
    QFont m_labelFont;
    bool m_hover = false;
};
