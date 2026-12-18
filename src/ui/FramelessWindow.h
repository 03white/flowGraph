#pragma once

#include <QMainWindow>

class QLabel;

// 平台差异窗口外壳：
//   Windows：无边框 + 自绘标题栏，拖动与缩放交给系统（HTCAPTION / HT*）
//   macOS  ：保留原生标题栏与红绿灯按钮（需求约定不全自绘）
class FramelessWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit FramelessWindow(QWidget *parent = nullptr);

protected:
#ifdef Q_OS_WIN
    bool nativeEvent(const QByteArray &eventType, void *message, qintptr *result) override;
    void changeEvent(QEvent *event) override;
#endif

private:
#ifdef Q_OS_WIN
    void buildTitleBar();
    QWidget *m_titleBar = nullptr;
    QLabel *m_titleLabel = nullptr;
#endif
};
