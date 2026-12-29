#pragma once

#include <QString>

class Page;

// 动图导出：把画布的循环动画渲染为无限循环的 GIF89a。
// 每帧绘制页面内容 + 连接线上沿起点→终点流动的实心绿色粒子，
// 不依赖外部库（内置中位切分调色板与 GIF LZW 编码）。
namespace GifExporter {

bool exportGif(const Page &page, const QString &path, int scale = 1,
               int frameCount = 30, int frameDelayMs = 60, QString *error = nullptr);

} // namespace GifExporter
