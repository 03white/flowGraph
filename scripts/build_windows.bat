@echo off
rem Windows 构建与部署脚本：使用 Qt 官方安装包（MSVC 2022 x64）
rem 用法：set QT_DIR=C:\Qt\6.8.0\msvc2022_64 && scripts\build_windows.bat
setlocal
if "%QT_DIR%"=="" (
  echo 请先设置 QT_DIR 环境变量，例如 C:\Qt\6.8.0\msvc2022_64
  exit /b 1
)

cmake -S . -B build -G "Visual Studio 17 2022" -A x64 ^
      -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="%QT_DIR%"
if errorlevel 1 exit /b 1
cmake --build build --config Release
if errorlevel 1 exit /b 1

if not exist build\deploy mkdir build\deploy
copy /Y build\Release\FlowGraph.exe build\deploy\ >nul

"%QT_DIR%\bin\windeployqt.exe" --release --no-translations --compiler-runtime ^
    --dir build\deploy build\deploy\FlowGraph.exe
if errorlevel 1 exit /b 1

echo 构建部署完成：build\deploy\FlowGraph.exe
echo 如需打安装包，请用 Inno Setup 打开 installer\windows\FlowGraph.iss 并编译，
echo 或在已安装 Inno Setup 6 的环境执行：
echo   "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" installer\windows\FlowGraph.iss
