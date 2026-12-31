#pragma once

#include <QColor>

// 客户端主题常量：颜色、通用尺寸统一在此维护，避免散落在各组件中。
namespace theme {

inline const QColor kPrimary(0x36, 0x68, 0xD8);
inline const QColor kText(0x1F, 0x23, 0x29);
inline const QColor kTextSecondary(0x4E, 0x59, 0x69);
inline const QColor kBorder(0xE5, 0xE6, 0xEB);
inline const QColor kCanvasBackground(230, 230, 230);
inline const QColor kSurface(0xFF, 0xFF, 0xFF);

inline constexpr int kPaddingSm = 8;
inline constexpr int kPaddingMd = 12;
inline constexpr int kPaddingLg = 16;
inline constexpr int kRadiusSm = 6;
inline constexpr int kRadiusMd = 8;

} // namespace theme
