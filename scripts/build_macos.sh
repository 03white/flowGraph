#!/usr/bin/env bash
# macOS 构建脚本：使用 vcpkg 静态 Qt 6（CMakePresets: macos-clang-vcpkg-release）
# 用法：scripts/build_macos.sh [build-preset]
set -euo pipefail
cd "$(dirname "$0")/.."

PRESET="${1:-macos-clang-vcpkg-release}"
CONFIGURE_PRESET="${PRESET%-release}"
CONFIGURE_PRESET="${CONFIGURE_PRESET%-debug}"

export VCPKG_ROOT="${VCPKG_ROOT:-$HOME/vcpkg}"
cmake --preset "$CONFIGURE_PRESET"
cmake --build --preset "$PRESET" -j
echo "构建完成：build/$CONFIGURE_PRESET/Release/FlowGraph.app"
