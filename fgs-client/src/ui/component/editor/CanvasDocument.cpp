#include "CanvasCommon.h"

void Canvas::notifyCounts()
{
    emit itemCountChanged(page().items.size());
    emit textCountChanged(textCharCount());
    emit selectionChanged(selectionCount());
    emit inspectorChanged();
    viewport()->update();
}

void Canvas::notifyInspector()
{
    emit inspectorChanged();
    viewport()->update();
}

void Canvas::refreshCounts()
{
    notifyCounts();
}

void Canvas::setModified(bool modified)
{
    if (m_modified == modified)
        return;
    m_modified = modified;
    emit modifiedChanged(modified);
}

void Canvas::setFilePath(const QString &path)
{
    if (m_filePath == path)
        return;
    m_filePath = path;
    emit filePathChanged(m_filePath);
}

void Canvas::clearFilePath()
{
    if (m_filePath.isEmpty())
        return;
    m_filePath.clear();
    emit filePathChanged(m_filePath);
}

bool Canvas::saveToFile(const QString &path, QString *error)
{
    if (!DocumentIO::save(m_doc, path, error))
        return false;

    const bool pathChanged = m_filePath != path;
    m_filePath = path;
    if (pathChanged)
        emit filePathChanged(path);
    setModified(false);
    emit notification(QStringLiteral("已保存到 %1").arg(QFileInfo(path).fileName()));
    return true;
}

bool Canvas::loadFromFile(const QString &path, QString *error)
{
    Document loaded;
    if (!DocumentIO::load(path, &loaded, error))
        return false;

    clearHover();
    m_doc.replaceWith(loaded);
    m_selection.clear();
    m_selectedConnector = nullptr;

    m_suppressModified = true;
    m_stack.clear();
    m_suppressModified = false;
    m_pageViews.clear();

    const bool pathChanged = m_filePath != path;
    m_filePath = path;
    if (pathChanged)
        emit filePathChanged(path);

    setModified(false);
    updateScrollBars();
    fitToWindow();
    emit pagesChanged();
    emit currentPageChanged(m_doc.currentIndex());
    notifyCounts();
    emit notification(QStringLiteral("已打开 %1").arg(QFileInfo(path).fileName()));
    return true;
}

bool Canvas::loadFromSvg(const QString &path, QString *error)
{
    Page parsed;
    if (!SvgImporter::load(path, &parsed, error))
        return false;

    // 把导入结果包装成单页文档
    auto *imported = new Page();
    imported->replaceWith(parsed);

    Document temp;
    temp.clearAll();
    temp.insertPage(imported, 0);
    clearHover();
    m_doc.replaceWith(temp);

    m_selection.clear();
    m_selectedConnector = nullptr;

    m_suppressModified = true;
    m_stack.clear();
    m_suppressModified = false;
    m_pageViews.clear();

    // SVG 是导入源，不当作当前文件：另存为 .fg 才不会覆盖原 SVG
    const bool hadPath = !m_filePath.isEmpty();
    m_filePath.clear();
    if (hadPath)
        emit filePathChanged(m_filePath);

    updateScrollBars();
    fitToWindow();
    emit pagesChanged();
    emit currentPageChanged(m_doc.currentIndex());
    notifyCounts();
    setModified(true);
    emit notification(QStringLiteral("已导入 %1").arg(QFileInfo(path).fileName()));
    return true;
}

bool Canvas::loadPageJson(const QJsonObject &pageObject, QString *error)
{
    Page parsed;
    if (!DocumentIO::pageFromJson(pageObject, &parsed, error))
        return false;
    auto *imported = new Page();
    imported->replaceWith(parsed);

    Document temp;
    temp.clearAll();
    temp.insertPage(imported, 0);
    clearHover();
    m_doc.replaceWith(temp);

    m_selection.clear();
    m_selectedConnector = nullptr;
    m_suppressModified = true;
    m_stack.clear();
    m_suppressModified = false;
    m_pageViews.clear();

    updateScrollBars();
    fitToWindow();
    emit pagesChanged();
    emit currentPageChanged(m_doc.currentIndex());
    notifyCounts();
    setModified(true);
    return true;
}

void Canvas::newDocument()
{
    Document blank;
    clearHover();
    m_doc.replaceWith(blank);
    m_selection.clear();
    m_selectedConnector = nullptr;

    m_suppressModified = true;
    m_stack.clear();
    m_suppressModified = false;
    m_pageViews.clear();

    const bool hadPath = !m_filePath.isEmpty();
    m_filePath.clear();
    if (hadPath)
        emit filePathChanged(m_filePath);

    setModified(false);
    updateScrollBars();
    fitToWindow();
    emit pagesChanged();
    emit currentPageChanged(m_doc.currentIndex());
    notifyCounts();
    emit notification(QStringLiteral("新建文档"));
}


ShapeItem *Canvas::addShape(shapes::Kind kind, const QRectF &rect, bool select)
{
    auto *item = new ShapeItem(kind, rect);
    applyTextDefaults(item);
    page().add(item);
    if (select)
        selectOnly(item);
    else
        viewport()->update();
    emit itemCountChanged(page().items.size());
    return item;
}

Connector *Canvas::addConnectorBetween(ShapeItem *from, int fromAnchor,
                                       ShapeItem *to, int toAnchor, bool select)
{
    if (!from || !to)
        return nullptr;

    auto *connector = new Connector();
    connector->from.itemId = from->id;
    connector->from.anchor = fromAnchor;
    connector->to.itemId = to->id;
    connector->to.anchor = toAnchor;
    connector->style.stroke = QColor(0x4E, 0x59, 0x69);
    connector->style.lineWidth = m_connWidth;
    connector->style.lineStyle = m_connLineStyle;
    connector->startArrow = m_connStartArrow;
    connector->endArrow = m_connEndArrow;
    page().addConnector(connector);
    if (select)
        selectConnector(connector);
    else
        viewport()->update();
    return connector;
}

int Canvas::textCharCount() const
{
    int count = 0;
    for (const ShapeItem *item : page().items)
        count += item->text.size();
    return count;
}
