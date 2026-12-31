#pragma once

#include "command/CommandStack.h"
#include "command/Commands.h"
#include "core/AiActions.h"
#include "core/Document.h"
#include "core/Flowchart.h"
#include "core/Page.h"

#include <QAbstractScrollArea>
#include <QElapsedTimer>
#include <QFont>
#include <QHash>
#include <QJsonObject>
#include <QPointF>
#include <QRectF>
#include <QSet>
#include <QVector>

#include <functional>

class QKeyEvent;
class QMouseEvent;
class QPaintEvent;
class QPainter;
class QResizeEvent;
class QTextEdit;
class QTimer;
class QWheelEvent;

// 绘图区：页面画布、网格、图元与连接线、选择与变换、就地文本编辑。
class Canvas : public QAbstractScrollArea
{
    Q_OBJECT

public:
    explicit Canvas(QWidget *parent = nullptr);
    ~Canvas() override;

    // 页面设置
    void setPageSize(const QSizeF &size);
    // 新建空白文档时应用初始页面尺寸：不产生撤销历史、不标记未保存
    void resetPageSize(const QSizeF &size);
    QSizeF pageSize() const { return page().size; }

    void setPageBackground(const QColor &color);
    QColor pageBackground() const { return page().background; }

    void setGridSize(double worldUnits);
    double gridSize() const { return page().gridSize; }

    void setGridVisible(bool visible);
    bool isGridVisible() const { return page().gridVisible; }

    // 流程图循环动画（仅影响画布绘制，不修改文档数据、不进入撤销栈、不影响导出）
    void setFlowAnimationEnabled(bool enabled);
    bool isFlowAnimationEnabled() const { return m_flowAnimEnabled; }

    void setSnapToGrid(bool on);
    bool snapToGrid() const { return page().snapToGrid; }

    double zoom() const { return m_zoom; }
    int itemCount() const { return page().items.size(); }
    int connectorCount() const { return page().connectors.size(); }
    int selectionCount() const { return m_selection.size() + (m_selectedConnector ? 1 : 0); }
    bool hasSelection() const { return selectionCount() > 0; }
    int textCharCount() const;

    // 文件
    bool saveToFile(const QString &path, QString *error = nullptr);
    bool loadFromFile(const QString &path, QString *error = nullptr);
    bool loadFromSvg(const QString &path, QString *error = nullptr);
    Page &page() { return *m_doc.currentPage(); }
    const Page &page() const { return *m_doc.currentPage(); }
    void newDocument();
    bool loadPageJson(const QJsonObject &pageObject, QString *error = nullptr);
    QString filePath() const { return m_filePath; }
    void setFilePath(const QString &path);
    void clearFilePath();

    // 多页面
    int pageCount() const { return m_doc.pageCount(); }
    int currentPage() const { return m_doc.currentIndex(); }
    QStringList pageNames() const { return m_doc.pageNames(); }
    QString pageName(int index) const { return m_doc.pageName(index); }
    const Document &document() const { return m_doc; }
    bool isModified() const { return m_modified; }
    void setModified(bool modified);
    bool canUndo() const { return m_stack.canUndo(); }
    bool canRedo() const { return m_stack.canRedo(); }
    bool isEditingText() const { return m_editingItem != nullptr; }

    // 供交互之外的入口（粘贴、模板、测试）添加图元
    ShapeItem *addShape(shapes::Kind kind, const QRectF &rect, bool select = true);
    Connector *addConnectorBetween(ShapeItem *from, int fromAnchor,
                                   ShapeItem *to, int toAnchor, bool select = true);
    // 将 AI 解析出的流程图规范自动排版并作为一个可撤销命令插入当前页
    bool insertFlowchart(const flowchart::Spec &spec, QString *error = nullptr,
                         bool animate = true);
    // 画布 AI 助手：序列化当前画布内容供模型理解上下文
    QString aiCanvasContextJson() const;
    // 执行模型返回的画布操作计划（自由绘制/修改图形与连线），合并为一次撤销并播放绘制动画
    bool applyAiActions(const aiactions::Plan &plan, QString *error = nullptr,
                        bool animate = true);
    // 评估计划对当前画布的破坏性（清空/删除已有图元），供执行前二次确认
    aiactions::Destruction assessAiDestruction(const aiactions::Plan &plan) const;
    void selectItem(ShapeItem *item);
    void selectFirstConnector();
    void refreshCounts();

    QPointF worldToView(const QPointF &world) const;
    ShapeItem *hitTestAt(const QPointF &worldPoint) const
    {
        return page().hitTest(worldPoint, 3.0 / m_zoom);
    }
    Connector *selectedConnector() const { return m_selectedConnector; }
    QVector<ShapeItem *> selectedShapes() const;
    ShapeItem *singleSelectedShape() const;

    // 属性面板使用的编辑接口（全部走撤销命令）
    void setSelectedGeometry(const QRectF &rect);
    void setSelectedRotation(double degrees);
    void setSelectedFill(const QColor &color);
    void setSelectedStroke(const QColor &color);
    void setSelectedShapeLineWidth(double width);
    void setSelectedShapeLineStyle(Qt::PenStyle style);
    void setSelectedFilled(bool filled);
    void setSelectedRadius(double radius);
    void setSelectedShadow(bool on);
    void setSelectedLocked(bool locked);
    void setSelectedHidden(bool hidden);
    void groupSelection();
    void ungroupSelection();
    void showAllHidden();
    void setSelectedTextContent(const QString &text);

    // 连接线属性（作用于选中连接线）
    void setConnectorStroke(const QColor &color);
    void setConnectorRoute(int route);
    void setConnectorLabel(const QString &label);
    void setConnectorLabelBg(const QColor &color);

    // 页面设置（可撤销）
    void setPageSetup(const QSizeF &size, const QColor &background, double gridSize,
                      bool gridVisible, bool snapToGrid);
    Connector *connectorAt(const QPointF &worldPoint) const
    {
        return page().hitTestConnector(worldPoint, 6.0 / m_zoom);
    }

public slots:
    void setZoom(double zoom, const QPointF &anchorView);
    void zoomIn();
    void zoomOut();
    void zoomReset();
    void fitToWindow();

    // 从左侧图形库选择图形后进入绘制模式
    void beginShapeTool(shapes::Kind kind);
    void beginConnectorTool();
    void cancelTool();

    // 文本编辑
    void editSelectedText();
    void commitTextEditing();
    void cancelTextEditing();

    // 文本样式（作用于选中图形，同时作为新建图形的默认值）
    void setSelectedTextFamily(const QString &family);
    void setSelectedTextSize(int pixelSize);
    void setSelectedTextBold(bool on);
    void setSelectedTextItalic(bool on);
    void setSelectedTextUnderline(bool on);
    void setSelectedTextColor(const QColor &color);
    void setSelectedTextAlign(Qt::Alignment align);

    // 连接线样式（作用于选中连接线，同时作为新建连接线的默认值）
    void setConnectorLineWidth(double width);
    void setConnectorLineStyle(Qt::PenStyle style);
    void setConnectorArrows(int startStyle, int endStyle);

    void deleteSelection();
    void copySelection();
    void cutSelection();
    void pasteClipboard();
    void duplicateSelection();
    void selectAll();
    void selectConnector(Connector *connector);

    void undo();
    void redo();

    void setCurrentPage(int index);
    void addPage();
    void duplicateCurrentPage();
    void removePage(int index);
    void renamePage(int index, const QString &name);
    void movePage(int from, int to);

    // 排列
    void alignSelection(Qt::Alignment edge);
    void distributeSelection(bool horizontal);
    void equalizeSelection(bool width);
    // 一键美化：0 简约 / 1 商务 / 2 手绘
    void applyTheme(int theme);

    void raiseSelection();
    void lowerSelection();
    void bringSelectionToFront();
    void sendSelectionToBack();

signals:
    void zoomChanged(double zoom);
    void selectionChanged(int count);
    void itemCountChanged(int count);
    void textCountChanged(int count);
    void undoAvailable(bool available);
    void redoAvailable(bool available);
    void notification(const QString &message);
    void modifiedChanged(bool modified);
    void filePathChanged(const QString &path);
    void pagesChanged();
    void currentPageChanged(int index);
    void inspectorChanged();

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void leaveEvent(QEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    enum class Tool { Select, DrawShape, DrawConnector };
    enum class Mode { Idle, Moving, Resizing, Rotating, RubberBand, Drawing,
                      DrawingConnector, AdjustBend, DragGuideH, DragGuideV };

    struct ViewTransform viewTransform() const;
    void updateScrollBars();
    void centerPage();
    void panBy(const QPointF &viewDelta);
    QRectF pageRectInView() const;
    void drawGrid(QPainter &painter, const QRectF &pageRect);
    void paintItems(QPainter &painter);
    void paintSelection(QPainter &painter);
    void paintConnectorSelection(QPainter &painter);
    void paintRubberBand(QPainter &painter);
    void paintDrawPreview(QPainter &painter);
    void paintConnectorDraft(QPainter &painter);
    void paintAiConnectorProgress(QPainter &painter, Connector *connector, qreal progress);
    void paintConnectorFlow(QPainter &painter, const Connector *connector, qreal phase, int index);
    void startAiReveal(const QVector<ShapeItem *> &shapes, const QVector<Connector *> &connectors);
    void clearAiReveal();
    void paintHoverAnchors(QPainter &painter);
    void paintGuides(QPainter &painter);

    // 悬停锚点与直接拉线（UX-01 / UX-03）
    int anchorAtView(const ShapeItem *item, const QPointF &viewPoint) const;
    void updateHoverAt(const QPointF &viewPoint, const QPointF &world);
    void clearHover();
    bool findConnectorTarget(const QPointF &world, ShapeItem **item, int *anchor) const;
    void startConnectorFromAnchor(ShapeItem *item, int anchor, const QPointF &world);

    QVector<QPointF> handlePointsWorld(const ShapeItem *item) const;
    QVector<QPointF> plusButtonViewPoints(const ShapeItem *item) const;
    void quickAddAdjacent(ShapeItem *item, int anchor);
    QPointF rotateHandleWorld(const ShapeItem *item) const;
    int hitHandle(const QPointF &viewPoint) const;
    ShapeItem *singleSelection() const;
    int nearestAnchor(const ShapeItem *item, const QPointF &worldPoint) const;

    void selectOnly(ShapeItem *item);
    void toggleSelected(ShapeItem *item);
    void setSelection(const QSet<ShapeItem *> &selection);
    void notifyCounts();
    void nudgeSelection(const QPointF &delta);
    void updateHoverCursor(const QPointF &viewPoint);
    void finishConnector(const QPointF &worldPoint);

    QVector<ItemGeometry> captureGeometryOf(const QVector<ShapeItem *> &items) const;
    void beginTransformCapture();
    void pushTransformCommand(bool mergeable = false);
    void pruneSelection();
    void applyToSelectedShapes(const std::function<void(ShapeStyle &)> &mutate);
    void applyToSelectedConnector(const std::function<void(SetConnectorStyleCommand::Look &)> &mutate);
    void notifyInspector();
    QSet<ShapeItem *> withGroups(const QSet<ShapeItem *> &selection) const;

    void beginTextEditing(ShapeItem *item);
    void applyTextDefaults(ShapeItem *item);
    QRectF textEditorGeometry(const ShapeItem *item) const;
    void updateTextEditorStyle();

    CommandStack m_stack;
    QVector<ShapeItem *> m_transformItems;
    QVector<ItemGeometry> m_transformBefore;

    Document m_doc;
    QSet<ShapeItem *> m_selection;
    Connector *m_selectedConnector = nullptr;
    QVector<ShapeItem *> m_clipboard;
    QVector<QString> m_clipboardSourceIds;
    QVector<Connector *> m_clipboardConnectors;

    Tool m_tool = Tool::Select;
    shapes::Kind m_drawKind = shapes::Kind::Rect;
    Mode m_mode = Mode::Idle;

    double m_zoom = 1.0;
    QPointF m_viewOffset;
    QPointF m_scrollOrigin;
    QSize m_lastViewportSize;
    bool m_viewInitialized = false;
    bool m_updatingScrollBars = false;
    bool m_spaceDown = false;
    bool m_panning = false;
    bool m_rightPressed = false;
    bool m_rightDragged = false;
    bool m_suppressContextMenu = false;
    QPointF m_rightPressPos;
    QPointF m_panLastPos;

    QPointF m_pressWorld;
    QHash<ShapeItem *, QRectF> m_startRects;
    QRectF m_primaryStartRect;
    QPointF m_startCenter;
    double m_startRotation = 0.0;
    double m_pressAngle = 0.0;
    int m_activeHandle = -1;

    QPointF m_rubberStart;
    QRectF m_rubberRect;

    QPointF m_drawStart;
    QRectF m_drawPreview;

    // 悬停图形与其最近锚点
    ShapeItem *m_hoverItem = nullptr;
    int m_hoverAnchor = -1;

    // 连接线折线中段拖动
    double m_bendStartOffset = 0.0;
    SetConnectorStyleCommand::Look m_bendLookBefore;

    // 连接线草稿
    bool m_connDraft = false;
    ShapeItem *m_connFromItem = nullptr;
    int m_connFromAnchor = -1;
    QPointF m_connFromFree;
    ShapeItem *m_connHoverItem = nullptr;
    int m_connHoverAnchor = -1;
    QPointF m_connCurrent;

    // 连接线默认样式
    double m_connWidth = 2.0;
    Qt::PenStyle m_connLineStyle = Qt::SolidLine;
    int m_connStartArrow = 0;
    int m_connEndArrow = 1;

    // 从标尺拖出的参考线预览
    bool m_draftGuideValid = false;
    bool m_draftGuideHorizontal = true;
    double m_draftGuidePos = 0.0;

    // 智能辅助线（世界坐标）
    double m_guideX = 0.0;
    double m_guideY = 0.0;
    bool m_guideXValid = false;
    bool m_guideYValid = false;

    // 文本编辑浮层
    QTextEdit *m_textEditor = nullptr;
    ShapeItem *m_editingItem = nullptr;
    QString m_editOriginalText;
    struct PageViewState
    {
        double zoom = 1.0;
        QPointF viewOffset;
        bool valid = false;
    };
    QHash<int, PageViewState> m_pageViews;

    QString m_filePath;
    bool m_modified = false;
    bool m_suppressModified = false;

    struct AiReveal
    {
        qint64 startMs = 0;
        qint64 duration = 420;
    };
    QTimer *m_aiRevealTimer = nullptr;
    QElapsedTimer m_aiRevealClock;
    QHash<ShapeItem *, AiReveal> m_aiShapeReveal;
    QHash<Connector *, AiReveal> m_aiConnectorReveal;
    qint64 m_aiRevealEndMs = 0;

    bool m_flowAnimEnabled = false;
    QTimer *m_flowAnimTimer = nullptr;
    QElapsedTimer m_flowAnimClock;

    // 文本默认样式
    QFont m_textFont;
    int m_textSize = 13;
    QColor m_textColor{0x1F, 0x23, 0x29};
    Qt::Alignment m_textAlign = Qt::AlignCenter;
};
