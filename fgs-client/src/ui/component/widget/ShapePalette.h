#pragma once

#include "core/Shapes.h"

#include <QVector>
#include <QWidget>

// 图形库图标流式网格：随可用宽度自动折行/回流，自绘图标与悬停底色，支持按名称过滤与拖拽到画布。
class ShapePalette : public QWidget
{
    Q_OBJECT

public:
    explicit ShapePalette(const QVector<shapes::Kind> &kinds, int columns = 5,
                          QWidget *parent = nullptr);

    void setFilter(const QString &text);
    void setKinds(const QVector<shapes::Kind> &kinds);
    // 单色 / 彩色图标模式
    void setColored(bool colored);
    void clearFilter();
    bool hasVisibleItems() const;

    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int width) const override;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void shapeActivated(shapes::Kind kind);

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    class Item;

    void rebuild();
    int doLayout(int width, bool apply) const;

    QVector<shapes::Kind> m_kinds;
    QVector<Item *> m_items;
    int m_defaultColumns = 5;
    mutable int m_lastLayoutHeight = 0;
    QString m_filter;
    bool m_colored = false;
};
