#include "app/CliRunner.h"
#include "ui/view/MainWindow.h"
#include "ui/view/LoginPage.h"
#include "common/settings/AppSettings.h"
#include "ui/component/button/IconButton.h"
#include "ui/component/editor/Canvas.h"
#include "core/Page.h"
#include "core/Flowchart.h"
#include "io/ImageExporter.h"
#include "io/GifExporter.h"
#include "io/PdfExporter.h"
#include "io/SvgExporter.h"

#include <QApplication>
#include <QDir>
#include <QEvent>
#include <QEventLoop>
#include <QFile>
#include <QFileOpenEvent>
#include <QFont>
#include <QIcon>
#include <QImage>
#include <QImageReader>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QAbstractButton>
#include <QPalette>
#include <QPushButton>
#include <QStyleFactory>
#include <QTabBar>
#include <QTimer>
#include <QToolButton>

#include <cmath>


namespace cli {

// 统一两平台 UI 字体：Windows 避免中文回退到宋体等带硬 hinting 的字体，
// macOS 固定 PingFang SC；字号统一 13px，保证两平台观感一致。
void applyPlatformUiFont(QApplication &app)
{
#if defined(Q_OS_WIN)
    // Windows 使用 Fusion 基底替代陈旧的 windowsvistastyle，控件度量与滚动/弹层观感更干净现代
    if (QStyle *fusion = QStyleFactory::create(QStringLiteral("Fusion")))
        app.setStyle(fusion);
    QPalette pal = app.palette();
    pal.setColor(QPalette::Window, QColor(0xEE, 0xEE, 0xEE));
    pal.setColor(QPalette::WindowText, QColor(0x1F, 0x23, 0x29));
    pal.setColor(QPalette::Base, QColor(0xFF, 0xFF, 0xFF));
    pal.setColor(QPalette::AlternateBase, QColor(0xF5, 0xF6, 0xF8));
    pal.setColor(QPalette::Text, QColor(0x1F, 0x23, 0x29));
    pal.setColor(QPalette::Button, QColor(0xFF, 0xFF, 0xFF));
    pal.setColor(QPalette::ButtonText, QColor(0x1F, 0x23, 0x29));
    pal.setColor(QPalette::Highlight, QColor(0x36, 0x68, 0xD8));
    pal.setColor(QPalette::HighlightedText, QColor(0xFF, 0xFF, 0xFF));
    pal.setColor(QPalette::PlaceholderText, QColor(0x8F, 0x95, 0x9E));
    app.setPalette(pal);
#endif

    QFont font = app.font();
#if defined(Q_OS_WIN)
    font.setFamilies({QStringLiteral("Microsoft YaHei UI"),
                      QStringLiteral("Microsoft YaHei"),
                      QStringLiteral("Segoe UI")});
    // 关闭 Windows 硬网格 hinting，使用柔和灰度抗锯齿，减少小字号中文笔画粗细不均
    font.setHintingPreference(QFont::PreferNoHinting);
    font.setStyleStrategy(QFont::PreferAntialias);
#elif defined(Q_OS_MACOS)
    font.setFamilies({QStringLiteral("PingFang SC"),
                      QStringLiteral("Helvetica Neue")});
    font.setHintingPreference(QFont::PreferDefaultHinting);
#else
    font.setHintingPreference(QFont::PreferDefaultHinting);
#endif
    font.setPixelSize(13);
    app.setFont(font);
}


namespace {



bool g_ok = true;

// macOS 访达双击 / 拖到 Dock 打开 .fg 文件时由系统派发 QFileOpenEvent
class FileOpenHandler : public QObject
{
public:
    explicit FileOpenHandler(MainWindow *window)
        : QObject(window)
        , m_window(window)
    {
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::FileOpen) {
            auto *openEvent = static_cast<QFileOpenEvent *>(event);
            const QString path = openEvent->file();
            if (!path.isEmpty() && m_window)
                QTimer::singleShot(0, m_window, [this, path] { m_window->openFile(path); });
            return true;
        }
        return QObject::eventFilter(watched, event);
    }

private:
    MainWindow *m_window = nullptr;
};

void check(bool condition, const QString &what)
{
    qInfo().noquote() << (condition ? "PASS" : "FAIL") << what;
    if (!condition)
        g_ok = false;
}

void sendMouse(QWidget *widget, QEvent::Type type, const QPointF &pos,
               Qt::MouseButton button, Qt::MouseButtons buttons)
{
    QMouseEvent event(type, pos, widget->mapToGlobal(pos.toPoint()), button, buttons,
                      Qt::NoModifier);
    QApplication::sendEvent(widget, &event);
}

void drag(QWidget *widget, const QPointF &from, const QPointF &to)
{
    sendMouse(widget, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
    sendMouse(widget, QEvent::MouseMove, (from + to) / 2, Qt::LeftButton, Qt::LeftButton);
    sendMouse(widget, QEvent::MouseMove, to, Qt::LeftButton, Qt::LeftButton);
    sendMouse(widget, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
}

void sendDblClick(QWidget *widget, const QPointF &pos)
{
    QMouseEvent event(QEvent::MouseButtonDblClick, pos,
                      widget->mapToGlobal(pos.toPoint()), Qt::LeftButton,
                      Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(widget, &event);
}

void sendCharKey(QWidget *widget, int key, const QString &text)
{
    QKeyEvent event(QEvent::KeyPress, key, Qt::NoModifier, text);
    QApplication::sendEvent(widget, &event);
}

void sendKey(QWidget *widget, int key, Qt::KeyboardModifiers mods = Qt::NoModifier)
{
    QKeyEvent event(QEvent::KeyPress, key, mods);
    QApplication::sendEvent(widget, &event);
}

void runSelfTestImpl(MainWindow &window)
{
    Canvas *canvas = window.canvas();
    QWidget *viewport = canvas->viewport();

    // 1. 添加并选中
    ShapeItem *item = canvas->addShape(shapes::Kind::Rect, QRectF(100, 100, 200, 100), true);
    check(canvas->itemCount() == 1, QStringLiteral("添加图元后数量为 1"));
    check(canvas->selectionCount() == 1, QStringLiteral("新图元自动选中"));

    // 2. 命中测试
    check(item->hitTest(QPointF(200, 150), 3), QStringLiteral("内部点命中图元"));
    check(!item->hitTest(QPointF(320, 150), 3), QStringLiteral("外部点不命中图元"));

    // 3. 拖动移动
    drag(viewport, canvas->worldToView(QPointF(200, 150)), canvas->worldToView(QPointF(250, 180)));
    check(std::abs(item->rect.left() - 150) < 0.6 && std::abs(item->rect.top() - 130) < 0.6,
          QStringLiteral("拖动后位置 = (%1, %2)").arg(item->rect.left()).arg(item->rect.top()));

    // 4. 右侧控制点缩放
    const QPointF rightHandle = canvas->worldToView(QPointF(item->rect.right(), item->rect.center().y()));
    drag(viewport, rightHandle, canvas->worldToView(QPointF(430, item->rect.center().y())));
    check(std::abs(item->rect.width() - 280) < 3,
          QStringLiteral("缩放后宽度 = %1").arg(item->rect.width()));

    // 5. 旋转
    const QPointF center = item->rect.center();
    const QPointF rotateHandle = canvas->worldToView(QPointF(center.x(), item->rect.top() - 26.0 / canvas->zoom()));
    drag(viewport, rotateHandle, canvas->worldToView(QPointF(center.x() + 150, center.y())));
    check(item->rotation > 60 && item->rotation < 120,
          QStringLiteral("旋转后角度 = %1").arg(item->rotation));

    // 6. 键盘微调
    sendKey(canvas, Qt::Key_Right);
    check(std::abs(item->rect.left() - 151) < 0.6, QStringLiteral("方向键微调 1px"));

    // 7. 复制 / 粘贴
    sendKey(canvas, Qt::Key_C, Qt::ControlModifier);
    sendKey(canvas, Qt::Key_V, Qt::ControlModifier);
    check(canvas->itemCount() == 2, QStringLiteral("粘贴后数量 = %1").arg(canvas->itemCount()));

    // 8. 全选 / 删除
    sendKey(canvas, Qt::Key_A, Qt::ControlModifier);
    check(canvas->selectionCount() == 2, QStringLiteral("全选数量 = %1").arg(canvas->selectionCount()));
    sendKey(canvas, Qt::Key_Delete);
    check(canvas->itemCount() == 0, QStringLiteral("删除后数量 = %1").arg(canvas->itemCount()));

    // 9. 层级：重叠区域命中最上层，置顶/置底生效
    ShapeItem *a = canvas->addShape(shapes::Kind::Rect, QRectF(100, 100, 120, 100), false);
    ShapeItem *b = canvas->addShape(shapes::Kind::Rect, QRectF(140, 140, 120, 100), false);
    const QPointF overlap(150, 150);
    check(canvas->hitTestAt(overlap) == b, QStringLiteral("重叠处默认命中后添加的图元"));
    canvas->selectItem(a);
    canvas->bringSelectionToFront();
    check(canvas->hitTestAt(overlap) == a, QStringLiteral("置顶后命中 a"));
    canvas->sendSelectionToBack();
    check(canvas->hitTestAt(overlap) == b, QStringLiteral("置底后命中 b"));
    (void)b;

    // 10. 连接线：锚点吸附、跟随、命中、样式、级联删除
    canvas->selectAll();
    canvas->deleteSelection();

    ShapeItem *top = canvas->addShape(shapes::Kind::Rect, QRectF(100, 100, 160, 80), false);
    ShapeItem *bottom = canvas->addShape(shapes::Kind::Rect, QRectF(100, 400, 160, 80), false);
    Connector *conn = canvas->addConnectorBetween(top, 2, bottom, 0, false);
    check(canvas->connectorCount() == 1, QStringLiteral("创建连接线"));

    // 两个锚点分别是 (180,180) 与 (180,400)，中点 (180,290)
    check(canvas->connectorAt(QPointF(180, 290)) == conn, QStringLiteral("中点命中连接线"));

    // 移动上方图形后，端点跟随，线段位置变化
    top->rect.translate(100, 0);
    check(canvas->connectorAt(QPointF(230, 290)) == conn,
          QStringLiteral("图形移动后连接线跟随到新位置"));

    canvas->selectConnector(conn);
    canvas->setConnectorLineWidth(4);
    canvas->setConnectorArrows(1, 2);
    check(std::abs(conn->style.lineWidth - 4) < 0.01 && conn->startArrow == 1
              && conn->endArrow == 2,
          QStringLiteral("连接线样式可修改"));

    // 删除图形时连带删除连接线
    canvas->selectItem(top);
    canvas->deleteSelection();
    check(canvas->connectorCount() == 0, QStringLiteral("删除图形时级联删除连接线"));

    // 11. 连线工具的鼠标交互：两个图形之间拖拽生成连接线
    canvas->selectAll();
    canvas->deleteSelection();
    ShapeItem *s1 = canvas->addShape(shapes::Kind::Rect, QRectF(100, 100, 160, 80), false);
    ShapeItem *s2 = canvas->addShape(shapes::Kind::Rect, QRectF(400, 400, 160, 80), false);
    (void)s1;
    (void)s2;

    canvas->beginConnectorTool();
    drag(viewport, canvas->worldToView(QPointF(180, 180)), canvas->worldToView(QPointF(480, 400)));
    check(canvas->connectorCount() == 1, QStringLiteral("拖拽交互创建连接线"));

    // 落空（起点在空白处）应取消
    canvas->beginConnectorTool();
    drag(viewport, canvas->worldToView(QPointF(40, 40)), canvas->worldToView(QPointF(480, 400)));
    check(canvas->connectorCount() == 1, QStringLiteral("起点在空白处时取消创建"));

    // 12. 文本：渲染数据、样式、双击编辑
    canvas->selectAll();
    canvas->deleteSelection();

    ShapeItem *textShape = canvas->addShape(shapes::Kind::Rect, QRectF(600, 100, 200, 90), true);
    textShape->setText(QStringLiteral("测试"));
    check(canvas->textCharCount() == 2, QStringLiteral("字数统计 = %1").arg(canvas->textCharCount()));

    canvas->setSelectedTextSize(20);
    canvas->setSelectedTextBold(true);
    canvas->setSelectedTextAlign(Qt::AlignLeft);
    check(textShape->style.textSize == 20 && textShape->style.textFont.bold()
              && (textShape->style.textAlign & Qt::AlignLeft),
          QStringLiteral("文本样式可修改"));

    sendDblClick(viewport, canvas->worldToView(textShape->rect.center()));
    check(canvas->isEditingText(), QStringLiteral("双击进入文本编辑"));

    QWidget *editor = QApplication::focusWidget();
    qInfo().noquote() << "    焦点控件:" 
                      << (editor ? editor->metaObject()->className() : "none");
    if (editor) {
        sendCharKey(editor, Qt::Key_B, QStringLiteral("B"));
        sendKey(editor, Qt::Key_Return);
    }
    check(!canvas->isEditingText(), QStringLiteral("Enter 结束编辑"));
    check(textShape->text.endsWith(QLatin1Char('B')),
          QStringLiteral("输入内容写回图元：\"%1\"").arg(textShape->text));

    // 样式与文字的撤销 / 重做
    canvas->setSelectedTextSize(30);
    check(textShape->style.textSize == 30, QStringLiteral("修改字号"));
    canvas->undo();
    check(textShape->style.textSize == 20, QStringLiteral("撤销字号"));
    canvas->redo();
    check(textShape->style.textSize == 30, QStringLiteral("重做字号"));
    canvas->undo();
    canvas->undo();
    check(textShape->text == QStringLiteral("测试"), QStringLiteral("撤销文字输入"));
    canvas->redo();

    // 13. 撤销 / 重做：绘制、移动
    canvas->selectAll();
    canvas->deleteSelection();

    const int baseCount = canvas->itemCount();
    canvas->beginShapeTool(shapes::Kind::Rect);
    drag(viewport, canvas->worldToView(QPointF(900, 200)),
         canvas->worldToView(QPointF(1000, 280)));
    check(canvas->itemCount() == baseCount + 1, QStringLiteral("绘制后数量 +1"));

    canvas->undo();
    check(canvas->itemCount() == baseCount, QStringLiteral("撤销绘制"));

    canvas->redo();
    check(canvas->itemCount() == baseCount + 1, QStringLiteral("重做绘制"));

    ShapeItem *moved = canvas->hitTestAt(QPointF(950, 240));
    check(moved != nullptr, QStringLiteral("重做后图元重新出现"));
    if (moved) {
        const QRectF beforeRect = moved->rect;
        canvas->selectItem(moved);
        drag(viewport, canvas->worldToView(beforeRect.center()),
             canvas->worldToView(beforeRect.center() + QPointF(40, 0)));
        check(moved->rect != beforeRect, QStringLiteral("拖动改变位置"));
        canvas->undo();
        check(moved->rect == beforeRect, QStringLiteral("撤销移动恢复位置"));
    }

    // 14. 撤销删除：图形 + 连接线一起恢复
    canvas->selectAll();
    canvas->deleteSelection();
    ShapeItem *u1 = canvas->addShape(shapes::Kind::Rect, QRectF(100, 100, 160, 80), false);
    ShapeItem *u2 = canvas->addShape(shapes::Kind::Rect, QRectF(100, 400, 160, 80), false);
    canvas->addConnectorBetween(u1, 2, u2, 0, false);
    canvas->selectItem(u1);
    canvas->deleteSelection();
    check(canvas->itemCount() == 1 && canvas->connectorCount() == 0,
          QStringLiteral("删除图形连带连接线"));
    canvas->undo();
    check(canvas->itemCount() == 2 && canvas->connectorCount() == 1,
          QStringLiteral("撤销后图形与连接线一起恢复"));

    // 15. 文件读写（.fg）
    canvas->selectAll();
    canvas->deleteSelection();
    ShapeItem *f1 = canvas->addShape(shapes::Kind::RoundRect, QRectF(100, 100, 200, 80), false);
    f1->setText(QStringLiteral("开始"));
    ShapeItem *f2 = canvas->addShape(shapes::Kind::Diamond, QRectF(120, 300, 180, 120), false);
    f2->setText(QStringLiteral("判断"));
    canvas->addConnectorBetween(f1, 2, f2, 0, false);

    const QString path = QDir::tempPath() + QStringLiteral("/flowgraph_selftest.fg");
    QString fileError;
    check(canvas->saveToFile(path, &fileError),
          QStringLiteral("保存 .fg%1").arg(fileError.isEmpty() ? QString()
                                                              : QStringLiteral("：") + fileError));

    canvas->newDocument();
    check(canvas->itemCount() == 0 && canvas->connectorCount() == 0,
          QStringLiteral("新建清空文档"));

    check(canvas->loadFromFile(path, &fileError),
          QStringLiteral("打开 .fg%1").arg(fileError.isEmpty() ? QString()
                                                              : QStringLiteral("：") + fileError));
    check(canvas->itemCount() == 2 && canvas->connectorCount() == 1,
          QStringLiteral("文档结构恢复（2 图元 + 1 连接线）"));
    check(canvas->textCharCount() == 4, QStringLiteral("文字恢复"));
    check(canvas->hitTestAt(QPointF(200, 140)) != nullptr, QStringLiteral("图元几何恢复"));
    check(canvas->connectorAt(QPointF(205, 240)) != nullptr, QStringLiteral("连接线锚点恢复"));

    // 损坏文件：拒绝且不破坏当前文档
    const QString badPath = path + QStringLiteral(".bad");
    {
        QFile bad(badPath);
        bad.open(QIODevice::WriteOnly);
        bad.write("{ not json");
    }
    check(!canvas->loadFromFile(badPath, &fileError), QStringLiteral("损坏文件被拒绝"));
    check(canvas->itemCount() == 2, QStringLiteral("打开失败不破坏当前文档"));
    QFile::remove(badPath);

    // 16. 导出 PNG / PDF / SVG
    const QSizeF pageSize = canvas->pageSize();
    const int itemsBefore = canvas->itemCount();
    const int connectorsBefore = canvas->connectorCount();

    const QString pngPath = QDir::tempPath() + QStringLiteral("/flowgraph_selftest.png");
    check(ImageExporter::exportPng(canvas->page(), pngPath, 2, true, &fileError),
          QStringLiteral("导出 PNG"));
    const QImage png(pngPath);
    check(!png.isNull()
              && png.width() == int(std::lround(pageSize.width() * 2))
              && png.height() == int(std::lround(pageSize.height() * 2)),
          QStringLiteral("PNG 尺寸 = 页面 × 2（%1×%2）").arg(png.width()).arg(png.height()));

    const QString pdfPath = QDir::tempPath() + QStringLiteral("/flowgraph_selftest.pdf");
    check(PdfExporter::exportPdf(canvas->document(), pdfPath, &fileError),
          QStringLiteral("导出 PDF"));
    {
        QFile pdf(pdfPath);
        pdf.open(QIODevice::ReadOnly);
        check(pdf.read(4) == QByteArray("%PDF"), QStringLiteral("PDF 文件头正确"));
    }

    const QString svgPath = QDir::tempPath() + QStringLiteral("/flowgraph_selftest.svg");
    check(SvgExporter::exportSvg(canvas->page(), svgPath, &fileError),
          QStringLiteral("导出 SVG"));

    check(canvas->loadFromSvg(svgPath, &fileError), QStringLiteral("回读自有 SVG"));
    check(canvas->itemCount() == itemsBefore && canvas->connectorCount() == connectorsBefore,
          QStringLiteral("SVG 回读结构一致"));
    check(canvas->textCharCount() == 4, QStringLiteral("SVG 回读文字一致"));

    // 17. 多页面
    canvas->selectAll();
    canvas->deleteSelection();
    ShapeItem *pageOneShape = canvas->addShape(shapes::Kind::Rect, QRectF(100, 100, 160, 80), false);
    pageOneShape->setText(QStringLiteral("第一页"));

    canvas->addPage();
    check(canvas->pageCount() == 2, QStringLiteral("新建页面"));
    check(canvas->currentPage() == 1, QStringLiteral("新建后切到新页面"));
    check(canvas->itemCount() == 0, QStringLiteral("新页面为空"));

    canvas->setCurrentPage(0);
    check(canvas->itemCount() == 1 && canvas->textCharCount() == 3,
          QStringLiteral("切回第一页内容仍在"));

    canvas->renamePage(1, QStringLiteral("流程 B"));
    check(canvas->pageName(1) == QStringLiteral("流程 B"), QStringLiteral("页面重命名"));

    canvas->setCurrentPage(0);
    canvas->duplicateCurrentPage();
    check(canvas->pageCount() == 3 && canvas->itemCount() == 1,
          QStringLiteral("复制页面（含内容）"));
    check(canvas->pageNames().last() != canvas->pageNames().first(),
          QStringLiteral("复制页名称唯一"));

    canvas->removePage(2);
    check(canvas->pageCount() == 2, QStringLiteral("删除页面"));
    canvas->undo();
    check(canvas->pageCount() == 3, QStringLiteral("撤销页面删除"));
    canvas->redo();
    check(canvas->pageCount() == 2, QStringLiteral("重做页面删除"));

    canvas->movePage(0, 1);
    check(canvas->pageName(0) == QStringLiteral("流程 B"), QStringLiteral("调整页面顺序"));
    canvas->movePage(1, 0);
    check(canvas->pageName(0) != QStringLiteral("流程 B"), QStringLiteral("页面顺序恢复"));

    // 跨页撤销：在第二页绘制，切回第一页撤销，第二页的图元被撤销
    canvas->setCurrentPage(1);
    canvas->beginShapeTool(shapes::Kind::Rect);
    drag(viewport, canvas->worldToView(QPointF(100, 100)),
         canvas->worldToView(QPointF(200, 180)));
    check(canvas->itemCount() == 1, QStringLiteral("第二页绘制图元"));
    canvas->setCurrentPage(0);
    canvas->undo();
    canvas->setCurrentPage(1);
    check(canvas->itemCount() == 0, QStringLiteral("跨页面撤销生效"));
    canvas->setCurrentPage(0);

    // 多页面保存 / 打开
    const QString multiPath = QDir::tempPath() + QStringLiteral("/flowgraph_multi.fg");
    check(canvas->saveToFile(multiPath, &fileError), QStringLiteral("多页面保存 .fg"));
    canvas->newDocument();
    check(canvas->pageCount() == 1, QStringLiteral("新建后恢复单页"));
    check(canvas->loadFromFile(multiPath, &fileError), QStringLiteral("多页面打开 .fg"));
    check(canvas->pageCount() == 2 && canvas->pageName(1) == QStringLiteral("流程 B"),
          QStringLiteral("多页面结构与名称恢复"));
    canvas->setCurrentPage(0);
    check(canvas->textCharCount() == 3, QStringLiteral("多页面内容恢复"));

    // 多页 PDF 导出
    check(PdfExporter::exportPdf(canvas->document(), pdfPath, &fileError),
          QStringLiteral("多页 PDF 导出"));

    // 18. 对齐 / 分布 / 等宽等高 / 智能辅助线 / 一键美化
    canvas->selectAll();
    canvas->deleteSelection();
    ShapeItem *al1 = canvas->addShape(shapes::Kind::Rect, QRectF(100, 100, 100, 60), false);
    ShapeItem *al2 = canvas->addShape(shapes::Kind::Rect, QRectF(300, 200, 160, 80), false);
    ShapeItem *al3 = canvas->addShape(shapes::Kind::Rect, QRectF(600, 320, 80, 40), false);

    canvas->selectAll();
    canvas->alignSelection(Qt::AlignLeft);
    check(al1->rect.left() == 100 && al2->rect.left() == 100 && al3->rect.left() == 100,
          QStringLiteral("左对齐"));
    canvas->undo();
    check(al2->rect.left() == 300, QStringLiteral("撤销左对齐"));

    canvas->selectAll();
    canvas->alignSelection(Qt::AlignTop);
    check(al1->rect.top() == 100 && al2->rect.top() == 100 && al3->rect.top() == 100,
          QStringLiteral("顶端对齐"));
    canvas->undo();

    canvas->selectAll();
    canvas->alignSelection(Qt::AlignHCenter);
    check(std::abs(al1->rect.center().x() - 390) < 0.01, QStringLiteral("水平居中"));
    canvas->undo();

    canvas->selectAll();
    canvas->distributeSelection(true);
    const double gap1 = al2->rect.left() - al1->rect.right();
    const double gap2 = al3->rect.left() - al2->rect.right();
    check(std::abs(gap1 - gap2) < 0.01 && std::abs(gap1 - 120) < 0.01,
          QStringLiteral("水平等间距（间隙 120）"));
    canvas->undo();

    canvas->selectAll();
    canvas->equalizeSelection(true);
    check(al1->rect.width() == 100 && al2->rect.width() == 100 && al3->rect.width() == 100,
          QStringLiteral("等宽"));
    canvas->undo();
    canvas->selectAll();
    canvas->equalizeSelection(false);
    check(al1->rect.height() == 60 && al2->rect.height() == 60 && al3->rect.height() == 60,
          QStringLiteral("等高"));
    canvas->undo();

    // 智能辅助线吸附：拖动 al1 使其中心 y 接近 al2 的中心 y
    al1->rect = QRectF(100, 100, 80, 80);
    al2->rect = QRectF(400, 200, 80, 80);
    al3->rect = QRectF(600, 600, 80, 80);
    canvas->selectItem(al1);
    drag(viewport, canvas->worldToView(QPointF(140, 140)),
         canvas->worldToView(QPointF(140, 237)));
    check(std::abs(al1->rect.center().y() - al2->rect.center().y()) < 0.01,
          QStringLiteral("拖动吸附到其他图形中心线"));
    canvas->undo();

    // 一键美化
    canvas->selectItem(al2);
    canvas->applyTheme(1);
    check(al2->style.stroke == QColor(0x36, 0x68, 0xD8), QStringLiteral("商务主题"));
    canvas->undo();
    check(al2->style.stroke == QColor(0x4E, 0x59, 0x69), QStringLiteral("撤销主题"));

    // 19. 新功能：页面设置撤销、连接线路由与标签、复制内部连线、组合、SVG path 导入
    canvas->selectAll();
    canvas->deleteSelection();
    const QSizeF oldPageSize = canvas->pageSize();
    canvas->setPageSize(QSizeF(800, 600));
    check(canvas->pageSize() == QSizeF(800, 600), QStringLiteral("自定义页面尺寸"));
    canvas->undo();
    check(canvas->pageSize() == oldPageSize, QStringLiteral("撤销页面尺寸"));

    ShapeItem *ca = canvas->addShape(shapes::Kind::Rect, QRectF(100, 100, 120, 60), false);
    ShapeItem *cb = canvas->addShape(shapes::Kind::Rect, QRectF(400, 300, 120, 60), false);
    Connector *cc = canvas->addConnectorBetween(ca, 1, cb, 3, false);
    canvas->selectConnector(cc);
    canvas->setConnectorRoute(int(RouteStyle::Orthogonal));
    canvas->setConnectorLabel(QStringLiteral("通过"));
    check(cc->route == int(RouteStyle::Orthogonal) && cc->label == QStringLiteral("通过"),
          QStringLiteral("连接线折线路径与标签"));

    canvas->selectAll();
    canvas->copySelection();
    canvas->pasteClipboard();
    check(canvas->itemCount() == 4 && canvas->connectorCount() == 2,
          QStringLiteral("复制粘贴携带内部连接线"));
    canvas->selectAll();
    canvas->deleteSelection();

    ShapeItem *ga = canvas->addShape(shapes::Kind::Rect, QRectF(100, 100, 80, 60), false);
    ShapeItem *gb = canvas->addShape(shapes::Kind::Rect, QRectF(300, 100, 80, 60), false);
    Q_UNUSED(gb)
    canvas->selectAll();
    canvas->groupSelection();
    canvas->selectItem(ga);
    check(canvas->selectionCount() == 2, QStringLiteral("组合后选中任一组员选中整组"));
    canvas->ungroupSelection();
    canvas->selectAll();
    canvas->deleteSelection();

    const QString extSvg = QDir::tempPath() + QStringLiteral("/flowgraph_ext.svg");
    {
        QFile svg(extSvg);
        if (svg.open(QIODevice::WriteOnly)) {
            svg.write("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"400\" height=\"300\" "
                      "viewBox=\"0 0 400 300\"><g transform=\"translate(10,20)\">"
                      "<path d=\"M 0 0 L 100 0 L 100 60 Z\" fill=\"#FF0000\" stroke=\"#000000\"/>"
                      "<polyline points=\"10,100 80,120 150,100\" fill=\"none\" stroke=\"#0000FF\"/>"
                      "</g></svg>");
        }
    }
    check(canvas->loadFromSvg(extSvg, &fileError), QStringLiteral("打开外部 SVG（path/polyline）"));
    check(canvas->itemCount() == 2
              && canvas->page().items.first()->kind == shapes::Kind::Path,
          QStringLiteral("外部 SVG path 映射为可编辑路径图元"));
    QFile::remove(extSvg);
    canvas->newDocument();

    // 20. UX-01 / UX-03：悬停锚点十字光标 + 从锚点直接拖出正交折线并吸附
    ShapeItem *h1 = canvas->addShape(shapes::Kind::Rect, QRectF(100, 100, 160, 80), false);
    ShapeItem *h2 = canvas->addShape(shapes::Kind::Rect, QRectF(400, 100, 160, 80), false);
    // 先取消选中，避免控制点优先级抢占锚点
    sendKey(canvas, Qt::Key_Escape);
    const QPointF fromAnchorWorld = h1->anchor(1); // 右侧中点
    const QPointF toAnchorWorld = h2->anchor(3);   // 左侧中点
    sendMouse(viewport, QEvent::MouseMove, canvas->worldToView(fromAnchorWorld),
              Qt::NoButton, Qt::NoButton);
    check(viewport->cursor().shape() == Qt::CrossCursor,
          QStringLiteral("鼠标靠近吸附点光标变为十字形"));
    drag(viewport, canvas->worldToView(fromAnchorWorld),
         canvas->worldToView(toAnchorWorld));
    Connector *direct = canvas->page().connectors.isEmpty()
                            ? nullptr
                            : canvas->page().connectors.first();
    check(direct && direct->from.anchor == 1 && direct->to.anchor == 3,
          QStringLiteral("从吸附点直接拉线并吸附到目标锚点"));
    check(direct && direct->route == int(RouteStyle::Orthogonal),
          QStringLiteral("直接拉出的连接线默认正交折线"));
    canvas->selectAll();
    canvas->deleteSelection();

    // 清理
    canvas->selectAll();
    canvas->deleteSelection();

    // 21. 工具栏页签切换稳定性（页面滚动容器复用）
    window.selectRibbonTab(1);
    window.selectRibbonTab(2);
    window.selectRibbonTab(3);
    window.selectRibbonTab(4);
    window.selectRibbonTab(0);
    QApplication::processEvents();
    check(window.canvas() != nullptr, QStringLiteral("工具栏页签切换正常"));

    // 22. UX-07 / UX-08：窄窗口左右箭头翻页、属性抽屉挤压画布
    window.setPropertyPanelOpen(false, false);
    QApplication::processEvents();
    const int canvasWidthClosed = window.canvas()->width();
    window.setPropertyPanelOpen(true, false);
    QApplication::processEvents();
    QApplication::processEvents();
    check(window.canvas()->width() < canvasWidthClosed,
          QStringLiteral("展开属性抽屉时画布被向左挤压"));
    window.setPropertyPanelOpen(false, false);
    QApplication::processEvents();
    check(window.canvas()->width() == canvasWidthClosed,
          QStringLiteral("收起属性抽屉后画布恢复宽度"));

    window.resize(1024, 700);
    window.setPropertyPanelOpen(true, false);
    QApplication::processEvents();
    QApplication::processEvents();
    int visibleArrows = 0;
    for (QToolButton *button : window.findChildren<QToolButton *>()) {
        if ((button->text() == QStringLiteral("‹") || button->text() == QStringLiteral("›"))
            && button->isVisible()) {
            ++visibleArrows;
        }
    }
    check(visibleArrows == 2, QStringLiteral("窄窗口工具栏溢出显示左右翻页箭头"));
    window.setPropertyPanelOpen(false, false);
    window.resize(1440, 900);
    QApplication::processEvents();

    // 23. 顶部文件入口与工具栏下拉按钮组件
    check(window.findChild<QWidget *>(QStringLiteral("FileMenuButton")) != nullptr,
          QStringLiteral("顶部最左侧文件入口图标按钮存在"));
    check(window.findChild<QWidget *>(QStringLiteral("FileMenuPopup")) != nullptr,
          QStringLiteral("文件弹出面板存在"));
    const QStringList dropdownNames = {
        QStringLiteral("AlignDropdown"), QStringLiteral("TextColorDropdown"),
        QStringLiteral("LineColorDropdown"), QStringLiteral("LineWidthDropdown"),
        QStringLiteral("LineStyleDropdown"), QStringLiteral("ConnectorRouteDropdown"),
        QStringLiteral("StartArrowDropdown"), QStringLiteral("EndArrowDropdown"),
        QStringLiteral("BeautifyDropdown"), QStringLiteral("PageOpsDropdown"),
        QStringLiteral("ArrangeLayerDropdown"), QStringLiteral("ArrangeAlignDropdown"),
        QStringLiteral("ArrangeDistributeDropdown"), QStringLiteral("ArrangeEqualizeDropdown"),
        QStringLiteral("ArrangeGroupDropdown"), QStringLiteral("PageOrientationDropdown"),
        QStringLiteral("PageBackgroundDropdown"), QStringLiteral("GridSizeDropdown")};
    bool allDropdownsExist = true;
    for (const QString &name : dropdownNames) {
        if (!window.findChild<QWidget *>(name)) {
            allDropdownsExist = false;
            break;
        }
    }
    check(allDropdownsExist, QStringLiteral("工具栏下拉按钮组件已封装并接入各下拉入口"));
    check(window.findChild<QWidget *>(QStringLiteral("ExportPngButton")) != nullptr
              && window.findChild<QWidget *>(QStringLiteral("ExportPdfButton")) != nullptr
              && window.findChild<QWidget *>(QStringLiteral("ExportSvgButton")) != nullptr
              && window.findChild<QWidget *>(QStringLiteral("CopyImageButton")) != nullptr,
          QStringLiteral("导出页签包含 PNG / PDF / SVG 导出与复制为图片按钮"));
    check(window.findChild<QWidget *>(QStringLiteral("AiGenerateButton")) != nullptr,
          QStringLiteral("AI 页签工具栏入口存在"));
    check(window.findChild<QWidget *>(QStringLiteral("HomeNavAiAssistant")) != nullptr,
          QStringLiteral("首页导航包含 AI 助手入口"));
    check(window.findChild<QWidget *>(QStringLiteral("ShapeColorModeDropdown")) != nullptr
              && window.findChild<QWidget *>(QStringLiteral("ShapeSearchButton")) != nullptr
              && window.findChild<QWidget *>(QStringLiteral("SidebarTabs")) != nullptr,
          QStringLiteral("图形面板包含左侧图标栏、页签、配色与搜索入口"));
    check(window.findChild<QWidget *>(QStringLiteral("AiAssistantPage")) != nullptr
              && window.findChild<QWidget *>(QStringLiteral("AiHistoryList")) != nullptr
              && window.findChild<QWidget *>(QStringLiteral("AiInputEdit")) != nullptr
              && window.findChild<QWidget *>(QStringLiteral("AiSendButton")) != nullptr
              && window.findChild<QWidget *>(QStringLiteral("AiSidebarToggleButton")) != nullptr
              && window.findChild<QWidget *>(QStringLiteral("AiAttachButton")) != nullptr
              && window.findChild<QWidget *>(QStringLiteral("AiVoiceButton")) != nullptr,
          QStringLiteral("首页内嵌 AI 助手页面包含历史列表、输入框、折叠、附件、语音与发送按钮"));
    check(window.findChild<QWidget *>(QStringLiteral("StatusPageListButton")) != nullptr
              && window.findChild<QWidget *>(QStringLiteral("StatusAddPageButton")) != nullptr
              && window.findChild<QWidget *>(QStringLiteral("StatusFitButton")) != nullptr
              && window.findChild<QWidget *>(QStringLiteral("StatusZoomOutButton")) != nullptr
              && window.findChild<QWidget *>(QStringLiteral("StatusZoomInButton")) != nullptr,
          QStringLiteral("状态栏包含页面列表/新建页/适应窗口/缩放按钮"));

    // 24. 登录页：显示、表单校验、邮箱验证码交互、占位提示与登录进入主界面
    window.showLoginPage();
    QApplication::processEvents();
    check(window.isLoginVisible(), QStringLiteral("显示登录页"));
    LoginPage *loginPage = window.findChild<LoginPage *>();
    check(loginPage != nullptr, QStringLiteral("登录页组件存在"));
    const QList<QPushButton *> methodTabs =
        window.findChildren<QPushButton *>(QStringLiteral("LoginMethodTab"));
    check(methodTabs.size() == 4, QStringLiteral("登录页包含四种登录方式页签"));
    const QList<QLineEdit *> loginInputs =
        window.findChildren<QLineEdit *>(QStringLiteral("LoginInput"));
    QPushButton *loginBtn = window.findChild<QPushButton *>(QStringLiteral("LoginBtn"));
    check(loginInputs.size() == 2 && loginBtn != nullptr, QStringLiteral("账号密码表单控件存在"));
    if (loginInputs.size() == 2 && loginBtn) {
        loginInputs.at(0)->setText(QStringLiteral("demo"));
        loginInputs.at(1)->setText(QStringLiteral("123456"));
        loginBtn->click();
        QApplication::processEvents();
        check(window.isLoginVisible(), QStringLiteral("账号密码登录暂未开放不跳转主界面"));
        bool hasAccountNotice = false;
        for (QLabel *label : window.findChildren<QLabel *>(QStringLiteral("LoginError"))) {
            if (label->text().contains(QStringLiteral("暂未开放")))
                hasAccountNotice = true;
        }
        check(hasAccountNotice, QStringLiteral("账号密码登录显示暂未开放提示"));
    }
    if (loginPage) {
        for (QPushButton *tab : methodTabs) {
            if (tab->text() == QStringLiteral("邮箱登录"))
                tab->click();
        }
        QApplication::processEvents();
        QLineEdit *emailEdit = window.findChild<QLineEdit *>(QStringLiteral("LoginEmailInput"));
        QLineEdit *codeEdit = window.findChild<QLineEdit *>(QStringLiteral("LoginCodeInput"));
        QPushButton *codeButton = window.findChild<QPushButton *>(QStringLiteral("LoginCodeButton"));
        QPushButton *emailLoginBtn = window.findChild<QPushButton *>(QStringLiteral("LoginEmailButton"));
        QLabel *emailInfo = window.findChild<QLabel *>(QStringLiteral("LoginInfo"));
        check(emailEdit && codeEdit && codeButton && emailLoginBtn,
              QStringLiteral("邮箱验证码表单控件存在"));

        int codeRequests = 0;
        int loginRequests = 0;
        QString lastEmail;
        QString lastCode;
        QObject::connect(loginPage, &LoginPage::emailCodeRequested, loginPage,
                         [&codeRequests, &lastEmail](const EmailCodeRequest &request) {
                             ++codeRequests;
                             lastEmail = request.email;
                         });
        QObject::connect(loginPage, &LoginPage::emailLoginRequested, loginPage,
                         [&loginRequests, &lastEmail, &lastCode](const LoginEmailRequest &request) {
                             ++loginRequests;
                             lastEmail = request.email;
                             lastCode = request.code;
                         });

        if (emailEdit && codeEdit && codeButton && emailLoginBtn) {
            emailEdit->setText(QStringLiteral("bad-email"));
            codeButton->click();
            QApplication::processEvents();
            check(codeRequests == 0 && codeButton->isEnabled(),
                  QStringLiteral("邮箱格式错误不发送验证码请求"));

            emailEdit->setText(QStringLiteral("demo@example.com"));
            codeButton->click();
            QApplication::processEvents();
            check(codeRequests == 1 && lastEmail == QStringLiteral("demo@example.com")
                      && !codeButton->isEnabled(),
                  QStringLiteral("获取验证码发出 EmailCodeRequest 并进入忙碌状态"));

            loginPage->onEmailCodeFailed(QStringLiteral("验证码发送过于频繁"));
            QApplication::processEvents();
            check(codeButton->isEnabled(), QStringLiteral("验证码发送失败后按钮恢复可点击"));

            EmailCodeResult codeResult;
            codeResult.email = QStringLiteral("demo@example.com");
            codeResult.expiresIn = 300;
            codeResult.cooldownSeconds = 60;
            codeResult.devCode = QStringLiteral("123456");
            loginPage->onEmailCodeSent(codeResult);
            QApplication::processEvents();
            check(emailInfo && emailInfo->text().contains(QStringLiteral("开发环境验证码：123456"))
                      && !codeButton->isEnabled(),
                  QStringLiteral("验证码发送成功显示 devCode 并开始倒计时"));

            codeEdit->setText(QStringLiteral("12"));
            emailLoginBtn->click();
            QApplication::processEvents();
            check(loginRequests == 0, QStringLiteral("验证码格式错误不发送登录请求"));

            codeEdit->setText(QStringLiteral("123456"));
            emailLoginBtn->click();
            QApplication::processEvents();
            check(loginRequests == 1 && lastEmail == QStringLiteral("demo@example.com")
                      && lastCode == QStringLiteral("123456") && !emailLoginBtn->isEnabled(),
                  QStringLiteral("邮箱登录发出 LoginEmailRequest 并进入忙碌状态"));

            loginPage->onLoginFailed(QStringLiteral("验证码错误或已过期"));
            QApplication::processEvents();
            check(emailLoginBtn->isEnabled(), QStringLiteral("登录失败后按钮恢复可点击"));

            LoginData loginData;
            loginData.accessToken = QStringLiteral("access-token");
            loginData.refreshToken = QStringLiteral("refresh-token");
            loginData.tokenType = QStringLiteral("Bearer");
            loginData.expiresIn = QStringLiteral("2h");
            loginData.user.email = QStringLiteral("demo@example.com");
            loginData.user.nickname = QStringLiteral("demo");
            window.finishLogin(loginData);
            QApplication::processEvents();
            check(!window.isLoginVisible(), QStringLiteral("登录成功后进入主界面"));
        }
    }

    // 25. AI 流程图：解析模型 JSON、自动排版、插入画布与撤销重做
    const QString aiSample = QStringLiteral(
        "好的，这是一个请假审批流程：\n\n"
        "```json\n"
        "{\n"
        "  \"title\": \"请假审批流程\",\n"
        "  \"direction\": \"TB\",\n"
        "  \"nodes\": [\n"
        "    {\"id\": \"start\", \"label\": \"开始\", \"type\": \"start\"},\n"
        "    {\"id\": \"submit\", \"label\": \"提交请假申请\", \"type\": \"process\"},\n"
        "    {\"id\": \"check\", \"label\": \"主管审批通过？\", \"type\": \"decision\"},\n"
        "    {\"id\": \"archive\", \"label\": \"人事归档\", \"type\": \"process\"},\n"
        "    {\"id\": \"end\", \"label\": \"结束\", \"type\": \"end\"}\n"
        "  ],\n"
        "  \"edges\": [\n"
        "    {\"from\": \"start\", \"to\": \"submit\"},\n"
        "    {\"from\": \"submit\", \"to\": \"check\"},\n"
        "    {\"from\": \"check\", \"to\": \"archive\", \"label\": \"通过\"},\n"
        "    {\"from\": \"check\", \"to\": \"submit\", \"label\": \"驳回\"},\n"
        "    {\"from\": \"archive\", \"to\": \"end\"}\n"
        "  ]\n"
        "}\n"
        "```\n");
    flowchart::Spec parsedSpec;
    QString parseError;
    const bool parsed = flowchart::parseSpec(aiSample, &parsedSpec, &parseError);
    check(parsed && parsedSpec.nodes.size() == 5 && parsedSpec.edges.size() == 5
              && parsedSpec.title == QStringLiteral("请假审批流程"),
          QStringLiteral("AI 流程图 JSON 从 Markdown 代码块解析成功"));
    const flowchart::Layout aiLayout = flowchart::layoutSpec(parsedSpec, QSizeF(1123, 794));
    bool kindsOk = aiLayout.nodes.size() == 5;
    for (const flowchart::PositionedNode &node : aiLayout.nodes) {
        if (node.node.id == QStringLiteral("start") && node.kind != shapes::Kind::RoundRect)
            kindsOk = false;
        if (node.node.id == QStringLiteral("check") && node.kind != shapes::Kind::Diamond)
            kindsOk = false;
    }
    check(kindsOk && aiLayout.requiredSize.width() > 0 && aiLayout.edges.size() == 5,
          QStringLiteral("AI 流程图节点类型映射与自动排版正确"));
    check(window.findChild<QWidget *>(QStringLiteral("AiSettingsButton")) != nullptr,
          QStringLiteral("AI 助手页包含服务设置按钮"));
    window.newBlankDocument();
    QApplication::processEvents();
    Canvas *aiCanvas = window.canvas();
    if (aiCanvas) {
        const int itemsBefore = aiCanvas->itemCount();
        const int connectorsBefore = aiCanvas->connectorCount();
        const bool inserted = aiCanvas->insertFlowchart(parsedSpec, &parseError);
        check(inserted && aiCanvas->itemCount() == itemsBefore + 5
                  && aiCanvas->connectorCount() == connectorsBefore + 5
                  && aiCanvas->page().name == QStringLiteral("请假审批流程"),
              QStringLiteral("AI 流程图插入画布：5 节点 + 5 连线"));
        aiCanvas->undo();
        check(aiCanvas->itemCount() == itemsBefore
                  && aiCanvas->connectorCount() == connectorsBefore,
              QStringLiteral("撤销可完整移除 AI 流程图"));
        aiCanvas->redo();
        check(aiCanvas->itemCount() == itemsBefore + 5
                  && aiCanvas->connectorCount() == connectorsBefore + 5,
              QStringLiteral("重做可恢复 AI 流程图"));
    }

    // 26. 顶部 AI 页签按钮：右侧 AI 抽屉动画展开 / 关闭
    window.selectRibbonTab(4);
    QApplication::processEvents();
    auto *aiGenerateButton =
        qobject_cast<QAbstractButton *>(window.findChild<QWidget *>(QStringLiteral("AiGenerateButton")));
    auto *aiDrawer = window.findChild<QWidget *>(QStringLiteral("AiDrawer"));
    auto *aiDrawerPanel = window.findChild<QWidget *>(QStringLiteral("AiDrawerPanel"));
    check(aiGenerateButton && aiDrawer && aiDrawerPanel
              && aiDrawerPanel->findChild<QWidget *>(QStringLiteral("AiDrawerCloseButton")) != nullptr,
          QStringLiteral("AI 右侧对话框抽屉与关闭按钮存在"));
    if (aiGenerateButton && aiDrawer) {
        aiGenerateButton->click();
        QEventLoop openLoop;
        QTimer::singleShot(350, &openLoop, &QEventLoop::quit);
        openLoop.exec();
        check(aiDrawer->isVisible() && aiDrawer->width() >= 300 && aiDrawer->width() <= 360,
              QStringLiteral("点击 AI 生成流程图按钮后右侧抽屉动画展开（窄高 320px）"));
        auto *ribbonHolder = window.findChild<QWidget *>(QStringLiteral("RibbonHolder"));
        if (ribbonHolder) {
            const int drawerTop = aiDrawer->mapTo(&window, QPoint(0, 0)).y();
            const int ribbonBottom =
                ribbonHolder->mapTo(&window, QPoint(0, ribbonHolder->height())).y();
            check(drawerTop >= ribbonBottom,
                  QStringLiteral("AI 抽屉位于工具栏下方，不遮挡工具栏"));
        }
        auto *aiHeaderTitle =
            aiDrawerPanel ? aiDrawerPanel->findChild<QLabel *>(QStringLiteral("AiChatTitle")) : nullptr;
        check(aiHeaderTitle && !aiHeaderTitle->pixmap(Qt::ReturnByValue).isNull()
                  && aiHeaderTitle->text().isEmpty(),
              QStringLiteral("AI 对话框顶部标题已替换为 AI 艺术字图标"));
        auto *closeButton = qobject_cast<QAbstractButton *>(
            aiDrawerPanel ? aiDrawerPanel->findChild<QWidget *>(QStringLiteral("AiDrawerCloseButton"))
                          : nullptr);
        if (closeButton) {
            closeButton->click();
            QEventLoop closeLoop;
            QTimer::singleShot(350, &closeLoop, &QEventLoop::quit);
            closeLoop.exec();
        }
        check(!aiDrawer->isVisible() || aiDrawer->width() == 0,
              QStringLiteral("点击关闭按钮后 AI 抽屉动画收起"));

        // 属性面板 <-> AI 对话框联动切换：总宽度保持在 [240, 320] 单调平滑过渡，不闪回 0
        auto *propDrawer = window.findChild<QWidget *>(QStringLiteral("PropertyDrawer"));
        if (propDrawer) {
            window.setPropertyPanelOpen(true, false);
            QApplication::processEvents();
            int minTotalDuringSwitch = 9999;
            int maxTotalDuringSwitch = 0;
            QTimer probe;
            probe.setInterval(15);
            QObject::connect(&probe, &QTimer::timeout, [&] {
                const int pw = propDrawer->isVisible() ? propDrawer->width() : 0;
                const int aw = aiDrawer->isVisible() ? aiDrawer->width() : 0;
                minTotalDuringSwitch = std::min(minTotalDuringSwitch, pw + aw);
                maxTotalDuringSwitch = std::max(maxTotalDuringSwitch, pw + aw);
            });
            probe.start();
            window.setAiDrawerOpen(true, true);
            QEventLoop switchToAiLoop;
            QTimer::singleShot(350, &switchToAiLoop, &QEventLoop::quit);
            switchToAiLoop.exec();
            probe.stop();
            check(minTotalDuringSwitch >= 240 && maxTotalDuringSwitch <= 320
                      && (!propDrawer->isVisible() || propDrawer->width() == 0)
                      && aiDrawer->isVisible() && aiDrawer->width() == 320,
                  QStringLiteral("属性面板切换到 AI 对话框时右侧总宽连续过渡无回弹"));

            minTotalDuringSwitch = 9999;
            maxTotalDuringSwitch = 0;
            probe.start();
            window.setPropertyPanelOpen(true, true);
            QEventLoop switchToPropLoop;
            QTimer::singleShot(350, &switchToPropLoop, &QEventLoop::quit);
            switchToPropLoop.exec();
            probe.stop();
            check(minTotalDuringSwitch >= 240 && maxTotalDuringSwitch <= 320
                      && (!aiDrawer->isVisible() || aiDrawer->width() == 0)
                      && propDrawer->isVisible() && propDrawer->width() == 240,
                  QStringLiteral("AI 对话框切回属性面板时右侧总宽连续过渡无回弹"));
            window.setPropertyPanelOpen(false, false);
            QApplication::processEvents();
        }
    }

    // 27. AI 画布指令：解析、上下文、执行、组合撤销重做与破坏性操作风险评估
    window.newBlankDocument();
    QApplication::processEvents();
    Canvas *actionCanvas = window.canvas();
    if (actionCanvas) {
        const QString planSample = QStringLiteral(
            "好的，我来画两个图形并连接：\n\n"
            "```json\n"
            "{\n"
            "  \"title\": \"画布测试\",\n"
            "  \"actions\": [\n"
            "    {\"op\": \"add_shape\", \"id\": \"a\", \"shape\": \"ellipse\", \"label\": \"起点\", \"width\": 120, \"height\": 120},\n"
            "    {\"op\": \"add_shape\", \"id\": \"b\", \"shape\": \"roundrect\", \"label\": \"步骤\"},\n"
            "    {\"op\": \"add_connector\", \"id\": \"e1\", \"from\": \"a\", \"to\": \"b\", \"label\": \"下一步\", \"route\": \"curve\", \"lineStyle\": \"dashed\"}\n"
            "  ]\n"
            "}\n"
            "```\n");
        aiactions::Plan plan;
        QString planError;
        const bool parsedPlan = aiactions::parsePlan(planSample, &plan, &planError);
        check(parsedPlan && plan.actions.size() == 3 && plan.title == QStringLiteral("画布测试")
                  && plan.actions.at(0).op == aiactions::Op::AddShape
                  && plan.actions.at(1).op == aiactions::Op::AddShape
                  && plan.actions.at(2).op == aiactions::Op::AddConnector,
              QStringLiteral("AI 画布指令 JSON 从 Markdown 代码块解析成功"));
        const QString strippedPlan = aiactions::stripPlanBlock(planSample);
        check(strippedPlan.contains(QStringLiteral("我来画两个图形"))
                  && !strippedPlan.contains(QStringLiteral("add_shape")),
              QStringLiteral("AI 画布指令代码块可从聊天展示中移除"));
        check(aiactions::shapeKindFromName(QStringLiteral("ellipse")) == shapes::Kind::Ellipse
                  && aiactions::shapeKindFromName(QStringLiteral("database")) == shapes::Kind::Cylinder
                  && aiactions::anchorFromName(QStringLiteral("right")) == 1
                  && aiactions::routeFromName(QStringLiteral("elbow"), -1) == 1
                  && aiactions::arrowFromName(QStringLiteral("none"), -1) == 0
                  && aiactions::lineStyleFromName(QStringLiteral("dashed"), Qt::SolidLine)
                         == Qt::DashLine,
              QStringLiteral("AI 画布指令名称归一化（图形/锚点/路由/箭头/线型）正确"));
        check(!actionCanvas->assessAiDestruction(plan).destructive(),
              QStringLiteral("仅新增图形的 AI 计划不判定为破坏性操作"));
        const bool appliedPlan = actionCanvas->applyAiActions(plan, &planError, false);
        check(appliedPlan && actionCanvas->itemCount() == 2 && actionCanvas->connectorCount() == 1
                  && actionCanvas->page().connectors.first()->route == 2
                  && actionCanvas->page().connectors.first()->label == QStringLiteral("下一步"),
              QStringLiteral("AI 画布指令执行：2 个图形 + 1 条曲线虚线连线"));
        const QString contextJson = actionCanvas->aiCanvasContextJson();
        check(contextJson.contains(QStringLiteral("\"shapes\""))
                  && contextJson.contains(QStringLiteral("起点"))
                  && contextJson.contains(QStringLiteral("下一步")),
              QStringLiteral("AI 画布上下文 JSON 包含当前图形与连线"));
        actionCanvas->undo();
        check(actionCanvas->itemCount() == 0 && actionCanvas->connectorCount() == 0,
              QStringLiteral("撤销可一次完整回退 AI 画布指令组合"));
        actionCanvas->redo();
        check(actionCanvas->itemCount() == 2 && actionCanvas->connectorCount() == 1,
              QStringLiteral("重做可恢复 AI 画布指令组合"));

        const QString startId = actionCanvas->page().items.first()->id;
        const QString updateJson = QStringLiteral(
            "```json\n{\"title\":\"改样式\",\"actions\":[{\"op\":\"update_shape\",\"id\":\"%1\","
            "\"label\":\"更新后的起点\",\"fill\":\"#FFF2CC\"}]}\n```")
            .arg(startId);
        aiactions::Plan updatePlan;
        const bool parsedUpdate = aiactions::parsePlan(updateJson, &updatePlan);
        const bool appliedUpdate =
            parsedUpdate && actionCanvas->applyAiActions(updatePlan, &planError, false);
        ShapeItem *updatedItem = actionCanvas->page().itemById(startId);
        check(appliedUpdate && updatedItem && updatedItem->text == QStringLiteral("更新后的起点")
                  && updatedItem->style.fill == QColor(QStringLiteral("#FFF2CC")),
              QStringLiteral("AI 画布指令可更新已有图形文字与填充色"));
        actionCanvas->undo();
        updatedItem = actionCanvas->page().itemById(startId);
        check(updatedItem && updatedItem->text == QStringLiteral("起点")
                  && updatedItem->style.fill != QColor(QStringLiteral("#FFF2CC"))
                  && actionCanvas->itemCount() == 2,
              QStringLiteral("撤销可回退 AI 对已有图形的修改"));

        const QString deleteJson = QStringLiteral(
            "```json\n{\"actions\":[{\"op\":\"delete\",\"id\":\"%1\"}]}\n```")
            .arg(startId);
        aiactions::Plan deletePlan;
        const bool parsedDelete = aiactions::parsePlan(deleteJson, &deletePlan);
        const aiactions::Destruction deleteRisk = actionCanvas->assessAiDestruction(deletePlan);
        check(parsedDelete && deleteRisk.destructive() && deleteRisk.deletedShapes == 1
                  && !deleteRisk.clearsCanvas,
              QStringLiteral("删除已有图形的 AI 计划判定为破坏性操作"));
        const bool appliedDelete =
            parsedDelete && actionCanvas->applyAiActions(deletePlan, &planError, false);
        check(appliedDelete && actionCanvas->itemCount() == 1 && actionCanvas->connectorCount() == 0,
              QStringLiteral("AI 画布指令删除图形时级联删除其连线"));
        actionCanvas->undo();
        check(actionCanvas->itemCount() == 2 && actionCanvas->connectorCount() == 1,
              QStringLiteral("撤销可恢复被 AI 删除的图形与连线"));

        const QString clearJson = QStringLiteral(
            "```json\n{\"actions\":[{\"op\":\"clear\"}]}\n```");
        aiactions::Plan clearPlan;
        const bool parsedClear = aiactions::parsePlan(clearJson, &clearPlan);
        const aiactions::Destruction clearRisk = actionCanvas->assessAiDestruction(clearPlan);
        check(parsedClear && clearRisk.destructive() && clearRisk.clearsCanvas,
              QStringLiteral("清空非空画布的 AI 计划判定为破坏性操作"));
        const bool appliedClear =
            parsedClear && actionCanvas->applyAiActions(clearPlan, &planError, false);
        check(appliedClear && actionCanvas->itemCount() == 0 && actionCanvas->connectorCount() == 0,
              QStringLiteral("AI 画布指令 clear 清空当前画布"));
        actionCanvas->undo();
        check(actionCanvas->itemCount() == 2 && actionCanvas->connectorCount() == 1,
              QStringLiteral("撤销可恢复 AI 清空的画布内容"));
    }

    // 28. 画布右上角悬浮工具条：流程图循环动画开关
    auto *animButton = qobject_cast<QAbstractButton *>(
        window.findChild<QWidget *>(QStringLiteral("CanvasAnimButton")));
    check(animButton && animButton->isCheckable() && !animButton->isChecked(),
          QStringLiteral("画布右上角悬浮工具条包含循环动画开关（位于属性/网格/适应窗口之后）"));
    if (animButton && actionCanvas) {
        animButton->click();
        QApplication::processEvents();
        check(animButton->isChecked() && actionCanvas->isFlowAnimationEnabled(),
              QStringLiteral("点击循环动画开关后当前画布开启循环动画"));
        animButton->click();
        QApplication::processEvents();
        check(!animButton->isChecked() && !actionCanvas->isFlowAnimationEnabled(),
              QStringLiteral("再次点击循环动画开关后停止循环动画"));
    }

    // 29. GIF 动图导出：导出页签入口 + 小型页面导出与多帧校验
    check(window.findChild<QWidget *>(QStringLiteral("ExportGifButton")) != nullptr,
          QStringLiteral("导出页签包含导出 GIF 按钮"));
    {
        Page tinyPage;
        tinyPage.size = QSizeF(160, 100);
        auto *left = new ShapeItem(shapes::Kind::Rect, QRectF(10, 30, 50, 40));
        left->setText(QStringLiteral("A"));
        tinyPage.add(left);
        auto *right = new ShapeItem(shapes::Kind::Ellipse, QRectF(100, 30, 50, 40));
        right->setText(QStringLiteral("B"));
        tinyPage.add(right);
        auto *conn = new Connector();
        conn->from.itemId = left->id;
        conn->from.anchor = 1;
        conn->to.itemId = right->id;
        conn->to.anchor = 3;
        tinyPage.addConnector(conn);
        const QString gifPath = QDir::tempPath() + QStringLiteral("/fgs_selftest.gif");
        QString gifError;
        const bool exported = GifExporter::exportGif(tinyPage, gifPath, 1, 6, 60, &gifError);
        QFile gifFile(gifPath);
        QByteArray gifBytes;
        if (gifFile.open(QIODevice::ReadOnly))
            gifBytes = gifFile.readAll();
        gifFile.close();
        check(exported && gifBytes.startsWith("GIF89a") && gifBytes.contains("NETSCAPE2.0")
                  && gifBytes.endsWith('\x3B'),
              QStringLiteral("导出 GIF 成功并生成 GIF89a 无限循环文件"));
        QImageReader gifReader(gifPath);
        const bool readable = gifReader.canRead() && gifReader.size() == QSize(160, 100)
                              && gifReader.imageCount() >= 2;
        check(readable, QStringLiteral("导出 GIF 可被读取且包含多帧动画"));
        QFile::remove(gifPath);
    }

    // 30. 无限画布与页面自由平移（UX-80）
    if (actionCanvas) {
        actionCanvas->fitToWindow();
        QApplication::processEvents();
        QWidget *vp = actionCanvas->viewport();
        const QPointF origin0 = actionCanvas->worldToView(QPointF(0, 0));

        // 中键拖动：即使在 fitToWindow 低缩放下，页面也能自由移动
        sendMouse(vp, QEvent::MouseButtonPress, QPointF(200, 200), Qt::MiddleButton, Qt::MiddleButton);
        sendMouse(vp, QEvent::MouseMove, QPointF(380, 320), Qt::MiddleButton, Qt::MiddleButton);
        sendMouse(vp, QEvent::MouseButtonRelease, QPointF(380, 320), Qt::MiddleButton, Qt::NoButton);
        const QPointF origin1 = actionCanvas->worldToView(QPointF(0, 0));
        check(std::abs((origin1.x() - origin0.x()) - 180.0) < 2.0
                  && std::abs((origin1.y() - origin0.y()) - 120.0) < 2.0,
              QStringLiteral("低缩放下中键拖动可自由移动中间页面且不回弹"));

        // 右键拖动：单手右键拖动也可无空间限制平移画布
        sendMouse(vp, QEvent::MouseButtonPress, QPointF(300, 300), Qt::RightButton, Qt::RightButton);
        sendMouse(vp, QEvent::MouseMove, QPointF(100, 140), Qt::RightButton, Qt::RightButton);
        sendMouse(vp, QEvent::MouseButtonRelease, QPointF(100, 140), Qt::RightButton, Qt::NoButton);
        const QPointF origin2 = actionCanvas->worldToView(QPointF(0, 0));
        check(std::abs((origin2.x() - origin1.x()) + 200.0) < 2.0
                  && std::abs((origin2.y() - origin1.y()) + 160.0) < 2.0,
              QStringLiteral("右键拖动可无空间限制自由平移页面"));

        // 适应窗口一键复位居中
        actionCanvas->fitToWindow();
        QApplication::processEvents();
        const QPointF origin3 = actionCanvas->worldToView(QPointF(0, 0));
        check(std::abs(origin3.x() - origin0.x()) < 2.0
                  && std::abs(origin3.y() - origin0.y()) < 2.0,
              QStringLiteral("适应窗口可将自由移动后的页面重新居中复位"));
    }

    // 31. 首标签不错位 + 图形面板可调宽度（UX-81）
    {
        auto *docTabs = window.findChild<QTabBar *>(QStringLiteral("DocTabs"));
        if (docTabs && docTabs->count() >= 2) {
            const QRect homeRect = docTabs->tabRect(0);
            const QRect firstDocRect = docTabs->tabRect(1);
            check(homeRect.left() == 0 && firstDocRect.left() == homeRect.right() + 1
                      && docTabs->width() >= firstDocRect.right() + 1,
                  QStringLiteral("新建文档标签后首页仍位于最左且与新文档标签紧密衔接无错位"));
        } else {
            check(false, QStringLiteral("新建文档标签后首页仍位于最左且与新文档标签紧密衔接无错位"));
        }

        auto *splitter = window.findChild<QWidget *>(QStringLiteral("SidebarResizeHandle"));
        check(splitter != nullptr && splitter->isVisible(),
              QStringLiteral("文档视图下图形面板右侧存在可拖动调宽手柄"));

        const int originalW = window.sidebarWidth();
        const auto palettes = window.findChildren<QWidget *>();
        QWidget *basicPalette = nullptr;
        for (QWidget *w : palettes) {
            if (w->metaObject()->className() == QByteArray("ShapePalette") && w->isVisible()
                && w->height() > 0) {
                basicPalette = w;
                break;
            }
        }
        window.setSidebarWidth(420, false);
        QApplication::processEvents();
        const int wideW = window.sidebarWidth();
        const int widePaletteH = basicPalette ? basicPalette->height() : 0;
        window.setSidebarWidth(184, false);
        QApplication::processEvents();
        const int narrowW = window.sidebarWidth();
        const int narrowPaletteH = basicPalette ? basicPalette->height() : 0;
        window.setSidebarWidth(originalW, false);
        QApplication::processEvents();
        check(narrowW == 184 && wideW == 420 && window.sidebarWidth() == originalW,
              QStringLiteral("图形面板支持左右调整宽度并保持合法范围"));
        check(basicPalette && narrowPaletteH > widePaletteH,
              QStringLiteral("图形面板拉窄时图形库按流式布局自动折行增高"));

        // 拖至阈值以下折叠为 44px（仅剩三个图标按钮列），点击图标按钮重新展开
        window.setSidebarWidth(44, false);
        QApplication::processEvents();
        check(window.isSidebarCollapsed() && window.sidebarWidth() == 44,
              QStringLiteral("图形面板可收窄至内容区为 0 仅保留左侧图标列"));
        auto *shapesBtn = qobject_cast<QAbstractButton *>(
            window.findChild<QWidget *>(QStringLiteral("SidebarShapesRailButton")));
        if (shapesBtn) {
            shapesBtn->click();
            QApplication::processEvents();
        }
        check(!window.isSidebarCollapsed() && window.sidebarWidth() == originalW,
              QStringLiteral("折叠状态下点击左侧图标按钮可重新展开图形面板"));
        window.setSidebarWidth(originalW, false);
    }

    // 32. 状态栏画布序号 + 图形面板过渡区无卡顿 + 彩色实心标签图标 + 首页文件表格（UX-85）
    {
        auto *pageTabs = window.findChild<QTabBar *>(QStringLiteral("PageTabs"));
        if (window.canvas()) {
            window.canvas()->addPage();
            QApplication::processEvents();
        }
        check(pageTabs && pageTabs->count() >= 2
                  && pageTabs->tabText(0) == QStringLiteral("画布1")
                  && pageTabs->tabText(1) == QStringLiteral("画布2"),
              QStringLiteral("底部状态栏画布标签仅显示「画布1」「画布2」而不显示页名称"));

        // 拖动过渡区（44px～176px）连续跟随不卡死在 176px
        const int savedW = window.sidebarWidth();
        window.setSidebarWidth(140, false);
        QApplication::processEvents();
        const int midDragW = window.sidebarWidth();
        window.setSidebarWidth(savedW, false);
        QApplication::processEvents();
        check(midDragW == 140, QStringLiteral("图形面板向左拖动至 140px 连续平滑缩小无卡顿死区"));

        auto *docTabs = window.findChild<QTabBar *>(QStringLiteral("DocTabs"));
        check(docTabs && docTabs->count() >= 2
                  && !docTabs->tabIcon(0).isNull()
                  && !docTabs->tabIcon(1).isNull(),
              QStringLiteral("首页与文档标签页均已加载彩色实心标签图标"));

        // 切到首页检查文件表格列头与数据行
        const QStringList oldRecent = AppSettings::recentFiles();
        const QString probePath = QDir::tempPath() + QStringLiteral("/fgs_home_table_probe.fg");
        QFile probeFile(probePath);
        if (probeFile.open(QIODevice::WriteOnly)) {
            probeFile.write("{}");
            probeFile.close();
        }
        AppSettings::setRecentFiles(QStringList{probePath});
        if (docTabs && docTabs->count() >= 1) {
            docTabs->setCurrentIndex(0);
            QApplication::processEvents();
        }
        auto *tableHeader = window.findChild<QWidget *>(QStringLiteral("HomeRecentTableHeader"));
        auto *recentRow = window.findChild<QWidget *>(QStringLiteral("HomeRecentItem"));
        check(tableHeader != nullptr && recentRow != nullptr,
              QStringLiteral("首页最近文件以四列表格形式展示列头与文件行"));
        AppSettings::setRecentFiles(oldRecent);
        QFile::remove(probePath);
    }
}
} // namespace

void installFileOpenHandler(QApplication &app, MainWindow &window)
{
    app.installEventFilter(new FileOpenHandler(&window));
}

bool runSelfTest(MainWindow &window)
{
    g_ok = true;
    runSelfTestImpl(window);
    return g_ok;
}

} // namespace cli
