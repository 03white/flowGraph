#pragma once

#include <functional>

class QWidget;

// macOS 原生全屏通知监听：进入全屏动画结束 / 退出全屏动画开始前触发回调，
// 用于让文档标签及时让出/填补原生红绿灯空间，避免与标题按钮重叠。
class MacWindowObserver
{
public:
    MacWindowObserver(QWidget *window,
                      std::function<void()> onDidEnterFullScreen,
                      std::function<void()> onWillExitFullScreen);
    ~MacWindowObserver();

    MacWindowObserver(const MacWindowObserver &) = delete;
    MacWindowObserver &operator=(const MacWindowObserver &) = delete;

private:
    struct Impl;
    Impl *m_impl = nullptr;
};
