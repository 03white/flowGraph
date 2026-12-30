#!/usr/bin/env bash
# macOS (Apple Silicon / arm64) 打包脚本：构建 .app -> ad-hoc 签名 -> DMG
# 用法：
#   scripts/package_macos.sh                           # 重新构建并打包（默认 macos-clang-vcpkg-release）
#   scripts/package_macos.sh --preset macos-clang-ninja-release # 指定 build preset
#   scripts/package_macos.sh --skip-build              # 使用已有构建产物打包
set -euo pipefail
cd "$(dirname "$0")/.."

PRESET="macos-clang-vcpkg-release"
SKIP_BUILD=0
while [[ $# -gt 0 ]]; do
  case "$1" in
    --skip-build) SKIP_BUILD=1 ;;
    --preset) shift; PRESET="${1:?--preset 需要 preset 名称}" ;;
    *) echo "未知参数：$1" >&2; exit 2 ;;
  esac
  shift
done
CONFIGURE_PRESET="${PRESET%-release}"
CONFIGURE_PRESET="${CONFIGURE_PRESET%-debug}"

VERSION="$(sed -n 's/^project(FGS VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt | head -1)"
VERSION="${VERSION:-1.6.0}"
APP="build/${CONFIGURE_PRESET}/Release/FGS.app"
DMG="dist/FGS-${VERSION}-macOS-arm64.dmg"
STAGE="dist/dmg_stage"

if [[ "$SKIP_BUILD" -ne 1 ]]; then
  scripts/build_macos.sh "$PRESET"
fi

if [[ ! -d "$APP" ]]; then
  echo "错误：未找到 $APP，请先执行 scripts/build_macos.sh $PRESET" >&2
  exit 1
fi

# 1. 架构检查：本期只发布 Apple Silicon
ARCHS="$(lipo -archs "$APP/Contents/MacOS/FGS")"
echo "检测到架构：$ARCHS"
if [[ "$ARCHS" != "arm64" ]]; then
  echo "错误：本期只发布 Apple Silicon (arm64)，当前二进制架构为 $ARCHS" >&2
  exit 1
fi

# 1.5 动态 Qt 部署（官方 Qt / CI 构建时使用；本地 vcpkg 静态构建自动跳过）
DEPLOYQT=""
if [[ -n "${QT_ROOT_DIR:-}" && -x "${QT_ROOT_DIR}/bin/macdeployqt" ]]; then
  DEPLOYQT="${QT_ROOT_DIR}/bin/macdeployqt"
elif [[ -n "${QT_DIR:-}" && -x "${QT_DIR}/bin/macdeployqt" ]]; then
  DEPLOYQT="${QT_DIR}/bin/macdeployqt"
elif command -v macdeployqt >/dev/null 2>&1; then
  DEPLOYQT="$(command -v macdeployqt)"
fi
# 动态 Qt 可能以 @rpath/Qt* 或 Homebrew 绝对路径（/opt/homebrew/opt/qt*/...）链接
if [[ -n "$DEPLOYQT" ]] && otool -L "$APP/Contents/MacOS/FGS" | grep -Eq "(@rpath/Qt|/Qt[A-Za-z0-9]+\.framework/)"; then
  echo "检测到动态 Qt，执行 macdeployqt..."
  "$DEPLOYQT" "$APP" -always-overwrite
else
  echo "静态 Qt 或未检测到动态 Qt，跳过 macdeployqt"
fi

# 2. 确保图标与版本信息完整
mkdir -p "$APP/Contents/Resources"
if [[ ! -f "$APP/Contents/Resources/FGS.icns" ]]; then
  cp resources/icons/app/FGS.icns "$APP/Contents/Resources/FGS.icns"
fi
/usr/libexec/PlistBuddy -c "Set :CFBundleShortVersionString ${VERSION}" \
  "$APP/Contents/Info.plist" >/dev/null 2>&1 || true
/usr/libexec/PlistBuddy -c "Set :CFBundleVersion ${VERSION}" \
  "$APP/Contents/Info.plist" >/dev/null 2>&1 || true
/usr/libexec/PlistBuddy -c "Set :CFBundleIconFile FGS" \
  "$APP/Contents/Info.plist" >/dev/null 2>&1 || true

# 3. ad-hoc 签名（无 Apple Developer ID）
codesign --force --deep --sign - "$APP"
codesign --verify --deep --strict "$APP"
echo "ad-hoc 签名校验通过"

# 4. 制作 DMG（拖拽安装布局）
rm -rf "$STAGE" "$DMG"
mkdir -p "$STAGE" dist
cp -R "$APP" "$STAGE/"
ln -s /Applications "$STAGE/Applications"
cat > "$STAGE/安装说明.txt" <<EOF
FGS ${VERSION}（macOS Apple Silicon）

1. 将 FGS 拖动到 Applications 文件夹完成安装。
2. 首次打开若提示“无法验证开发者”：
   - 右键点击 FGS -> 打开 -> 打开；
   - 或前往“系统设置 -> 隐私与安全性”点击“仍要打开”。
3. 仅支持 Apple Silicon（M 系列芯片），macOS 11 及以上。
EOF

hdiutil create -volname "FGS ${VERSION}" -srcfolder "$STAGE" \
  -ov -format UDZO "$DMG" >/dev/null
hdiutil verify "$DMG" >/dev/null
rm -rf "$STAGE"

# 5. 生成校验值
( cd dist && shasum -a 256 "$(basename "$DMG")" > SHA256SUMS.txt )

echo "打包完成：$DMG"
cat dist/SHA256SUMS.txt
