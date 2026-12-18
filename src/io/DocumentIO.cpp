#include "DocumentIO.h"

#include "core/Document.h"

#include <QFile>
#include <QFont>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSaveFile>
#include <QSet>

#include <algorithm>

namespace {

QString colorToJson(const QColor &color)
{
    return color.name(QColor::HexArgb);
}

QColor colorFromJson(const QJsonValue &value, const QColor &fallback)
{
    if (!value.isString())
        return fallback;
    const QColor color(value.toString());
    return color.isValid() ? color : fallback;
}

QJsonArray rectToJson(const QRectF &rect)
{
    return QJsonArray{rect.x(), rect.y(), rect.width(), rect.height()};
}

QRectF rectFromJson(const QJsonValue &value, const QRectF &fallback)
{
    if (!value.isArray() || value.toArray().size() != 4)
        return fallback;
    const QJsonArray array = value.toArray();
    return QRectF(array.at(0).toDouble(), array.at(1).toDouble(),
                  array.at(2).toDouble(), array.at(3).toDouble());
}

QJsonObject styleToJson(const ShapeStyle &style)
{
    QJsonObject text;
    text.insert(QStringLiteral("color"), colorToJson(style.textColor));
    text.insert(QStringLiteral("family"), style.textFont.family());
    text.insert(QStringLiteral("size"),
                style.textFont.pixelSize() > 0 ? style.textFont.pixelSize() : style.textSize);
    text.insert(QStringLiteral("bold"), style.textFont.bold());
    text.insert(QStringLiteral("italic"), style.textFont.italic());
    text.insert(QStringLiteral("underline"), style.textFont.underline());
    text.insert(QStringLiteral("align"), int(style.textAlign));

    QJsonObject object;
    object.insert(QStringLiteral("fill"), colorToJson(style.fill));
    object.insert(QStringLiteral("stroke"), colorToJson(style.stroke));
    object.insert(QStringLiteral("lineWidth"), style.lineWidth);
    object.insert(QStringLiteral("lineStyle"), int(style.lineStyle));
    object.insert(QStringLiteral("filled"), style.filled);
    object.insert(QStringLiteral("radius"), style.radius);
    object.insert(QStringLiteral("shadow"), style.shadow);
    object.insert(QStringLiteral("text"), text);
    return object;
}

ShapeStyle styleFromJson(const QJsonObject &object)
{
    ShapeStyle style;
    style.fill = colorFromJson(object.value(QStringLiteral("fill")), style.fill);
    style.stroke = colorFromJson(object.value(QStringLiteral("stroke")), style.stroke);
    style.lineWidth = object.value(QStringLiteral("lineWidth")).toDouble(style.lineWidth);
    style.lineStyle = Qt::PenStyle(object.value(QStringLiteral("lineStyle"))
                                       .toInt(int(style.lineStyle)));
    style.filled = object.value(QStringLiteral("filled")).toBool(style.filled);
    style.radius = std::clamp(object.value(QStringLiteral("radius")).toDouble(style.radius),
                              0.0, 200.0);
    style.shadow = object.value(QStringLiteral("shadow")).toBool(style.shadow);

    const QJsonObject text = object.value(QStringLiteral("text")).toObject();
    style.textColor = colorFromJson(text.value(QStringLiteral("color")), style.textColor);
    style.textSize = text.value(QStringLiteral("size")).toInt(style.textSize);

    QFont font;
    const QString family = text.value(QStringLiteral("family")).toString();
    if (!family.isEmpty())
        font.setFamily(family);
    font.setPixelSize(std::max(6, style.textSize));
    font.setBold(text.value(QStringLiteral("bold")).toBool(false));
    font.setItalic(text.value(QStringLiteral("italic")).toBool(false));
    font.setUnderline(text.value(QStringLiteral("underline")).toBool(false));
    style.textFont = font;
    style.textAlign = Qt::Alignment(text.value(QStringLiteral("align")).toInt(int(style.textAlign)));

    return style;
}

QJsonObject shapeToJson(const ShapeItem *item)
{
    QJsonObject object;
    object.insert(QStringLiteral("id"), item->id);
    object.insert(QStringLiteral("type"), shapes::typeName(item->kind));
    object.insert(QStringLiteral("rect"), rectToJson(item->rect));
    object.insert(QStringLiteral("rotation"), item->rotation);
    object.insert(QStringLiteral("style"), styleToJson(item->style));
    object.insert(QStringLiteral("text"), item->text);
    if (item->locked)
        object.insert(QStringLiteral("locked"), true);
    if (item->hidden)
        object.insert(QStringLiteral("hidden"), true);
    if (!item->groupId.isEmpty())
        object.insert(QStringLiteral("groupId"), item->groupId);
    if (item->kind == shapes::Kind::Path) {
        object.insert(QStringLiteral("path"), item->customPathData);
        const QRectF bounds = item->customPathBounds;
        object.insert(QStringLiteral("pathBounds"),
                      QJsonArray{bounds.x(), bounds.y(), bounds.width(), bounds.height()});
    }
    return object;
}

QJsonObject endToJson(const ConnectorEnd &end)
{
    QJsonObject object;
    if (end.attached()) {
        object.insert(QStringLiteral("item"), end.itemId);
        object.insert(QStringLiteral("anchor"), end.anchor);
    } else {
        object.insert(QStringLiteral("x"), end.freePos.x());
        object.insert(QStringLiteral("y"), end.freePos.y());
    }
    return object;
}

bool endFromJson(const QJsonObject &object, const QSet<QString> &knownIds, ConnectorEnd *end)
{
    const QString itemId = object.value(QStringLiteral("item")).toString();
    if (!itemId.isEmpty()) {
        if (!knownIds.contains(itemId))
            return false;
        end->itemId = itemId;
        end->anchor = object.value(QStringLiteral("anchor")).toInt(-1);
        return end->anchor >= 0 && end->anchor <= 3;
    }

    end->freePos = QPointF(object.value(QStringLiteral("x")).toDouble(),
                          object.value(QStringLiteral("y")).toDouble());
    return true;
}

QJsonObject connectorToJson(const Connector *connector)
{
    QJsonObject object;
    object.insert(QStringLiteral("id"), connector->id);
    object.insert(QStringLiteral("from"), endToJson(connector->from));
    object.insert(QStringLiteral("to"), endToJson(connector->to));
    object.insert(QStringLiteral("style"), styleToJson(connector->style));
    object.insert(QStringLiteral("startArrow"), connector->startArrow);
    object.insert(QStringLiteral("endArrow"), connector->endArrow);
    object.insert(QStringLiteral("route"), connector->route);
    object.insert(QStringLiteral("bendOffset"), connector->bendOffset);
    object.insert(QStringLiteral("label"), connector->label);
    object.insert(QStringLiteral("labelBg"), colorToJson(connector->labelBg));
    return object;
}

QJsonObject setupToJson(const Page &page)
{
    QJsonObject setup;
    setup.insert(QStringLiteral("width"), page.size.width());
    setup.insert(QStringLiteral("height"), page.size.height());
    setup.insert(QStringLiteral("background"), colorToJson(page.background));
    setup.insert(QStringLiteral("gridSize"), page.gridSize);
    setup.insert(QStringLiteral("gridVisible"), page.gridVisible);
    setup.insert(QStringLiteral("snapToGrid"), page.snapToGrid);
    return setup;
}

bool parseSetup(const QJsonObject &setup, Page *page, QString *error)
{
    const double width = setup.value(QStringLiteral("width")).toDouble(page->size.width());
    const double height = setup.value(QStringLiteral("height")).toDouble(page->size.height());
    if (width < 1 || height < 1) {
        if (error)
            *error = QStringLiteral("页面尺寸无效");
        return false;
    }
    page->size = QSizeF(width, height);
    page->background = colorFromJson(setup.value(QStringLiteral("background")), Qt::white);
    page->gridSize = std::max(1.0, setup.value(QStringLiteral("gridSize")).toDouble(20.0));
    page->gridVisible = setup.value(QStringLiteral("gridVisible")).toBool(true);
    page->snapToGrid = setup.value(QStringLiteral("snapToGrid")).toBool(true);
    return true;
}

void parseItemsAndConnectors(const QJsonArray &items, const QJsonArray &connectors, Page *page)
{
    QSet<QString> knownIds;
    for (const QJsonValue &value : items) {
        const QJsonObject object = value.toObject();
        const QString type = object.value(QStringLiteral("type")).toString();
        const shapes::Def *def = shapes::findByTypeName(type);
        if (!def)
            continue; // 未知图形类型跳过，不中断整个文件

        auto *item = new ShapeItem(def->kind, rectFromJson(object.value(QStringLiteral("rect")),
                                                           QRectF(0, 0, 160, 80)));
        item->id = object.value(QStringLiteral("id")).toString(item->id);
        item->rotation = object.value(QStringLiteral("rotation")).toDouble(0.0);
        item->style = styleFromJson(object.value(QStringLiteral("style")).toObject());
        item->text = object.value(QStringLiteral("text")).toString();
        item->locked = object.value(QStringLiteral("locked")).toBool(false);
        item->hidden = object.value(QStringLiteral("hidden")).toBool(false);
        item->groupId = object.value(QStringLiteral("groupId")).toString();
        if (item->kind == shapes::Kind::Path) {
            item->setCustomPath(object.value(QStringLiteral("path")).toString());
            const QRectF bounds = rectFromJson(object.value(QStringLiteral("pathBounds")),
                                               item->customPathBounds);
            if (!bounds.isEmpty())
                item->customPathBounds = bounds;
        }
        page->add(item);
        knownIds.insert(item->id);
    }

    for (const QJsonValue &value : connectors) {
        const QJsonObject object = value.toObject();
        auto *connector = new Connector();
        connector->id = object.value(QStringLiteral("id")).toString(connector->id);
        if (!endFromJson(object.value(QStringLiteral("from")).toObject(), knownIds, &connector->from)
            || !endFromJson(object.value(QStringLiteral("to")).toObject(), knownIds,
                            &connector->to)) {
            delete connector;
            continue;
        }
        connector->style = styleFromJson(object.value(QStringLiteral("style")).toObject());
        connector->startArrow = object.value(QStringLiteral("startArrow")).toInt(0);
        connector->endArrow = object.value(QStringLiteral("endArrow")).toInt(1);
        connector->route = std::clamp(object.value(QStringLiteral("route")).toInt(0), 0, 2);
        connector->bendOffset = object.value(QStringLiteral("bendOffset")).toDouble(0.0);
        connector->label = object.value(QStringLiteral("label")).toString();
        connector->labelBg = colorFromJson(object.value(QStringLiteral("labelBg")),
                                           connector->labelBg);
        page->addConnector(connector);
    }
}

} // namespace

namespace DocumentIO {

QJsonObject pageToJson(const Page &page)
{
    QJsonObject pageObject;
    pageObject.insert(QStringLiteral("name"), page.name);
    pageObject.insert(QStringLiteral("setup"), setupToJson(page));

    QJsonArray items;
    for (const ShapeItem *item : page.items)
        items.append(shapeToJson(item));
    pageObject.insert(QStringLiteral("items"), items);

    QJsonArray connectors;
    for (const Connector *connector : page.connectors)
        connectors.append(connectorToJson(connector));
    pageObject.insert(QStringLiteral("connectors"), connectors);

    if (!page.guidesH.isEmpty() || !page.guidesV.isEmpty()) {
        QJsonArray guidesH;
        for (double y : page.guidesH)
            guidesH.append(y);
        QJsonArray guidesV;
        for (double x : page.guidesV)
            guidesV.append(x);
        QJsonObject guides;
        guides.insert(QStringLiteral("h"), guidesH);
        guides.insert(QStringLiteral("v"), guidesV);
        pageObject.insert(QStringLiteral("guides"), guides);
    }
    return pageObject;
}

bool pageFromJson(const QJsonObject &object, Page *page, QString *error)
{
    if (!parseSetup(object.value(QStringLiteral("setup")).toObject(), page, error))
        return false;
    page->name = object.value(QStringLiteral("name")).toString(page->name);
    parseItemsAndConnectors(object.value(QStringLiteral("items")).toArray(),
                            object.value(QStringLiteral("connectors")).toArray(), page);
    const QJsonObject guides = object.value(QStringLiteral("guides")).toObject();
    for (const QJsonValue &v : guides.value(QStringLiteral("h")).toArray()) {
        const double y = v.toDouble();
        if (y >= 0)
            page->guidesH.append(y);
    }
    for (const QJsonValue &v : guides.value(QStringLiteral("v")).toArray()) {
        const double x = v.toDouble();
        if (x >= 0)
            page->guidesV.append(x);
    }
    return true;
}

QJsonObject toJson(const Document &document)
{
    QJsonArray pages;
    for (int i = 0; i < document.pageCount(); ++i)
        pages.append(pageToJson(*document.page(i)));

    QJsonObject root;
    root.insert(QStringLiteral("format"), QString::fromLatin1(kFormatName));
    root.insert(QStringLiteral("version"), kFormatVersion);
    root.insert(QStringLiteral("activePage"), document.currentIndex());
    root.insert(QStringLiteral("pages"), pages);
    return root;
}

bool fromJson(const QJsonObject &root, Document *document, QString *error)
{
    const QString format = root.value(QStringLiteral("format")).toString();
    if (format != QString::fromLatin1(kFormatName)) {
        if (error)
            *error = QStringLiteral("不是 FlowGraph 文档");
        return false;
    }

    const int version = root.value(QStringLiteral("version")).toInt(0);
    if (version <= 0 || version > kFormatVersion) {
        if (error)
            *error = QStringLiteral("文件版本不受支持（v%1）").arg(version);
        return false;
    }

    // 组装页面数组：v1 单页格式包装成一条 pages 记录
    QJsonArray pageArray;
    if (version == 1) {
        QJsonObject pageObject;
        pageObject.insert(QStringLiteral("name"), QStringLiteral("页面 1"));
        pageObject.insert(QStringLiteral("setup"), root.value(QStringLiteral("page")).toObject());
        pageObject.insert(QStringLiteral("items"), root.value(QStringLiteral("items")).toArray());
        pageObject.insert(QStringLiteral("connectors"),
                          root.value(QStringLiteral("connectors")).toArray());
        pageArray.append(pageObject);
    } else {
        pageArray = root.value(QStringLiteral("pages")).toArray();
    }

    if (pageArray.isEmpty()) {
        if (error)
            *error = QStringLiteral("文档不包含任何页面");
        return false;
    }

    // 先解析到临时文档，全部成功后再替换，避免失败时破坏当前文档
    Document temp;
    temp.clearAll();

    for (int i = 0; i < pageArray.size(); ++i) {
        auto *page = new Page();
        if (!pageFromJson(pageArray.at(i).toObject(), page, error)) {
            delete page;
            return false;
        }
        temp.insertPage(page, temp.pageCount());
    }

    if (temp.pageCount() == 0) {
        if (error)
            *error = QStringLiteral("文档不包含任何页面");
        return false;
    }

    const int active = root.value(QStringLiteral("activePage")).toInt(0);
    temp.setCurrentIndex(active);
    document->replaceWith(temp);
    return true;
}

bool save(const Document &document, const QString &path, QString *error)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }

    const QJsonDocument json(toJson(document));
    if (file.write(json.toJson(QJsonDocument::Indented)) < 0) {
        if (error)
            *error = file.errorString();
        return false;
    }

    if (!file.commit()) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}

bool load(const QString &path, Document *document, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument json = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (error)
            *error = QStringLiteral("文件格式错误：%1").arg(parseError.errorString());
        return false;
    }
    if (!json.isObject()) {
        if (error)
            *error = QStringLiteral("文件内容不是有效文档");
        return false;
    }

    return fromJson(json.object(), document, error);
}

} // namespace DocumentIO
