#pragma once

#include <QString>

class Document;

namespace PdfExporter {

// pageIndex < 0 导出全部页面；否则只导出指定页面
bool exportPdf(const Document &document, const QString &path, QString *error = nullptr,
               int pageIndex = -1);

} // namespace PdfExporter
