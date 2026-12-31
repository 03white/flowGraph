#pragma once

class QApplication;
class MainWindow;

namespace cli {

// 统一两平台启动字体与基础样式
void applyPlatformUiFont(QApplication &app);
// 安装 macOS 访达文件打开事件转发
void installFileOpenHandler(QApplication &app, MainWindow &window);
// 运行 --selftest 交互自测，返回是否全部通过
bool runSelfTest(MainWindow &window);

} // namespace cli
