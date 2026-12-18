#!/usr/bin/env bash
# macOS 构建脚本：使用 vcpkg 静态 Qt 6（无需 macdeployqt，产物自带 Qt）
set -euo pipefail
cd "$(dirname "$0")/.."

VCPKG_ROOT="${VCPKG_ROOT:-$HOME/vcpkg}"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" \
      -DVCPKG_TARGET_TRIPLET=arm64-osx
cmake --build build -j
echo "构建完成：build/FlowGraph.app"
