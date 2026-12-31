#pragma once

#include <QPainterPath>
#include <QRectF>
#include <QString>
#include <QVector>

// 所有图形的几何定义集中在这里：
// 图形库图标、画布绘制、命中测试、导出都复用同一份路径构建逻辑。
namespace shapes {

enum class Kind {
    Rect,
    RoundRect,
    Ellipse,
    Triangle,
    Diamond,
    Pentagon,
    Hexagon,
    Star,
    Parallelogram,
    Document,
    Cylinder,
    Arrow,
    Line,
    Polyline,
    Text,
    ConnectorPoint,
    Path, // 外部 SVG path 解析得到的自定义路径
};

struct Def
{
    Kind kind;
    QString typeName; // 序列化用，保持稳定
    QString label;    // 界面显示名
};

const QVector<Def> &defs();
const Def *find(Kind kind);
const Def *findByTypeName(const QString &typeName);

QString label(Kind kind);
QString typeName(Kind kind);

// 在 rect 内构建图形路径（局部坐标与 rect 同一坐标系）
QPainterPath path(Kind kind, const QRectF &rect);

// 解析 SVG path 的 d 属性（支持 M/L/H/V/C/S/Q/T/Z 绝对与相对命令）
QPainterPath parseSvgPath(const QString &d);

// 将路径序列化为 SVG path 的 d 字符串
QString svgPathData(const QPainterPath &path);

// 图形库分组
QVector<Kind> basicGroup();
QVector<Kind> flowchartGroup();

} // namespace shapes
