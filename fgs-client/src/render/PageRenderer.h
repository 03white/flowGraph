#pragma once

class Page;
class QPainter;

// 导出与打印共用的页面绘制：不含网格、选区、控制点等编辑器元素。
namespace render {

void drawPage(QPainter &painter, const Page &page, bool withBackground = true);

} // namespace render
