#pragma once

#include "core/Shapes.h"

#include <QVector>
#include <QWidget>

class QGridLayout;

// 图形库图标网格：固定列数，自绘图标与悬停底色，支持按名称过滤与拖拽到画布。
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

signals:
    void shapeActivated(shapes::Kind kind);

private:
    class Item;

    void rebuild();
    QVector<shapes::Kind> m_kinds;
    QVector<Item *> m_items;
    QGridLayout *m_grid = nullptr;
    int m_columns = 5;
    QString m_filter;
    bool m_colored = false;
};
