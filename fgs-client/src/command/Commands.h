#pragma once

#include "Command.h"
#include "core/Connector.h"
#include "core/Document.h"
#include "core/Page.h"
#include "core/ShapeItem.h"

#include <QRectF>
#include <QVector>

// 图元几何快照（移动/缩放/旋转共用）
struct ItemGeometry
{
    QRectF rect;
    double rotation = 0.0;
};

ItemGeometry captureGeometry(const ShapeItem *item);
void applyGeometry(ShapeItem *item, const ItemGeometry &geometry);
bool sameGeometry(const ItemGeometry &a, const ItemGeometry &b);

// 组合命令：把多个子命令合并为一次撤销/重做（AI 画布操作等场景）
class CompositeCommand : public Command
{
public:
    CompositeCommand(const QVector<Command *> &commands, bool alreadyApplied = false,
                     const QString &text = QStringLiteral("AI 画布操作"));
    ~CompositeCommand() override;

    void redo() override;
    void undo() override;
    QString text() const override { return m_text; }

private:
    QVector<Command *> m_commands;
    bool m_skipFirstRedo = false;
    QString m_text;
};

// 添加图元 / 连接线
class AddItemsCommand : public Command
{
public:
    AddItemsCommand(Page *page, const QVector<ShapeItem *> &shapes,
                    const QVector<Connector *> &connectors);
    ~AddItemsCommand() override;

    void redo() override;
    void undo() override;
    QString text() const override { return QStringLiteral("添加"); }

private:
    Page *m_page;
    QVector<ShapeItem *> m_shapes;
    QVector<Connector *> m_connectors;
    bool m_owned = true;
};

// 删除图元 / 连接线（保留对象，支持撤销恢复）
class RemoveItemsCommand : public Command
{
public:
    RemoveItemsCommand(Page *page, const QVector<ShapeItem *> &shapes,
                       const QVector<Connector *> &connectors);
    ~RemoveItemsCommand() override;

    void redo() override;
    void undo() override;
    QString text() const override { return QStringLiteral("删除"); }

private:
    struct ShapeEntry
    {
        int index = 0;
        ShapeItem *item = nullptr;
    };
    struct ConnectorEntry
    {
        int index = 0;
        Connector *connector = nullptr;
    };

    Page *m_page;
    QVector<ShapeEntry> m_shapes;
    QVector<ConnectorEntry> m_connectors;
    bool m_owned = false;
};

// 移动 / 缩放 / 旋转（可按连续同类操作合并，例如按住方向键微调）
class TransformCommand : public Command
{
public:
    TransformCommand(Page *page, const QVector<ShapeItem *> &items,
                     const QVector<ItemGeometry> &before,
                     const QVector<ItemGeometry> &after,
                     bool mergeable = false);

    void redo() override;
    void undo() override;
    bool mergeWith(Command *next) override;
    QString text() const override { return QStringLiteral("变换"); }

private:
    void apply(const QVector<ItemGeometry> &geometries);

    Page *m_page;
    QVector<ShapeItem *> m_items;
    QVector<ItemGeometry> m_before;
    QVector<ItemGeometry> m_after;
    bool m_mergeable = false;
};

// 修改文字
class SetTextCommand : public Command
{
public:
    SetTextCommand(ShapeItem *item, const QString &before, const QString &after);

    void redo() override;
    void undo() override;
    QString text() const override { return QStringLiteral("修改文字"); }

private:
    ShapeItem *m_item;
    QString m_before;
    QString m_after;
};

// 修改图形样式（填充/描边/文字等）
class SetShapeStyleCommand : public Command
{
public:
    SetShapeStyleCommand(const QVector<ShapeItem *> &items,
                         const QVector<ShapeStyle> &before,
                         const QVector<ShapeStyle> &after);

    void redo() override;
    void undo() override;
    QString text() const override { return QStringLiteral("修改样式"); }

private:
    void apply(const QVector<ShapeStyle> &styles);

    QVector<ShapeItem *> m_items;
    QVector<ShapeStyle> m_before;
    QVector<ShapeStyle> m_after;
};

// 修改连接线样式（线宽/线型/箭头/颜色/路径形态/标签）
class SetConnectorStyleCommand : public Command
{
public:
    struct Look
    {
        ShapeStyle style;
        int startArrow = 0;
        int endArrow = 0;
        int route = 0;
        double bendOffset = 0.0;
        QString label;
        QColor labelBg;
    };

    SetConnectorStyleCommand(Connector *connector, const Look &before, const Look &after);

    void redo() override;
    void undo() override;
    QString text() const override { return QStringLiteral("修改连接线"); }

    static Look capture(const Connector *connector);

private:
    void apply(const Look &look);

    Connector *m_connector;
    Look m_before;
    Look m_after;
};

// 页面设置快照（尺寸 / 背景 / 网格 / 吸附）
struct PageSetupSnapshot
{
    QSizeF size;
    QColor background;
    double gridSize = 20.0;
    bool gridVisible = true;
    bool snapToGrid = true;
    double snapThreshold = 5.0;
};

PageSetupSnapshot capturePageSetup(const Page *page);
void applyPageSetup(Page *page, const PageSetupSnapshot &setup);

// 修改页面设置（支持撤销/重做）
class PageSetupCommand : public Command
{
public:
    PageSetupCommand(Document *document, int pageIndex, const PageSetupSnapshot &before,
                     const PageSetupSnapshot &after);

    void redo() override;
    void undo() override;
    QString text() const override { return QStringLiteral("修改页面设置"); }

private:
    Document *m_document;
    int m_pageIndex;
    PageSetupSnapshot m_before;
    PageSetupSnapshot m_after;
};

// 重命名页面（支持撤销/重做）
class RenamePageCommand : public Command
{
public:
    RenamePageCommand(Document *document, int pageIndex, const QString &before,
                      const QString &after);

    void redo() override;
    void undo() override;
    QString text() const override { return QStringLiteral("重命名页面"); }

private:
    Document *m_document;
    int m_pageIndex;
    QString m_before;
    QString m_after;
};

// 调整页面顺序（支持撤销/重做）
class MovePageCommand : public Command
{
public:
    MovePageCommand(Document *document, int from, int to);

    void redo() override;
    void undo() override;
    QString text() const override { return QStringLiteral("调整页面顺序"); }

private:
    Document *m_document;
    int m_from;
    int m_to;
};

// 修改图元标记（锁定/隐藏/组合）
class ItemFlagsCommand : public Command
{
public:
    struct Flags
    {
        bool locked = false;
        bool hidden = false;
        QString groupId;
    };

    ItemFlagsCommand(const QVector<ShapeItem *> &items, const QVector<Flags> &before,
                     const QVector<Flags> &after, const QString &label);

    void redo() override;
    void undo() override;
    QString text() const override { return m_text; }

private:
    void apply(const QVector<Flags> &flags);

    QVector<ShapeItem *> m_items;
    QVector<Flags> m_before;
    QVector<Flags> m_after;
    QString m_text;
};

// 修改连接线端点 / 连接线整体（用于在属性面板中调整标签背景等）
ShapeStyle captureConnectorStyle(const Connector *connector);

// 新建页面
class AddPageCommand : public Command
{
public:
    AddPageCommand(Document *document, Page *page, int index = -1);
    ~AddPageCommand() override;

    void redo() override;
    void undo() override;
    QString text() const override { return QStringLiteral("新建页面"); }

private:
    Document *m_document;
    Page *m_page;
    int m_index = -1;
    bool m_owned = true;
};

// 删除页面
class RemovePageCommand : public Command
{
public:
    RemovePageCommand(Document *document, int index);
    ~RemovePageCommand() override;

    void redo() override;
    void undo() override;
    QString text() const override { return QStringLiteral("删除页面"); }

private:
    Document *m_document;
    int m_index = 0;
    int m_previousCurrent = 0;
    Page *m_page = nullptr;
    bool m_owned = false;
};

// 层级调整
class OrderCommand : public Command
{
public:
    OrderCommand(Page *page, const QVector<ShapeItem *> &before,
                 const QVector<ShapeItem *> &after);

    void redo() override;
    void undo() override;
    QString text() const override { return QStringLiteral("调整层级"); }

private:
    Page *m_page;
    QVector<ShapeItem *> m_before;
    QVector<ShapeItem *> m_after;
};
