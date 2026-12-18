#include "PdfExporter.h"

#include "core/Document.h"
#include "core/Page.h"
#include "render/PageRenderer.h"

#include <QMarginsF>
#include <QPageSize>
#include <QPdfWriter>
#include <QPainter>

namespace PdfExporter {

bool exportPdf(const Document &document, const QString &path, QString *error, int pageIndex)
{
    if (document.pageCount() == 0) {
        if (error)
            *error = QStringLiteral("文档没有任何页面");
        return false;
    }
    if (pageIndex >= document.pageCount()) {
        if (error)
            *error = QStringLiteral("页面索引无效");
        return false;
    }

    const Page *first = pageIndex >= 0 ? document.page(pageIndex) : document.page(0);

    // 1px（世界坐标）按 96 DPI 对应 0.75pt，保证 PDF 里的物理尺寸与页面设置一致
    const QSizeF pointSize(first->size.width() * 0.75, first->size.height() * 0.75);
    if (pointSize.width() <= 0 || pointSize.height() <= 0) {
        if (error)
            *error = QStringLiteral("页面尺寸无效");
        return false;
    }

    QPdfWriter writer(path);
    writer.setCreator(QStringLiteral("FlowGraph"));
    writer.setTitle(QStringLiteral("FlowGraph"));
    writer.setResolution(300);
    writer.setPageSize(QPageSize(pointSize, QPageSize::Point));
    writer.setPageMargins(QMarginsF(0, 0, 0, 0));

    QPainter painter(&writer);
    if (!painter.isActive()) {
        if (error)
            *error = QStringLiteral("无法创建 PDF 文件");
        return false;
    }

    // 设备坐标是 300dpi 像素，换算回 96dpi 的世界坐标
    const double factor = writer.resolution() / 96.0;
    painter.scale(factor, factor);

    if (pageIndex >= 0) {
        render::drawPage(painter, *first, true);
    } else {
        // 每个页面依次输出为一页 PDF（统一采用首页的页面尺寸）
        for (int i = 0; i < document.pageCount(); ++i) {
            if (i > 0)
                writer.newPage();
            render::drawPage(painter, *document.page(i), true);
        }
    }

    painter.end();
    return true;
}

} // namespace PdfExporter
