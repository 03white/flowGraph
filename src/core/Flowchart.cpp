#include "core/Flowchart.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QMap>
#include <QPointF>
#include <QQueue>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>

#include <algorithm>
#include <cmath>
#include <functional>

namespace flowchart {

namespace {

constexpr int kMaxNodes = 60;
constexpr double kMargin = 60.0;

QString normalizedType(const QString &raw)
{
    const QString type = raw.trimmed().toLower();
    if (type == QLatin1String("decision") || type == QLatin1String("condition")
        || type == QLatin1String("judge") || type == QLatin1String("if")
        || type == QLatin1String("branch")) {
        return QStringLiteral("decision");
    }
    if (type == QLatin1String("start-end") || type == QLatin1String("start")
        || type == QLatin1String("end")
        || type == QLatin1String("begin") || type == QLatin1String("stop")
        || type == QLatin1String("finish") || type == QLatin1String("terminator")) {
        return QStringLiteral("start-end");
    }
    if (type == QLatin1String("io") || type == QLatin1String("input")
        || type == QLatin1String("output") || type == QLatin1String("data")
        || type == QLatin1String("input-output")) {
        return QStringLiteral("io");
    }
    if (type == QLatin1String("document") || type == QLatin1String("doc")) {
        return QStringLiteral("document");
    }
    if (type == QLatin1String("database") || type == QLatin1String("db")
        || type == QLatin1String("storage") || type == QLatin1String("store")
        || type == QLatin1String("cylinder")) {
        return QStringLiteral("database");
    }
    if (type == QLatin1String("ellipse") || type == QLatin1String("circle")
        || type == QLatin1String("connector")) {
        return QStringLiteral("ellipse");
    }
    if (type == QLatin1String("process") || type == QLatin1String("action")
        || type == QLatin1String("step") || type == QLatin1String("task")
        || type == QLatin1String("rect") || type == QLatin1String("operation")) {
        return QStringLiteral("process");
    }
    return QStringLiteral("process");
}

bool tryParseObject(const QString &candidate, Spec *out, QString *error)
{
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(candidate.trimmed().toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error)
            *error = QStringLiteral("JSON 解析失败：%1").arg(parseError.errorString());
        return false;
    }
    const QJsonObject root = doc.object();
    const QJsonValue nodesValue = root.value(QStringLiteral("nodes"));
    if (!nodesValue.isArray() || nodesValue.toArray().isEmpty()) {
        if (error)
            *error = QStringLiteral("流程图 JSON 缺少 nodes 数组");
        return false;
    }

    Spec spec;
    spec.title = root.value(QStringLiteral("title")).toString().trimmed();
    const QString direction = root.value(QStringLiteral("direction")).toString().trimmed().toUpper();
    spec.leftToRight = direction == QLatin1String("LR") || direction == QLatin1String("RL")
                       || direction == QLatin1String("HORIZONTAL");

    QSet<QString> usedIds;
    const QJsonArray nodesArray = nodesValue.toArray();
    for (int i = 0; i < nodesArray.size() && spec.nodes.size() < kMaxNodes; ++i) {
        const QJsonValue nodeValue = nodesArray.at(i);
        if (!nodeValue.isObject())
            continue;
        const QJsonObject obj = nodeValue.toObject();
        Node node;
        node.id = obj.value(QStringLiteral("id")).toVariant().toString().trimmed();
        if (node.id.isEmpty())
            node.id = QStringLiteral("n%1").arg(i + 1);
        if (usedIds.contains(node.id)) {
            int suffix = 2;
            QString candidate;
            do {
                candidate = QStringLiteral("%1_%2").arg(node.id).arg(suffix++);
            } while (usedIds.contains(candidate));
            node.id = candidate;
        }
        usedIds.insert(node.id);
        node.label = obj.value(QStringLiteral("label")).toString().trimmed();
        if (node.label.isEmpty())
            node.label = obj.value(QStringLiteral("text")).toString().trimmed();
        if (node.label.isEmpty())
            node.label = node.id;
        node.type = normalizedType(obj.value(QStringLiteral("type")).toString());
        spec.nodes.append(node);
    }
    if (spec.nodes.isEmpty()) {
        if (error)
            *error = QStringLiteral("流程图中没有有效节点");
        return false;
    }

    QSet<QString> validIds;
    for (const Node &node : spec.nodes)
        validIds.insert(node.id);
    const QJsonArray edgesArray = root.value(QStringLiteral("edges")).toArray();
    for (const QJsonValue &edgeValue : edgesArray) {
        if (!edgeValue.isObject())
            continue;
        const QJsonObject obj = edgeValue.toObject();
        Edge edge;
        edge.from = obj.value(QStringLiteral("from")).toVariant().toString().trimmed();
        edge.to = obj.value(QStringLiteral("to")).toVariant().toString().trimmed();
        if (edge.from == edge.to || !validIds.contains(edge.from) || !validIds.contains(edge.to))
            continue;
        edge.label = obj.value(QStringLiteral("label")).toString().trimmed();
        if (edge.label.isEmpty())
            edge.label = obj.value(QStringLiteral("condition")).toString().trimmed();
        spec.edges.append(edge);
    }

    if (out)
        *out = spec;
    if (error)
        error->clear();
    return true;
}

QStringList fencedBlocks(const QString &text)
{
    QStringList blocks;
    static const QRegularExpression fence(
        QStringLiteral("```(?:json|flowchart|flow|fg)?\\s*\\n?(.*?)```"),
        QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);
    auto it = fence.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        blocks.append(match.captured(1).trimmed());
    }
    return blocks;
}

QSizeF nodeSizeFor(const Node &node, shapes::Kind kind)
{
    const int len = std::max(2, int(node.label.size()));
    switch (kind) {
    case shapes::Kind::RoundRect:
        return QSizeF(std::clamp(70.0 + 15.0 * len, 110.0, 200.0), 46.0);
    case shapes::Kind::Diamond:
        return QSizeF(std::clamp(96.0 + 14.0 * len, 156.0, 280.0), 88.0);
    case shapes::Kind::Parallelogram:
        return QSizeF(std::clamp(78.0 + 15.0 * len, 150.0, 260.0), 56.0);
    case shapes::Kind::Document:
        return QSizeF(std::clamp(78.0 + 15.0 * len, 150.0, 260.0), 62.0);
    case shapes::Kind::Cylinder:
        return QSizeF(std::clamp(72.0 + 15.0 * len, 132.0, 220.0), 78.0);
    case shapes::Kind::Ellipse:
        return QSizeF(std::clamp(72.0 + 15.0 * len, 132.0, 220.0), 68.0);
    default:
        return QSizeF(std::clamp(76.0 + 15.0 * len, 150.0, 260.0), 58.0);
    }
}

} // namespace

shapes::Kind kindForType(const QString &type)
{
    const QString normalized = normalizedType(type);
    if (normalized == QLatin1String("start-end"))
        return shapes::Kind::RoundRect;
    if (normalized == QLatin1String("decision"))
        return shapes::Kind::Diamond;
    if (normalized == QLatin1String("io"))
        return shapes::Kind::Parallelogram;
    if (normalized == QLatin1String("document"))
        return shapes::Kind::Document;
    if (normalized == QLatin1String("database"))
        return shapes::Kind::Cylinder;
    if (normalized == QLatin1String("ellipse"))
        return shapes::Kind::Ellipse;
    return shapes::Kind::Rect;
}

bool parseSpec(const QString &text, Spec *out, QString *error)
{
    if (text.trimmed().isEmpty()) {
        if (error)
            *error = QStringLiteral("回复内容为空");
        return false;
    }

    QString firstError;
    const QStringList blocks = fencedBlocks(text);
    for (const QString &block : blocks) {
        if (!block.contains(QLatin1Char('{')))
            continue;
        QString candidateError;
        if (tryParseObject(block, out, &candidateError))
            return true;
        if (firstError.isEmpty())
            firstError = candidateError;
    }

    const int firstBrace = text.indexOf(QLatin1Char('{'));
    const int lastBrace = text.lastIndexOf(QLatin1Char('}'));
    if (firstBrace >= 0 && lastBrace > firstBrace) {
        QString candidateError;
        if (tryParseObject(text.mid(firstBrace, lastBrace - firstBrace + 1), out,
                           &candidateError)) {
            return true;
        }
        if (firstError.isEmpty())
            firstError = candidateError;
    }

    if (error)
        *error = firstError.isEmpty() ? QStringLiteral("未在回复中找到可用的流程图 JSON") : firstError;
    return false;
}

QString stripSpecBlock(const QString &text)
{
    static const QRegularExpression fence(
        QStringLiteral("```(?:json|flowchart|flow|fg)?\\s*\\n?(.*?)```"),
        QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);
    auto it = fence.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();
        Spec spec;
        if (tryParseObject(match.captured(1).trimmed(), &spec, nullptr)) {
            QString result = text;
            result.remove(match.capturedStart(), match.capturedLength());
            return result.trimmed();
        }
    }

    Spec rawSpec;
    if (tryParseObject(text.trimmed(), &rawSpec, nullptr))
        return QString();
    return text;
}

Layout layoutSpec(const Spec &spec, const QSizeF &pageSize)
{
    Layout result;
    const int count = spec.nodes.size();
    if (count == 0)
        return result;

    QMap<QString, int> indexById;
    for (int i = 0; i < count; ++i)
        indexById.insert(spec.nodes.at(i).id, i);

    struct EdgeIndexed
    {
        int from = -1;
        int to = -1;
        int edgeIndex = -1;
    };
    QVector<EdgeIndexed> edges;
    edges.reserve(spec.edges.size());
    QVector<QVector<int>> outgoing(count);
    for (int i = 0; i < spec.edges.size(); ++i) {
        const Edge &edge = spec.edges.at(i);
        if (!indexById.contains(edge.from) || !indexById.contains(edge.to))
            continue;
        const int from = indexById.value(edge.from);
        const int to = indexById.value(edge.to);
        if (from == to)
            continue;
        edges.append({from, to, i});
        outgoing[from].append(edges.size() - 1);
    }

    // DFS 标记回边（例如驳回/重试环路），其余边用于分层
    QVector<int> state(count, 0);
    QVector<bool> backEdge(edges.size(), false);
    std::function<void(int)> dfs = [&](int u) {
        state[u] = 1;
        for (int edgePos : outgoing.at(u)) {
            const int v = edges.at(edgePos).to;
            if (state.at(v) == 0) {
                dfs(v);
            } else if (state.at(v) == 1) {
                backEdge[edgePos] = true;
            }
        }
        state[u] = 2;
    };
    for (int i = 0; i < count; ++i) {
        if (state.at(i) == 0)
            dfs(i);
    }

    QVector<int> indegree(count, 0);
    QVector<QVector<int>> forward(count);
    for (int i = 0; i < edges.size(); ++i) {
        if (backEdge.at(i))
            continue;
        const EdgeIndexed &edge = edges.at(i);
        forward[edge.from].append(edge.to);
        indegree[edge.to] += 1;
    }

    QVector<int> rank(count, 0);
    QQueue<int> queue;
    for (int i = 0; i < count; ++i) {
        if (indegree.at(i) == 0)
            queue.enqueue(i);
    }
    QVector<int> topo;
    while (!queue.isEmpty()) {
        const int u = queue.dequeue();
        topo.append(u);
        for (int v : forward.at(u)) {
            rank[v] = std::max(rank[v], rank[u] + 1);
            if (--indegree[v] == 0)
                queue.enqueue(v);
        }
    }
    // 理论上 DFS 去回边后无环；如仍有剩余节点则保持原顺位追加
    for (int i = 0; i < count; ++i) {
        if (rank.at(i) == 0 && !topo.contains(i))
            topo.append(i);
    }

    int maxLayer = 0;
    for (int r : rank)
        maxLayer = std::max(maxLayer, r);
    QVector<QVector<int>> layers(maxLayer + 1);
    for (int i = 0; i < count; ++i)
        layers[rank.at(i)].append(i);

    // 按上一层父节点平均位置做一次排序，减少分支交叉
    for (int layer = 1; layer < layers.size(); ++layer) {
        QVector<int> &current = layers[layer];
        if (current.size() <= 1)
            continue;
        QMap<int, double> barycenter;
        for (int nodeIndex : current) {
            double sum = 0.0;
            int n = 0;
            for (int edgeIndex = 0; edgeIndex < edges.size(); ++edgeIndex) {
                const EdgeIndexed &edge = edges.at(edgeIndex);
                if (backEdge.at(edgeIndex))
                    continue;
                if (edge.to == nodeIndex && rank.at(edge.from) < layer) {
                    const QVector<int> &prev = layers.at(rank.at(edge.from));
                    sum += prev.indexOf(edge.from);
                    ++n;
                }
            }
            barycenter.insert(nodeIndex, n > 0 ? sum / n : current.size() * 1.5);
        }
        std::stable_sort(current.begin(), current.end(), [&](int a, int b) {
            return barycenter.value(a) < barycenter.value(b);
        });
    }

    QVector<shapes::Kind> kinds(count);
    QVector<QSizeF> sizes(count);
    for (int i = 0; i < count; ++i) {
        kinds[i] = kindForType(spec.nodes.at(i).type);
        sizes[i] = nodeSizeFor(spec.nodes.at(i), kinds.at(i));
    }

    const bool leftToRight = spec.leftToRight;
    const double gapX = leftToRight ? 84.0 : 44.0;
    const double gapY = leftToRight ? 38.0 : 64.0;

    double contentW = 0.0;
    double contentH = 0.0;
    if (!leftToRight) {
        QVector<double> rowH(layers.size(), 0.0);
        QVector<double> rowW(layers.size(), 0.0);
        for (int r = 0; r < layers.size(); ++r) {
            for (int nodeIndex : layers.at(r)) {
                rowH[r] = std::max(rowH[r], sizes.at(nodeIndex).height());
                rowW[r] += sizes.at(nodeIndex).width();
            }
            if (layers.at(r).size() > 1)
                rowW[r] += gapX * (layers.at(r).size() - 1);
            contentW = std::max(contentW, rowW.at(r));
        }
        for (int r = 0; r < layers.size(); ++r) {
            contentH += rowH.at(r);
            if (r + 1 < layers.size())
                contentH += gapY;
        }

        const QSizeF required(contentW + kMargin * 2.0, contentH + kMargin * 2.0);
        result.requiredSize = required;
        const double pageW = std::max(pageSize.width() > 0 ? pageSize.width() : required.width(),
                                      required.width());
        const double pageH = std::max(pageSize.height() > 0 ? pageSize.height() : required.height(),
                                      required.height());
        const double originX = std::max(kMargin, (pageW - contentW) / 2.0);
        const double originY = std::max(kMargin, (pageH - contentH) / 2.0);

        double y = originY;
        for (int r = 0; r < layers.size(); ++r) {
            double x = originX + (contentW - rowW.at(r)) / 2.0;
            for (int nodeIndex : layers.at(r)) {
                const QSizeF size = sizes.at(nodeIndex);
                PositionedNode positioned;
                positioned.node = spec.nodes.at(nodeIndex);
                positioned.kind = kinds.at(nodeIndex);
                positioned.layer = r;
                positioned.rect = QRectF(x, y + (rowH.at(r) - size.height()) / 2.0,
                                         size.width(), size.height());
                result.nodes.append(positioned);
                x += size.width() + gapX;
            }
            y += rowH.at(r) + gapY;
        }
    } else {
        QVector<double> colW(layers.size(), 0.0);
        QVector<double> colH(layers.size(), 0.0);
        for (int r = 0; r < layers.size(); ++r) {
            for (int nodeIndex : layers.at(r)) {
                colW[r] = std::max(colW[r], sizes.at(nodeIndex).width());
                colH[r] += sizes.at(nodeIndex).height();
            }
            if (layers.at(r).size() > 1)
                colH[r] += gapY * (layers.at(r).size() - 1);
            contentH = std::max(contentH, colH.at(r));
        }
        for (int r = 0; r < layers.size(); ++r) {
            contentW += colW.at(r);
            if (r + 1 < layers.size())
                contentW += gapX;
        }

        const QSizeF required(contentW + kMargin * 2.0, contentH + kMargin * 2.0);
        result.requiredSize = required;
        const double pageW = std::max(pageSize.width() > 0 ? pageSize.width() : required.width(),
                                      required.width());
        const double pageH = std::max(pageSize.height() > 0 ? pageSize.height() : required.height(),
                                      required.height());
        const double originX = std::max(kMargin, (pageW - contentW) / 2.0);
        const double originY = std::max(kMargin, (pageH - contentH) / 2.0);

        double x = originX;
        for (int r = 0; r < layers.size(); ++r) {
            double y = originY + (contentH - colH.at(r)) / 2.0;
            for (int nodeIndex : layers.at(r)) {
                const QSizeF size = sizes.at(nodeIndex);
                PositionedNode positioned;
                positioned.node = spec.nodes.at(nodeIndex);
                positioned.kind = kinds.at(nodeIndex);
                positioned.layer = r;
                positioned.rect = QRectF(x + (colW.at(r) - size.width()) / 2.0, y,
                                         size.width(), size.height());
                result.nodes.append(positioned);
                y += size.height() + gapY;
            }
            x += colW.at(r) + gapX;
        }
    }

    // 计算每条边两端锚点：按两节点中心相对方向选最近的 4 个锚点之一
    auto rectForNode = [&](int nodeIndex) -> QRectF {
        for (const PositionedNode &positioned : result.nodes) {
            if (positioned.node.id == spec.nodes.at(nodeIndex).id)
                return positioned.rect;
        }
        return QRectF();
    };
    for (const EdgeIndexed &edge : edges) {
        const QRectF fromRect = rectForNode(edge.from);
        const QRectF toRect = rectForNode(edge.to);
        const QPointF delta = toRect.center() - fromRect.center();
        PositionedEdge positioned;
        positioned.edge = spec.edges.at(edge.edgeIndex);
        if (std::abs(delta.x()) > std::abs(delta.y()) * 1.05) {
            positioned.fromAnchor = delta.x() >= 0 ? 1 : 3;
            positioned.toAnchor = delta.x() >= 0 ? 3 : 1;
        } else if (delta.y() >= 0) {
            positioned.fromAnchor = 2;
            positioned.toAnchor = 0;
        } else {
            positioned.fromAnchor = 0;
            positioned.toAnchor = 2;
        }
        result.edges.append(positioned);
    }

    return result;
}

} // namespace flowchart
