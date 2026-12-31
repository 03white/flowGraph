#pragma once

#include <QJsonObject>
#include <QString>

class Document;
class Page;

// .fg 文件读写：JSON 结构，QSaveFile 原子写入。
// v2 结构：
//   { format, version:2, activePage, pages:[ { name, setup:{...}, items:[...], connectors:[...] } ] }
// 兼容读取 v1（单页：根上的 page / items / connectors）。
namespace DocumentIO {

constexpr int kFormatVersion = 2;
const char *const kFormatName = "flowgraph";

QJsonObject pageToJson(const Page &page);
bool pageFromJson(const QJsonObject &object, Page *page, QString *error);

QJsonObject toJson(const Document &document);
bool fromJson(const QJsonObject &root, Document *document, QString *error);

bool save(const Document &document, const QString &path, QString *error);
bool load(const QString &path, Document *document, QString *error);

} // namespace DocumentIO
