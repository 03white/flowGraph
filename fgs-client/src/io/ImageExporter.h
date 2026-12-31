#pragma once

#include <QImage>
#include <QString>

class Page;
class Document;

namespace ImageExporter {

bool exportPng(const Page &page, const QString &path, int scale, bool withBackground,
               QString *error = nullptr);

// 将全部页面纵向合并为一张长图
bool exportPngLong(const Document &document, const QString &path, int scale,
                   bool withBackground, QString *error = nullptr);

// 渲染单页为位图（用于复制为图片）
QImage renderPage(const Page &page, int scale, bool withBackground);

} // namespace ImageExporter
