#include "core/AiActions.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QStringList>

namespace aiactions {

namespace {

QString normalizeToken(const QString &raw)
{
    QString s = raw.trimmed().toLower();
    s.replace(QLatin1Char('-'), QLatin1Char('_'));
    s.replace(QLatin1Char(' '), QLatin1Char('_'));
    return s;
}

bool parseOp(const QString &raw, Op *op)
{
    const QString token = normalizeToken(raw);
    if (token == QLatin1String("add_shape") || token == QLatin1String("addshape")
        || token == QLatin1String("create_shape") || token == QLatin1String("draw_shape")
        || token == QLatin1String("add_node") || token == QLatin1String("draw")) {
        *op = Op::AddShape;
        return true;
    }
    if (token == QLatin1String("update_shape") || token == QLatin1String("updateshape")
        || token == QLatin1String("modify_shape") || token == QLatin1String("set_shape")
        || token == QLatin1String("edit_shape") || token == QLatin1String("update_node")) {
        *op = Op::UpdateShape;
        return true;
    }
    if (token == QLatin1String("delete") || token == QLatin1String("remove")
        || token == QLatin1String("delete_shape") || token == QLatin1String("delete_connector")
        || token == QLatin1String("remove_shape") || token == QLatin1String("remove_connector")) {
        *op = Op::Delete;
        return true;
    }
    if (token == QLatin1String("add_connector") || token == QLatin1String("addconnector")
        || token == QLatin1String("connect") || token == QLatin1String("link")
        || token == QLatin1String("add_edge")) {
        *op = Op::AddConnector;
        return true;
    }
    if (token == QLatin1String("update_connector") || token == QLatin1String("updateconnector")
        || token == QLatin1String("modify_connector") || token == QLatin1String("set_connector")
        || token == QLatin1String("edit_connector") || token == QLatin1String("update_edge")) {
        *op = Op::UpdateConnector;
        return true;
    }
    if (token == QLatin1String("clear") || token == QLatin1String("clear_canvas")
        || token == QLatin1String("reset") || token == QLatin1String("reset_canvas")) {
        *op = Op::Clear;
        return true;
    }
    return false;
}

bool tryParsePlanObject(const QString &candidate, Plan *out, QString *error)
{
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(candidate.trimmed().toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error)
            *error = QStringLiteral("JSON 解析失败：%1").arg(parseError.errorString());
        return false;
    }
    const QJsonObject root = doc.object();
    Plan plan;
    plan.title = root.value(QStringLiteral("title")).toString().trimmed();

    QJsonArray array;
    if (root.value(QStringLiteral("actions")).isArray())
        array = root.value(QStringLiteral("actions")).toArray();
    else if (root.value(QStringLiteral("operations")).isArray())
        array = root.value(QStringLiteral("operations")).toArray();
    else if (root.contains(QStringLiteral("op")) || root.contains(QStringLiteral("action")))
        array.append(root);

    if (array.isEmpty()) {
        if (error)
            *error = QStringLiteral("画布操作计划缺少 actions 数组");
        return false;
    }

    for (const QJsonValue &value : array) {
        if (!value.isObject())
            continue;
        const QJsonObject obj = value.toObject();
        QString opToken = obj.value(QStringLiteral("op")).toString().trimmed();
        if (opToken.isEmpty())
            opToken = obj.value(QStringLiteral("action")).toString().trimmed();
        Op op;
        if (!parseOp(opToken, &op))
            continue;
        Action action;
        action.op = op;
        action.data = obj;
        action.id = obj.value(QStringLiteral("id")).toVariant().toString().trimmed();
        if (action.id.isEmpty())
            action.id = obj.value(QStringLiteral("shape_id")).toVariant().toString().trimmed();
        if (action.id.isEmpty())
            action.id = obj.value(QStringLiteral("connector_id")).toVariant().toString().trimmed();
        plan.actions.append(action);
    }
    if (plan.actions.isEmpty()) {
        if (error)
            *error = QStringLiteral("画布操作计划中没有有效动作");
        return false;
    }
    if (out)
        *out = plan;
    if (error)
        error->clear();
    return true;
}

QStringList fencedBlocks(const QString &text)
{
    QStringList blocks;
    static const QRegularExpression fence(
        QStringLiteral("```(?:json|actions|flowchart|flow|fg)?\\s*\\n?(.*?)```"),
        QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);
    auto it = fence.globalMatch(text);
    while (it.hasNext())
        blocks.append(it.next().captured(1).trimmed());
    return blocks;
}

} // namespace

bool parsePlan(const QString &text, Plan *out, QString *error)
{
    if (text.trimmed().isEmpty()) {
        if (error)
            *error = QStringLiteral("回复内容为空");
        return false;
    }
    QString firstError;
    for (const QString &block : fencedBlocks(text)) {
        if (!block.contains(QLatin1Char('{')))
            continue;
        QString candidateError;
        if (tryParsePlanObject(block, out, &candidateError))
            return true;
        if (firstError.isEmpty())
            firstError = candidateError;
    }
    const int firstBrace = text.indexOf(QLatin1Char('{'));
    const int lastBrace = text.lastIndexOf(QLatin1Char('}'));
    if (firstBrace >= 0 && lastBrace > firstBrace) {
        QString candidateError;
        if (tryParsePlanObject(text.mid(firstBrace, lastBrace - firstBrace + 1), out,
                               &candidateError)) {
            return true;
        }
        if (firstError.isEmpty())
            firstError = candidateError;
    }
    if (error)
        *error = firstError.isEmpty() ? QStringLiteral("未在回复中找到画布操作 JSON") : firstError;
    return false;
}

QString stripPlanBlock(const QString &text)
{
    static const QRegularExpression fence(
        QStringLiteral("```(?:json|actions|flowchart|flow|fg)?\\s*\\n?(.*?)```"),
        QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);
    auto it = fence.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        Plan plan;
        if (tryParsePlanObject(match.captured(1).trimmed(), &plan, nullptr)) {
            QString result = text;
            result.remove(match.capturedStart(), match.capturedLength());
            return result.trimmed();
        }
    }
    Plan rawPlan;
    if (tryParsePlanObject(text.trimmed(), &rawPlan, nullptr))
        return QString();
    return text;
}

Destruction assessDestruction(const Plan &plan,
                              const QSet<QString> &existingShapeIds,
                              const QSet<QString> &existingConnectorIds)
{
    Destruction result;
    const bool hasExisting = !existingShapeIds.isEmpty() || !existingConnectorIds.isEmpty();
    QSet<QString> createdShapeIds;
    QSet<QString> createdConnectorIds;
    for (const Action &action : plan.actions) {
        if (action.id.isEmpty())
            continue;
        if (action.op == Op::AddShape)
            createdShapeIds.insert(action.id);
        else if (action.op == Op::AddConnector)
            createdConnectorIds.insert(action.id);
    }
    QSet<QString> counted;
    for (const Action &action : plan.actions) {
        if (action.op == Op::Clear) {
            if (hasExisting)
                result.clearsCanvas = true;
        } else if (action.op == Op::Delete && !action.id.isEmpty()
                   && !counted.contains(action.id)) {
            counted.insert(action.id);
            if (existingShapeIds.contains(action.id) && !createdShapeIds.contains(action.id))
                ++result.deletedShapes;
            else if (existingConnectorIds.contains(action.id)
                     && !createdConnectorIds.contains(action.id))
                ++result.deletedConnectors;
        }
    }
    return result;
}

QString opName(Op op)
{
    switch (op) {
    case Op::AddShape: return QStringLiteral("add_shape");
    case Op::UpdateShape: return QStringLiteral("update_shape");
    case Op::Delete: return QStringLiteral("delete");
    case Op::AddConnector: return QStringLiteral("add_connector");
    case Op::UpdateConnector: return QStringLiteral("update_connector");
    case Op::Clear: return QStringLiteral("clear");
    }
    return QString();
}

shapes::Kind shapeKindFromName(const QString &name)
{
    const QString token = normalizeToken(name);
    if (token.isEmpty())
        return shapes::Kind::Rect;
    if (token == QLatin1String("circle") || token == QLatin1String("round")
        || token == QLatin1String("oval") || token == QLatin1String("ellipse")
        || token == QStringLiteral("圆") || token == QStringLiteral("圆形")
        || token == QStringLiteral("椭圆")) {
        return shapes::Kind::Ellipse;
    }
    if (token == QLatin1String("roundrect") || token == QLatin1String("round_rect")
        || token == QLatin1String("rounded_rect") || token == QLatin1String("roundedrect")
        || token == QLatin1String("rounded") || token == QStringLiteral("圆角矩形")
        || token == QStringLiteral("胶囊")) {
        return shapes::Kind::RoundRect;
    }
    if (token == QLatin1String("rect") || token == QLatin1String("rectangle")
        || token == QLatin1String("square") || token == QStringLiteral("矩形")
        || token == QStringLiteral("方框") || token == QStringLiteral("正方形")) {
        return shapes::Kind::Rect;
    }
    if (token == QLatin1String("diamond") || token == QLatin1String("rhombus")
        || token == QStringLiteral("菱形")) {
        return shapes::Kind::Diamond;
    }
    if (token == QLatin1String("triangle") || token == QStringLiteral("三角形")) {
        return shapes::Kind::Triangle;
    }
    if (token == QLatin1String("pentagon") || token == QStringLiteral("五边形")) {
        return shapes::Kind::Pentagon;
    }
    if (token == QLatin1String("hexagon") || token == QStringLiteral("六边形")) {
        return shapes::Kind::Hexagon;
    }
    if (token == QLatin1String("star") || token == QStringLiteral("星形")
        || token == QStringLiteral("五角星")) {
        return shapes::Kind::Star;
    }
    if (token == QLatin1String("parallelogram") || token == QStringLiteral("平行四边形")) {
        return shapes::Kind::Parallelogram;
    }
    if (token == QLatin1String("document") || token == QStringLiteral("文档")) {
        return shapes::Kind::Document;
    }
    if (token == QLatin1String("cylinder") || token == QLatin1String("database")
        || token == QLatin1String("db") || token == QStringLiteral("圆柱")
        || token == QStringLiteral("数据库")) {
        return shapes::Kind::Cylinder;
    }
    if (token == QLatin1String("arrow") || token == QStringLiteral("箭头")) {
        return shapes::Kind::Arrow;
    }
    if (token == QLatin1String("line") || token == QStringLiteral("直线")) {
        return shapes::Kind::Line;
    }
    if (token == QLatin1String("polyline") || token == QStringLiteral("折线")) {
        return shapes::Kind::Polyline;
    }
    if (token == QLatin1String("text") || token == QStringLiteral("文本")
        || token == QStringLiteral("文字")) {
        return shapes::Kind::Text;
    }
    return shapes::Kind::Rect;
}

int anchorFromName(const QString &name, int fallback)
{
    if (name.trimmed().isEmpty())
        return fallback;
    const QString token = normalizeToken(name);
    if (token == QLatin1String("top") || token == QLatin1String("up")
        || token == QLatin1String("上") || token == QLatin1String("0")) {
        return 0;
    }
    if (token == QLatin1String("right") || token == QLatin1String("右")
        || token == QLatin1String("1")) {
        return 1;
    }
    if (token == QLatin1String("bottom") || token == QLatin1String("down")
        || token == QLatin1String("下") || token == QLatin1String("2")) {
        return 2;
    }
    if (token == QLatin1String("left") || token == QLatin1String("左")
        || token == QLatin1String("3")) {
        return 3;
    }
    bool ok = false;
    const int num = token.toInt(&ok);
    if (ok && num >= 0 && num <= 3)
        return num;
    return fallback;
}

int routeFromName(const QString &name, int fallback)
{
    if (name.trimmed().isEmpty())
        return fallback;
    const QString token = normalizeToken(name);
    if (token == QLatin1String("straight") || token == QLatin1String("line")
        || token == QLatin1String("直线")) {
        return 0;
    }
    if (token == QLatin1String("orthogonal") || token == QLatin1String("elbow")
        || token == QLatin1String("right_angle") || token == QLatin1String("折线")
        || token == QLatin1String("正交")) {
        return 1;
    }
    if (token == QLatin1String("curve") || token == QLatin1String("curved")
        || token == QLatin1String("bezier") || token == QLatin1String("曲线")) {
        return 2;
    }
    bool ok = false;
    const int num = token.toInt(&ok);
    if (ok && num >= 0 && num <= 2)
        return num;
    return QLatin1String("straight") == token ? 0 : fallback;
}

Qt::PenStyle lineStyleFromName(const QString &name, Qt::PenStyle fallback)
{
    if (name.trimmed().isEmpty())
        return fallback;
    const QString token = normalizeToken(name);
    if (token == QLatin1String("solid") || token == QStringLiteral("实线"))
        return Qt::SolidLine;
    if (token == QLatin1String("dashed") || token == QLatin1String("dash")
        || token == QStringLiteral("虚线")) {
        return Qt::DashLine;
    }
    if (token == QLatin1String("dotted") || token == QLatin1String("dot")
        || token == QStringLiteral("点线")) {
        return Qt::DotLine;
    }
    if (token == QLatin1String("dashdot") || token == QLatin1String("dash_dot")
        || token == QStringLiteral("点划线")) {
        return Qt::DashDotLine;
    }
    return fallback;
}

int arrowFromName(const QString &name, int fallback)
{
    if (name.trimmed().isEmpty())
        return fallback;
    const QString token = normalizeToken(name);
    if (token == QLatin1String("none") || token == QLatin1String("no")
        || token == QStringLiteral("无")) {
        return 0;
    }
    if (token == QLatin1String("solid") || token == QLatin1String("filled")
        || token == QLatin1String("arrow") || token == QStringLiteral("实心")) {
        return 1;
    }
    if (token == QLatin1String("hollow") || token == QLatin1String("open")
        || token == QStringLiteral("空心")) {
        return 2;
    }
    if (token == QLatin1String("dot") || token == QLatin1String("circle")
        || token == QStringLiteral("圆点")) {
        return 3;
    }
    bool ok = false;
    const int num = token.toInt(&ok);
    if (ok && num >= 0 && num <= 3)
        return num;
    return fallback;
}

QString routeName(int route)
{
    if (route == 0)
        return QStringLiteral("straight");
    if (route == 2)
        return QStringLiteral("curve");
    return QStringLiteral("orthogonal");
}

QString lineStyleName(Qt::PenStyle style)
{
    switch (style) {
    case Qt::DashLine: return QStringLiteral("dashed");
    case Qt::DotLine: return QStringLiteral("dotted");
    case Qt::DashDotLine: return QStringLiteral("dashdot");
    default: return QStringLiteral("solid");
    }
}

QString arrowName(int arrow)
{
    switch (arrow) {
    case 0: return QStringLiteral("none");
    case 2: return QStringLiteral("hollow");
    case 3: return QStringLiteral("dot");
    default: return QStringLiteral("solid");
    }
}

} // namespace aiactions
