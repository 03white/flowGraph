#pragma once

#include <QString>

class Page;

// 手写 SVG 导出（不依赖 QtSvg）：
// 图形/连接线用原生 SVG 元素表达，同时在 <desc> 里嵌入完整 JSON，
// 再次打开本软件导出的 SVG 时可无损还原为可编辑文档。
namespace SvgExporter {

bool exportSvg(const Page &page, const QString &path, QString *error);

} // namespace SvgExporter
