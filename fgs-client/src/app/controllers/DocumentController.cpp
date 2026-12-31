#include "app/controllers/DocumentController.h"

#include "core/Document.h"
#include "core/Page.h"
#include "io/DocumentIO.h"
#include "io/GifExporter.h"
#include "io/ImageExporter.h"
#include "io/PdfExporter.h"
#include "io/SvgExporter.h"
#include "io/SvgImporter.h"

#include <QFileInfo>

DocumentController::DocumentController(QObject *parent)
    : QObject(parent)
{
}

bool DocumentController::loadDocument(Document &document, const QString &path,
                                      QString *error) const
{
    return DocumentIO::load(path, &document, error);
}

bool DocumentController::loadSvg(Page &page, const QString &path, QString *error) const
{
    return SvgImporter::load(path, &page, error);
}

bool DocumentController::saveDocument(const Document &document, const QString &path,
                                      QString *error) const
{
    return DocumentIO::save(document, path, error);
}

QString DocumentController::suggestedExportPath(const QString &currentFilePath,
                                               const QString &extension) const
{
    if (currentFilePath.isEmpty())
        return QStringLiteral("未命名.%1").arg(extension);
    const QFileInfo info(currentFilePath);
    return info.absolutePath() + QStringLiteral("/") + info.completeBaseName()
           + QStringLiteral(".") + extension;
}

bool DocumentController::exportPng(const Page &page, const QString &path, int scale,
                                   bool withBackground, QString *error) const
{
    return ImageExporter::exportPng(page, path, scale, withBackground, error);
}

bool DocumentController::exportPngAllPages(const Document &document, const QString &basePath,
                                           int scale, bool withBackground,
                                           int *exportedCount, QString *error) const
{
    const QFileInfo info(basePath);
    int count = 0;
    for (int i = 0; i < document.pageCount(); ++i) {
        const Page *page = document.page(i);
        if (!page)
            continue;
        const QString pagePath = info.absolutePath() + QLatin1Char('/')
                                 + info.completeBaseName()
                                 + QStringLiteral("_第%1页.png").arg(i + 1);
        if (!ImageExporter::exportPng(*page, pagePath, scale, withBackground, error))
            return false;
        ++count;
    }
    if (exportedCount)
        *exportedCount = count;
    return true;
}

bool DocumentController::exportPngLong(const Document &document, const QString &path, int scale,
                                       bool withBackground, QString *error) const
{
    return ImageExporter::exportPngLong(document, path, scale, withBackground, error);
}

bool DocumentController::exportPdf(const Document &document, const QString &path, int pageIndex,
                                   QString *error) const
{
    return PdfExporter::exportPdf(document, path, error, pageIndex);
}

bool DocumentController::exportSvg(const Page &page, const QString &path, QString *error) const
{
    return SvgExporter::exportSvg(page, path, error);
}

bool DocumentController::exportGif(const Page &page, const QString &path, int scale,
                                   QString *error) const
{
    return GifExporter::exportGif(page, path, scale, 30, 60, error);
}

QImage DocumentController::renderPageImage(const Page &page, int scale,
                                           bool withBackground) const
{
    return ImageExporter::renderPage(page, scale, withBackground);
}
