#pragma once

#include "Shapes.h"

#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QVector>

// AI 生成流程图的统一数据结构：解析模型返回的 JSON、自动分层排版，
// 再交给 Canvas::insertFlowchart() 走撤销栈插入画布。
namespace flowchart {

struct Node
{
    QString id;
    QString label;
    QString type = QStringLiteral("process");
};

struct Edge
{
    QString from;
    QString to;
    QString label;
};

struct Spec
{
    QString title;
    bool leftToRight = false;
    QVector<Node> nodes;
    QVector<Edge> edges;
};

struct PositionedNode
{
    Node node;
    QRectF rect;
    shapes::Kind kind = shapes::Kind::Rect;
    int layer = 0;
};

struct PositionedEdge
{
    Edge edge;
    int fromAnchor = 2; // 0 上 1 右 2 下 3 左
    int toAnchor = 0;
};

struct Layout
{
    QVector<PositionedNode> nodes;
    QVector<PositionedEdge> edges;
    QSizeF requiredSize;
};

shapes::Kind kindForType(const QString &type);

// 从模型回复（可能包含说明文字 + ```json 代码块）中提取并解析流程图；
// 解析成功返回 true，并把规范化的 Spec 写入 out。
bool parseSpec(const QString &text, Spec *out, QString *error = nullptr);

// 去掉回复中已被识别为流程图的 JSON 代码块，用于聊天区展示更干净的文字。
QString stripSpecBlock(const QString &text);

// 分层自动排版：按节点/边计算层级，TB 从上到下、LR 从左到右，居中放入 pageSize；
// pageSize 为空或小于内容尺寸时按内容尺寸计算 requiredSize 并保持可容纳。
Layout layoutSpec(const Spec &spec, const QSizeF &pageSize = QSizeF());

} // namespace flowchart
