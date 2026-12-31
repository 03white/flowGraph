#pragma once

#include "Shapes.h"

#include <QJsonObject>
#include <QPen>
#include <QSet>
#include <QString>
#include <QVector>

// 画布 AI 操作协议：模型返回自由的画布编辑指令（画任意图形、改样式、改连线等），
// 客户端解析后通过 Canvas::applyAiActions() 直接修改当前画布并支持撤销/重做。
namespace aiactions {

enum class Op {
    AddShape,
    UpdateShape,
    Delete,
    AddConnector,
    UpdateConnector,
    Clear,
};

struct Action
{
    Op op = Op::AddShape;
    QString id;
    QJsonObject data;
};

struct Plan
{
    QString title;
    QVector<Action> actions;
};

// 计划对当前画布的破坏性影响评估：clear 在画布非空时视为清空，
// delete 仅统计命中已有图形/连线的项（同一计划内新建后再删除不计入）。
struct Destruction
{
    bool clearsCanvas = false;
    int deletedShapes = 0;
    int deletedConnectors = 0;

    bool destructive() const
    {
        return clearsCanvas || deletedShapes > 0 || deletedConnectors > 0;
    }
};

Destruction assessDestruction(const Plan &plan,
                              const QSet<QString> &existingShapeIds,
                              const QSet<QString> &existingConnectorIds);

// 从模型回复（说明文字 + ```json 代码块或纯 JSON）中解析画布操作计划。
bool parsePlan(const QString &text, Plan *out, QString *error = nullptr);

// 去掉回复中已被识别为画布操作计划的 JSON 代码块，用于聊天展示。
QString stripPlanBlock(const QString &text);

// op / shape / 锚点 / 路由 / 线型 / 箭头名称归一化
QString opName(Op op);
shapes::Kind shapeKindFromName(const QString &name);
int anchorFromName(const QString &name, int fallback = -1);
int routeFromName(const QString &name, int fallback);
Qt::PenStyle lineStyleFromName(const QString &name, Qt::PenStyle fallback);
int arrowFromName(const QString &name, int fallback);
QString routeName(int route);
QString lineStyleName(Qt::PenStyle style);
QString arrowName(int arrow);

} // namespace aiactions
