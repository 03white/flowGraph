#pragma once

#include <QImage>
#include <QObject>
#include <QString>

class Document;
class Page;

// 文档控制器：文件读写与导出业务，不依赖 Qt Widgets。
class DocumentController : public QObject
{
    Q_OBJECT

public:
    explicit DocumentController(QObject *parent = nullptr);

    bool loadDocument(Document &document, const QString &path, QString *error = nullptr) const;
    bool loadSvg(Page &page, const QString &path, QString *error = nullptr) const;
    bool saveDocument(const Document &document, const QString &path,
                      QString *error = nullptr) const;

    QString suggestedExportPath(const QString &currentFilePath, const QString &extension) const;

    bool exportPng(const Page &page, const QString &path, int scale, bool withBackground,
                   QString *error = nullptr) const;
    bool exportPngAllPages(const Document &document, const QString &basePath, int scale,
                           bool withBackground, int *exportedCount = nullptr,
                           QString *error = nullptr) const;
    bool exportPngLong(const Document &document, const QString &path, int scale,
                       bool withBackground, QString *error = nullptr) const;
    // pageIndex < 0 导出全部页面，否则只导出指定页
    bool exportPdf(const Document &document, const QString &path, int pageIndex,
                   QString *error = nullptr) const;
    bool exportSvg(const Page &page, const QString &path, QString *error = nullptr) const;
    bool exportGif(const Page &page, const QString &path, int scale,
                   QString *error = nullptr) const;
    QImage renderPageImage(const Page &page, int scale = 2, bool withBackground = true) const;
};
