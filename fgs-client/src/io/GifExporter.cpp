#include "GifExporter.h"

#include "core/Connector.h"
#include "core/Page.h"
#include "render/PageRenderer.h"

#include <QByteArray>
#include <QFile>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QSaveFile>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numeric>
#include <vector>

namespace GifExporter {

namespace {

const QColor kParticleColor(0x22, 0xC5, 0x5E);
constexpr int kPaletteBits = 8;
constexpr int kPaletteSize = 1 << kPaletteBits; // 256

// 与 Canvas 循环动画一致的粒子位置/大小：每帧按 phase 计算
QImage renderFrame(const Page &page, int scale, double phase)
{
    scale = std::max(1, scale);
    const int width = int(std::lround(page.size.width() * scale));
    const int height = int(std::lround(page.size.height() * scale));
    if (width <= 0 || height <= 0)
        return QImage();

    QImage image(width, height, QImage::Format_RGB32);
    if (image.isNull())
        return QImage();
    image.fill(Qt::white);

    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.scale(scale, scale);
    render::drawPage(painter, page, true);

    // 连接线粒子：实心绿色圆点，2 个错峰流动，两端渐入渐出
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    painter.setBrush(kParticleColor);
    for (int ci = 0; ci < page.connectors.size(); ++ci) {
        const Connector *connector = page.connectors.at(ci);
        if (!connector)
            continue;
        const QPainterPath routePath = connector->path(page);
        if (routePath.length() < 8.0)
            continue;
        const qreal stagger = std::fmod(double(ci) * 0.17, 1.0);
        const qreal radius = std::max(3.2, connector->style.lineWidth * 1.9);
        for (int k = 0; k < 2; ++k) {
            const qreal t = std::fmod(phase + stagger + qreal(k) * 0.5, 1.0);
            const qreal fade = qBound(0.0, std::min(t / 0.10, (1.0 - t) / 0.10), 1.0);
            if (fade <= 0.01)
                continue;
            const QPointF pt = routePath.pointAtPercent(0.03 + t * 0.94);
            painter.setOpacity(fade);
            painter.drawEllipse(pt, radius, radius);
        }
    }
    painter.end();
    return image;
}

// 收集全帧颜色直方图（15-bit RGB 分箱）
void accumulateHistogram(const QImage &image, std::vector<uint64_t> &counts,
                         std::vector<uint64_t> &sumR, std::vector<uint64_t> &sumG,
                         std::vector<uint64_t> &sumB)
{
    const int width = image.width();
    const int height = image.height();
    for (int y = 0; y < height; ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < width; ++x) {
            const QRgb c = line[x];
            const int r = qRed(c);
            const int g = qGreen(c);
            const int b = qBlue(c);
            const int key = ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3);
            ++counts[key];
            sumR[key] += uint64_t(r);
            sumG[key] += uint64_t(g);
            sumB[key] += uint64_t(b);
        }
    }
}

struct HistBin
{
    int key = 0;
    uint64_t count = 0;
    uint64_t sumR = 0;
    uint64_t sumG = 0;
    uint64_t sumB = 0;
};

struct ColorBox
{
    std::vector<int> bins;
    uint64_t count = 0;
    int maxRange = 0;
    int splitChannel = 0;
};

int channelOf(const HistBin &bin, int channel)
{
    if (channel == 0)
        return int(bin.sumR / std::max<uint64_t>(1, bin.count));
    if (channel == 1)
        return int(bin.sumG / std::max<uint64_t>(1, bin.count));
    return int(bin.sumB / std::max<uint64_t>(1, bin.count));
}

void refreshBoxStats(ColorBox &box, const std::vector<HistBin> &bins)
{
    box.count = 0;
    int minC[3] = {255, 255, 255};
    int maxC[3] = {0, 0, 0};
    for (int index : box.bins) {
        const HistBin &bin = bins.at(size_t(index));
        box.count += bin.count;
        for (int c = 0; c < 3; ++c) {
            const int v = channelOf(bin, c);
            minC[c] = std::min(minC[c], v);
            maxC[c] = std::max(maxC[c], v);
        }
    }
    int bestChannel = 0;
    int bestRange = -1;
    for (int c = 0; c < 3; ++c) {
        const int range = maxC[c] - minC[c];
        if (range > bestRange) {
            bestRange = range;
            bestChannel = c;
        }
    }
    box.maxRange = std::max(0, bestRange);
    box.splitChannel = bestChannel;
}

// 中位切分：把 15-bit 颜色分箱聚成最多 256 个调色板颜色
std::vector<QRgb> buildPalette(const std::vector<HistBin> &bins)
{
    std::vector<ColorBox> boxes;
    if (bins.empty())
        return {qRgb(255, 255, 255)};

    ColorBox root;
    root.bins.resize(bins.size());
    std::iota(root.bins.begin(), root.bins.end(), 0);
    refreshBoxStats(root, bins);
    boxes.push_back(std::move(root));

    while (int(boxes.size()) < kPaletteSize) {
        int bestIndex = -1;
        long long bestScore = -1;
        for (int i = 0; i < int(boxes.size()); ++i) {
            const ColorBox &box = boxes.at(size_t(i));
            if (box.bins.size() <= 1)
                continue;
            const long long score = static_cast<long long>(box.maxRange)
                                    * static_cast<long long>(box.count);
            if (score > bestScore) {
                bestScore = score;
                bestIndex = i;
            }
        }
        if (bestIndex < 0)
            break;

        ColorBox box = std::move(boxes.at(size_t(bestIndex)));
        boxes.erase(boxes.begin() + bestIndex);
        const int channel = box.splitChannel;
        std::sort(box.bins.begin(), box.bins.end(), [&](int a, int b) {
            const int va = channelOf(bins.at(size_t(a)), channel);
            const int vb = channelOf(bins.at(size_t(b)), channel);
            if (va != vb)
                return va < vb;
            return bins.at(size_t(a)).key < bins.at(size_t(b)).key;
        });
        const uint64_t half = std::max<uint64_t>(1, box.count / 2);
        uint64_t accumulated = 0;
        size_t splitAt = 0;
        for (size_t i = 0; i < box.bins.size(); ++i) {
            accumulated += bins.at(size_t(box.bins.at(i))).count;
            if (accumulated >= half) {
                splitAt = i + 1;
                break;
            }
        }
        if (splitAt == 0)
            splitAt = 1;
        if (splitAt >= box.bins.size())
            splitAt = box.bins.size() - 1;

        ColorBox left;
        ColorBox right;
        left.bins.assign(box.bins.begin(), box.bins.begin() + std::ptrdiff_t(splitAt));
        right.bins.assign(box.bins.begin() + std::ptrdiff_t(splitAt), box.bins.end());
        refreshBoxStats(left, bins);
        refreshBoxStats(right, bins);
        boxes.push_back(std::move(left));
        boxes.push_back(std::move(right));
    }

    std::vector<QRgb> palette;
    palette.reserve(kPaletteSize);
    for (const ColorBox &box : boxes) {
        uint64_t count = 0;
        uint64_t sr = 0;
        uint64_t sg = 0;
        uint64_t sb = 0;
        for (int index : box.bins) {
            const HistBin &bin = bins.at(size_t(index));
            count += bin.count;
            sr += bin.sumR;
            sg += bin.sumG;
            sb += bin.sumB;
        }
        if (count == 0) {
            palette.push_back(qRgb(0, 0, 0));
            continue;
        }
        const int r = int(std::lround(double(sr) / double(count)));
        const int g = int(std::lround(double(sg) / double(count)));
        const int b = int(std::lround(double(sb) / double(count)));
        palette.push_back(qRgb(std::clamp(r, 0, 255), std::clamp(g, 0, 255),
                               std::clamp(b, 0, 255)));
    }
    while (int(palette.size()) < kPaletteSize)
        palette.push_back(qRgb(0, 0, 0));
    return palette;
}

std::vector<uint8_t> buildLookup(const std::vector<QRgb> &palette)
{
    std::vector<uint8_t> lut(32768, 0);
    for (int key = 0; key < 32768; ++key) {
        const int r = ((key >> 10) & 0x1F) * 8 + 4;
        const int g = ((key >> 5) & 0x1F) * 8 + 4;
        const int b = (key & 0x1F) * 8 + 4;
        int best = 0;
        int bestDist = std::numeric_limits<int>::max();
        for (int i = 0; i < kPaletteSize; ++i) {
            const QRgb c = palette.at(size_t(i));
            const int dr = r - qRed(c);
            const int dg = g - qGreen(c);
            const int db = b - qBlue(c);
            const int dist = dr * dr + dg * dg + db * db;
            if (dist < bestDist) {
                bestDist = dist;
                best = i;
                if (dist == 0)
                    break;
            }
        }
        lut[size_t(key)] = uint8_t(best);
    }
    return lut;
}

// GIF LZW 编码（最小码长 8，clear=256, eoi=257）
void lzwEncode(const std::vector<uint8_t> &indices, std::vector<uint8_t> &out)
{
    constexpr int minCodeSize = kPaletteBits;
    constexpr int clearCode = 1 << minCodeSize; // 256
    constexpr int eoiCode = clearCode + 1;      // 257

    out.clear();
    if (indices.empty())
        return;

    std::vector<int> dict(4096 * 256, -1);
    int codeSize = minCodeSize + 1;
    int maxCode = (1 << codeSize) - 1;
    int nextCode = eoiCode + 1;

    uint32_t bitBuf = 0;
    int bitCount = 0;
    auto writeCode = [&](int code, int bits) {
        bitBuf |= (uint32_t(code) << bitCount);
        bitCount += bits;
        while (bitCount >= 8) {
            out.push_back(uint8_t(bitBuf & 0xFF));
            bitBuf >>= 8;
            bitCount -= 8;
        }
    };

    writeCode(clearCode, codeSize);
    int current = indices[0];
    for (size_t i = 1; i < indices.size(); ++i) {
        const int next = indices[i];
        const int key = (current << 8) | next;
        const int existing = dict[size_t(key)];
        if (existing >= 0) {
            current = existing;
            continue;
        }
        writeCode(current, codeSize);
        if (nextCode < 4096) {
            dict[size_t(key)] = nextCode++;
            if (nextCode > maxCode && codeSize < 12) {
                ++codeSize;
                maxCode = (1 << codeSize) - 1;
            }
        } else {
            writeCode(clearCode, codeSize);
            std::fill(dict.begin(), dict.end(), -1);
            nextCode = eoiCode + 1;
            codeSize = minCodeSize + 1;
            maxCode = (1 << codeSize) - 1;
        }
        current = next;
    }
    writeCode(current, codeSize);
    writeCode(eoiCode, codeSize);
    if (bitCount > 0)
        out.push_back(uint8_t(bitBuf & 0xFF));
}

} // namespace

bool exportGif(const Page &page, const QString &path, int scale, int frameCount,
               int frameDelayMs, QString *error)
{
    scale = std::max(1, scale);
    frameCount = std::max(1, frameCount);
    frameDelayMs = std::max(10, frameDelayMs);

    const int width = int(std::lround(page.size.width() * scale));
    const int height = int(std::lround(page.size.height() * scale));
    if (width <= 0 || height <= 0 || width > 65535 || height > 65535) {
        if (error)
            *error = QStringLiteral("页面尺寸无效，无法导出 GIF");
        return false;
    }

    // 第一遍：渲染全部帧并统计颜色直方图（不保留大图帧，控制内存）
    std::vector<uint64_t> counts(32768, 0);
    std::vector<uint64_t> sumR(32768, 0);
    std::vector<uint64_t> sumG(32768, 0);
    std::vector<uint64_t> sumB(32768, 0);
    for (int frame = 0; frame < frameCount; ++frame) {
        const double phase = double(frame) / double(frameCount);
        const QImage image = renderFrame(page, scale, phase);
        if (image.isNull()) {
            if (error)
                *error = QStringLiteral("页面尺寸无效或内存不足，无法渲染 GIF 帧");
            return false;
        }
        accumulateHistogram(image, counts, sumR, sumG, sumB);
    }

    std::vector<HistBin> bins;
    bins.reserve(4096);
    for (int key = 0; key < 32768; ++key) {
        if (counts[size_t(key)] == 0)
            continue;
        HistBin bin;
        bin.key = key;
        bin.count = counts[size_t(key)];
        bin.sumR = sumR[size_t(key)];
        bin.sumG = sumG[size_t(key)];
        bin.sumB = sumB[size_t(key)];
        bins.push_back(bin);
    }
    const std::vector<QRgb> palette = buildPalette(bins);
    const std::vector<uint8_t> lut = buildLookup(palette);

    QByteArray out;
    out.reserve(256 * 1024);
    auto putByte = [&](uint8_t value) { out.append(char(value)); };
    auto putWord = [&](uint16_t value) {
        out.append(char(value & 0xFF));
        out.append(char((value >> 8) & 0xFF));
    };

    out.append("GIF89a");
    putWord(uint16_t(width));
    putWord(uint16_t(height));
    putByte(0xF7); // 全局色表 256 色，8 位色彩分辨率
    putByte(0);    // 背景色索引
    putByte(0);    // 像素宽高比
    for (int i = 0; i < kPaletteSize; ++i) {
        const QRgb c = palette.at(size_t(i));
        putByte(uint8_t(qRed(c)));
        putByte(uint8_t(qGreen(c)));
        putByte(uint8_t(qBlue(c)));
    }

    // NETSCAPE2.0 无限循环扩展
    putByte(0x21);
    putByte(0xFF);
    putByte(0x0B);
    out.append("NETSCAPE2.0");
    putByte(0x03);
    putByte(0x01);
    putWord(0);
    putByte(0);

    const uint16_t delayCs = uint16_t(std::clamp(frameDelayMs / 10, 1, 65535));
    std::vector<uint8_t> indices(size_t(width) * size_t(height));
    std::vector<uint8_t> compressed;

    for (int frame = 0; frame < frameCount; ++frame) {
        const double phase = double(frame) / double(frameCount);
        const QImage image = renderFrame(page, scale, phase);
        if (image.isNull()) {
            if (error)
                *error = QStringLiteral("渲染 GIF 帧失败");
            return false;
        }
        for (int y = 0; y < height; ++y) {
            const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
            uint8_t *dst = indices.data() + size_t(y) * size_t(width);
            for (int x = 0; x < width; ++x) {
                const QRgb c = line[x];
                const int key = ((qRed(c) >> 3) << 10) | ((qGreen(c) >> 3) << 5)
                                | (qBlue(c) >> 3);
                dst[x] = lut[size_t(key)];
            }
        }

        // 图形控制扩展：处置方式 2（恢复背景），帧延时
        putByte(0x21);
        putByte(0xF9);
        putByte(0x04);
        putByte(0x08);
        putWord(delayCs);
        putByte(0); // 透明色索引（未使用）
        putByte(0);

        // 图像描述符（全屏）
        putByte(0x2C);
        putWord(0);
        putWord(0);
        putWord(uint16_t(width));
        putWord(uint16_t(height));
        putByte(0);

        lzwEncode(indices, compressed);
        putByte(8); // LZW 最小码长
        size_t pos = 0;
        while (pos < compressed.size()) {
            const size_t chunk = std::min<size_t>(255, compressed.size() - pos);
            putByte(uint8_t(chunk));
            out.append(reinterpret_cast<const char *>(compressed.data() + pos), int(chunk));
            pos += chunk;
        }
        putByte(0);
    }
    putByte(0x3B); // 文件结束

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = QStringLiteral("无法写入 GIF 文件");
        return false;
    }
    if (file.write(out) != out.size() || !file.commit()) {
        if (error)
            *error = QStringLiteral("写入 GIF 文件失败");
        return false;
    }
    return true;
}

} // namespace GifExporter
