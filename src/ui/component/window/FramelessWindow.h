#pragma once

#include <QMainWindow>
#include <QPoint>

class QShowEvent;

class QLabel;
#ifdef Q_OS_WIN
class TitleBarButton;
#endif

// 平台差异窗口外壳：
//   Windows：无边框 + 自绘标题栏，标题栏拖动走 Qt 原生移动，边缘缩放走系统 HT*
//   macOS  ：保留原生标题栏与红绿灯按钮（需求约定不全自绘）
class FramelessWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit FramelessWindow(QWidget *parent = nullptr);
    // 在自绘标题栏中嵌入自定义内容（如多文档标签条）；macOS 原生标题栏为空实现
    void setTitleBarContent(QWidget *widget);
    // 登录页等无文档标签场景：Windows 标题栏显示窗口标题文字，macOS 为空实现
    void setTitleBarLabelVisible(bool visible);

protected:
    void showEvent(QShowEvent *event) override;
#ifdef Q_OS_WIN
    bool nativeEvent(const QByteArray &eventType, void *message, qintptr *result) override;
    void changeEvent(QEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;
#elif defined(Q_OS_MACOS)
    bool eventFilter(QObject *watched, QEvent *event) override;
#endif

private:
#ifdef Q_OS_MACOS
    bool m_macTitleConfigured = false;
#endif
#ifdef Q_OS_WIN
    void buildTitleBar();
    QWidget *m_titleBar = nullptr;
    QLabel *m_titleLabel = nullptr;
    QWidget *m_titleContentArea = nullptr;
    TitleBarButton *m_maxButton = nullptr;
    bool m_draggingByTitleBar = false;
    QPoint m_dragOffset;
#endif
};
