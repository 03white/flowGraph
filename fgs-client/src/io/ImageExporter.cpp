#include "ImageExporter.h"

#include "core/Document.h"
#include "core/Page.h"
#include "render/PageRenderer.h"

#include <QImage>
#include <QPainter>

#include <algorithm>
#include <cmath>

namespace ImageExporter {

QImage renderPage(const Page &page, int scale, bool withBackground)
{
    scale = std::max(1, scale);
    const int width = int(std::lround(page.size.width() * scale));
    const int height = int(std::lround(page.size.height() * scale));
    if (width <= 0 || height <= 0)
        return QImage();

    QImage image(width, height, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull())
        return QImage();

    image.setDevicePixelRatio(scale);
    image.fill(withBackground ? page.background : QColor(Qt::transparent));

    QPainter painter(&image);
    render::drawPage(painter, page, withBackground);
    painter.end();
    return image;
}

bool exportPng(const Page &page, const QString &path, int scale, bool withBackground,
               QString *error)
{
    const QImage image = renderPage(page, scale, withBackground);
    if (image.isNull()) {
        if (error)
            *error = QStringLiteral("页面尺寸无效或内存不足，无法创建图片");
        return false;
    }
    if (!image.save(path, "PNG")) {
        if (error)
            *error = QStringLiteral("无法写入图片文件");
        return false;
    }
    return true;
}

bool exportPngLong(const Document &document, const QString &path, int scale,
                   bool withBackground, QString *error)
{
    if (document.pageCount() == 0) {
        if (error)
            *error = QStringLiteral("文档没有任何页面");
        return false;
    }
    scale = std::max(1, scale);
    double maxWidth = 0;
    double totalHeight = 0;
    const double gap = 20.0;
    for (int i = 0; i < document.pageCount(); ++i) {
        const Page *page = document.page(i);
        if (!page)
            continue;
        maxWidth = std::max(maxWidth, page->size.width());
        totalHeight += page->size.height();
        if (i > 0)
            totalHeight += gap;
    }
    const int width = int(std::lround(maxWidth * scale));
    const int height = int(std::lround(totalHeight * scale));
    if (width <= 0 || height <= 0) {
        if (error)
            *error = QStringLiteral("页面尺寸无效");
        return false;
    }

    QImage image(width, height, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull()) {
        if (error)
            *error = QStringLiteral("内存不足，无法创建长图");
        return false;
    }
    image.setDevicePixelRatio(scale);
    image.fill(withBackground ? QColor(0xEE, 0xEE, 0xEE) : QColor(Qt::transparent));

    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);
    double y = 0;
    for (int i = 0; i < document.pageCount(); ++i) {
        const Page *page = document.page(i);
        if (!page)
            continue;
        painter.save();
        painter.translate(0, y);
        render::drawPage(painter, *page, withBackground);
        painter.restore();
        y += page->size.height() + gap;
    }
    painter.end();

    if (!image.save(path, "PNG")) {
        if (error)
            *error = QStringLiteral("无法写入图片文件");
        return false;
    }
    return true;
}

} // namespace ImageExporter
