@echo off
rem Windows 构建与部署脚本（基于 CMakePresets.json）
rem 用法：set QT_DIR=C:\Qt\6.8.0\msvc2022_64 && scripts\build_windows.bat [build-preset]
rem   默认 build-preset：windows-msvc-vs2022-release
rem   可选：windows-msvc-vs2026-release、windows-msvc-ninja-release（需在 Developer PowerShell 中运行）
setlocal
if "%QT_DIR%"=="" if not "%QT_ROOT_DIR%"=="" set QT_DIR=%QT_ROOT_DIR%
if "%QT_DIR%"=="" (
  echo 请先设置 QT_DIR 环境变量，例如 C:\Qt\6.8.0\msvc2022_64
  exit /b 1
)

set BUILD_PRESET=%~1
if "%BUILD_PRESET%"=="" set BUILD_PRESET=windows-msvc-vs2022-release

set CONFIGURE_PRESET=%BUILD_PRESET%
set CONFIG=Release
if "%BUILD_PRESET:~-8%"=="-release" set CONFIGURE_PRESET=%BUILD_PRESET:~0,-8%
if "%BUILD_PRESET:~-6%"=="-debug" (
  set CONFIGURE_PRESET=%BUILD_PRESET:~0,-6%
  set CONFIG=Debug
)

cmake --preset "%CONFIGURE_PRESET%"
if errorlevel 1 exit /b 1
cmake --build --preset "%BUILD_PRESET%"
if errorlevel 1 exit /b 1

set BUILD_DIR=build\%CONFIGURE_PRESET%
if not exist build\deploy mkdir build\deploy
copy /Y "%BUILD_DIR%\%CONFIG%\FlowGraph.exe" build\deploy\ >nul

"%QT_DIR%\bin\windeployqt.exe" --release --no-translations --compiler-runtime ^
    --dir build\deploy build\deploy\FlowGraph.exe
if errorlevel 1 exit /b 1

echo 构建部署完成：build\deploy\FlowGraph.exe（preset：%BUILD_PRESET%）
echo 如需打安装包，请在已安装 Inno Setup 6 的环境执行：
echo   "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" installer\windows\FlowGraph.iss
