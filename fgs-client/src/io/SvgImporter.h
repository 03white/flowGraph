#pragma once

#include <QString>

class Page;

// SVG 导入：
// 1) 本软件导出的 SVG：读取 <desc> 中内嵌的 JSON，无损还原为可编辑文档
// 2) 外部 SVG：尽力解析 rect / circle / ellipse / line / text 基本元素
namespace SvgImporter {

bool load(const QString &path, Page *page, QString *error);

} // namespace SvgImporter
