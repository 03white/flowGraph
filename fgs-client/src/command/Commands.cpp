#include "Commands.h"

#include <QtGlobal>

#include <algorithm>
#include <cmath>

namespace {
constexpr double kEpsilon = 0.01;
}

ItemGeometry captureGeometry(const ShapeItem *item)
{
    ItemGeometry geometry;
    geometry.rect = item->rect;
    geometry.rotation = item->rotation;
    return geometry;
}

void applyGeometry(ShapeItem *item, const ItemGeometry &geometry)
{
    item->rect = geometry.rect;
    item->rotation = geometry.rotation;
}

bool sameGeometry(const ItemGeometry &a, const ItemGeometry &b)
{
    return std::abs(a.rect.x() - b.rect.x()) < kEpsilon
           && std::abs(a.rect.y() - b.rect.y()) < kEpsilon
           && std::abs(a.rect.width() - b.rect.width()) < kEpsilon
           && std::abs(a.rect.height() - b.rect.height()) < kEpsilon
           && std::abs(a.rotation - b.rotation) < kEpsilon;
}

// ---------------------------------------------------------------- Composite

CompositeCommand::CompositeCommand(const QVector<Command *> &commands, bool alreadyApplied,
                                   const QString &text)
    : m_commands(commands)
    , m_skipFirstRedo(alreadyApplied)
    , m_text(text)
{
}

CompositeCommand::~CompositeCommand()
{
    qDeleteAll(m_commands);
    m_commands.clear();
}

void CompositeCommand::redo()
{
    if (m_skipFirstRedo) {
        m_skipFirstRedo = false;
        return;
    }
    for (Command *command : m_commands) {
        if (command)
            command->redo();
    }
}

void CompositeCommand::undo()
{
    for (int i = m_commands.size() - 1; i >= 0; --i) {
        if (m_commands.at(i))
            m_commands.at(i)->undo();
    }
}

// ---------------------------------------------------------------- AddItems

AddItemsCommand::AddItemsCommand(Page *page, const QVector<ShapeItem *> &shapes,
                                 const QVector<Connector *> &connectors)
    : m_page(page)
    , m_shapes(shapes)
    , m_connectors(connectors)
{
}

AddItemsCommand::~AddItemsCommand()
{
    if (m_owned) {
        qDeleteAll(m_shapes);
        qDeleteAll(m_connectors);
    }
}

void AddItemsCommand::redo()
{
    for (Connector *connector : m_connectors)
        m_page->addConnector(connector);
    for (ShapeItem *item : m_shapes)
        m_page->add(item);
    m_owned = false;
}

void AddItemsCommand::undo()
{
    for (int i = m_shapes.size() - 1; i >= 0; --i)
        m_page->takeItem(m_shapes.at(i));
    for (int i = m_connectors.size() - 1; i >= 0; --i)
        m_page->takeConnector(m_connectors.at(i));
    m_owned = true;
}

// ---------------------------------------------------------------- RemoveItems

RemoveItemsCommand::RemoveItemsCommand(Page *page, const QVector<ShapeItem *> &shapes,
                                       const QVector<Connector *> &connectors)
    : m_page(page)
{
    for (ShapeItem *item : shapes)
        m_shapes.append({m_page->indexOf(item), item});
    for (Connector *connector : connectors) {
        const int index = m_page->connectorIndexOf(connector);
        if (index >= 0)
            m_connectors.append({index, connector});
    }

    std::sort(m_shapes.begin(), m_shapes.end(),
              [](const ShapeEntry &a, const ShapeEntry &b) { return a.index < b.index; });
    std::sort(m_connectors.begin(), m_connectors.end(),
              [](const ConnectorEntry &a, const ConnectorEntry &b) { return a.index < b.index; });
}

RemoveItemsCommand::~RemoveItemsCommand()
{
    if (m_owned) {
        for (const ShapeEntry &entry : m_shapes)
            delete entry.item;
        for (const ConnectorEntry &entry : m_connectors)
            delete entry.connector;
    }
}

void RemoveItemsCommand::redo()
{
    for (const ConnectorEntry &entry : m_connectors)
        m_page->takeConnector(entry.connector);
    for (const ShapeEntry &entry : m_shapes)
        m_page->takeItem(entry.item);
    m_owned = true;
}

void RemoveItemsCommand::undo()
{
    for (const ShapeEntry &entry : m_shapes)
        m_page->insertItemAt(entry.index, entry.item);
    for (const ConnectorEntry &entry : m_connectors)
        m_page->insertConnectorAt(entry.index, entry.connector);
    m_owned = false;
}

// ---------------------------------------------------------------- Transform

TransformCommand::TransformCommand(Page *page, const QVector<ShapeItem *> &items,
                                   const QVector<ItemGeometry> &before,
                                   const QVector<ItemGeometry> &after,
                                   bool mergeable)
    : m_page(page)
    , m_items(items)
    , m_before(before)
    , m_after(after)
    , m_mergeable(mergeable)
{
    Q_UNUSED(m_page)
}

void TransformCommand::apply(const QVector<ItemGeometry> &geometries)
{
    const int count = std::min(m_items.size(), geometries.size());
    for (int i = 0; i < count; ++i)
        applyGeometry(m_items.at(i), geometries.at(i));
}

void TransformCommand::redo()
{
    apply(m_after);
}

void TransformCommand::undo()
{
    apply(m_before);
}

bool TransformCommand::mergeWith(Command *next)
{
    if (!m_mergeable)
        return false;

    auto *other = dynamic_cast<TransformCommand *>(next);
    if (!other || !other->m_mergeable)
        return false;
    if (other->m_items != m_items)
        return false;
    if (other->m_before.size() != m_after.size())
        return false;

    for (int i = 0; i < m_after.size(); ++i) {
        if (!sameGeometry(other->m_before.at(i), m_after.at(i)))
            return false;
    }

    m_after = other->m_after;
    return true;
}

// ---------------------------------------------------------------- Text

SetTextCommand::SetTextCommand(ShapeItem *item, const QString &before, const QString &after)
    : m_item(item)
    , m_before(before)
    , m_after(after)
{
}

void SetTextCommand::redo()
{
    m_item->setText(m_after);
}

void SetTextCommand::undo()
{
    m_item->setText(m_before);
}

// ---------------------------------------------------------------- Shape style

SetShapeStyleCommand::SetShapeStyleCommand(const QVector<ShapeItem *> &items,
                                           const QVector<ShapeStyle> &before,
                                           const QVector<ShapeStyle> &after)
    : m_items(items)
    , m_before(before)
    , m_after(after)
{
}

void SetShapeStyleCommand::apply(const QVector<ShapeStyle> &styles)
{
    const int count = std::min(m_items.size(), styles.size());
    for (int i = 0; i < count; ++i)
        m_items.at(i)->style = styles.at(i);
}

void SetShapeStyleCommand::redo()
{
    apply(m_after);
}

void SetShapeStyleCommand::undo()
{
    apply(m_before);
}

// ---------------------------------------------------------------- Connector style

SetConnectorStyleCommand::SetConnectorStyleCommand(Connector *connector, const Look &before,
                                                   const Look &after)
    : m_connector(connector)
    , m_before(before)
    , m_after(after)
{
}

SetConnectorStyleCommand::Look SetConnectorStyleCommand::capture(const Connector *connector)
{
    Look look;
    look.style = connector->style;
    look.startArrow = connector->startArrow;
    look.endArrow = connector->endArrow;
    look.route = connector->route;
    look.bendOffset = connector->bendOffset;
    look.label = connector->label;
    look.labelBg = connector->labelBg;
    return look;
}

void SetConnectorStyleCommand::apply(const Look &look)
{
    m_connector->style = look.style;
    m_connector->startArrow = look.startArrow;
    m_connector->endArrow = look.endArrow;
    m_connector->route = look.route;
    m_connector->bendOffset = look.bendOffset;
    m_connector->label = look.label;
    m_connector->labelBg = look.labelBg;
}

void SetConnectorStyleCommand::redo()
{
    apply(m_after);
}

void SetConnectorStyleCommand::undo()
{
    apply(m_before);
}

// ---------------------------------------------------------------- Pages

AddPageCommand::AddPageCommand(Document *document, Page *page, int index)
    : m_document(document)
    , m_page(page)
    , m_index(index)
{
}

AddPageCommand::~AddPageCommand()
{
    if (m_owned)
        delete m_page;
}

void AddPageCommand::redo()
{
    if (m_index < 0 || m_index > m_document->pageCount())
        m_index = m_document->pageCount();
    m_document->insertPage(m_page, m_index);
    m_owned = false;
}

void AddPageCommand::undo()
{
    if (m_document->indexOf(m_page) == m_index)
        m_document->takePage(m_index);
    m_owned = true;
}

RemovePageCommand::RemovePageCommand(Document *document, int index)
    : m_document(document)
    , m_index(index)
    , m_previousCurrent(document->currentIndex())
{
}

RemovePageCommand::~RemovePageCommand()
{
    if (m_owned)
        delete m_page;
}

void RemovePageCommand::redo()
{
    m_page = m_document->takePage(m_index);
    m_owned = m_page != nullptr;
}

void RemovePageCommand::undo()
{
    if (!m_page)
        return;
    m_document->insertPage(m_page, m_index);
    m_document->setCurrentIndex(m_previousCurrent);
    m_owned = false;
}

// ---------------------------------------------------------------- Order

OrderCommand::OrderCommand(Page *page, const QVector<ShapeItem *> &before,
                           const QVector<ShapeItem *> &after)
    : m_page(page)
    , m_before(before)
    , m_after(after)
{
}

void OrderCommand::redo()
{
    m_page->setItemOrder(m_after);
}

void OrderCommand::undo()
{
    m_page->setItemOrder(m_before);
}

// ---------------------------------------------------------------- Page setup / rename / move

PageSetupSnapshot capturePageSetup(const Page *page)
{
    PageSetupSnapshot setup;
    setup.size = page->size;
    setup.background = page->background;
    setup.gridSize = page->gridSize;
    setup.gridVisible = page->gridVisible;
    setup.snapToGrid = page->snapToGrid;
    setup.snapThreshold = page->snapThreshold;
    return setup;
}

void applyPageSetup(Page *page, const PageSetupSnapshot &setup)
{
    page->size = setup.size;
    page->background = setup.background;
    page->gridSize = setup.gridSize;
    page->gridVisible = setup.gridVisible;
    page->snapToGrid = setup.snapToGrid;
    page->snapThreshold = setup.snapThreshold;
}

PageSetupCommand::PageSetupCommand(Document *document, int pageIndex,
                                   const PageSetupSnapshot &before,
                                   const PageSetupSnapshot &after)
    : m_document(document)
    , m_pageIndex(pageIndex)
    , m_before(before)
    , m_after(after)
{
}

void PageSetupCommand::redo()
{
    if (Page *page = m_document->page(m_pageIndex))
        applyPageSetup(page, m_after);
}

void PageSetupCommand::undo()
{
    if (Page *page = m_document->page(m_pageIndex))
        applyPageSetup(page, m_before);
}

RenamePageCommand::RenamePageCommand(Document *document, int pageIndex,
                                     const QString &before, const QString &after)
    : m_document(document)
    , m_pageIndex(pageIndex)
    , m_before(before)
    , m_after(after)
{
}

void RenamePageCommand::redo()
{
    m_document->renamePage(m_pageIndex, m_after);
}

void RenamePageCommand::undo()
{
    m_document->renamePage(m_pageIndex, m_before);
}

MovePageCommand::MovePageCommand(Document *document, int from, int to)
    : m_document(document)
    , m_from(from)
    , m_to(to)
{
}

void MovePageCommand::redo()
{
    m_document->movePage(m_from, m_to);
}

void MovePageCommand::undo()
{
    m_document->movePage(m_to, m_from);
}

// ---------------------------------------------------------------- Item flags

ItemFlagsCommand::ItemFlagsCommand(const QVector<ShapeItem *> &items,
                                   const QVector<Flags> &before,
                                   const QVector<Flags> &after, const QString &label)
    : m_items(items)
    , m_before(before)
    , m_after(after)
    , m_text(label)
{
}

void ItemFlagsCommand::apply(const QVector<Flags> &flags)
{
    const int count = std::min(m_items.size(), flags.size());
    for (int i = 0; i < count; ++i) {
        m_items.at(i)->locked = flags.at(i).locked;
        m_items.at(i)->hidden = flags.at(i).hidden;
        m_items.at(i)->groupId = flags.at(i).groupId;
    }
}

void ItemFlagsCommand::redo()
{
    apply(m_after);
}

void ItemFlagsCommand::undo()
{
    apply(m_before);
}

ShapeStyle captureConnectorStyle(const Connector *connector)
{
    return connector->style;
}
