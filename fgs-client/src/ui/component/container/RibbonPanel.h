#pragma once

#include <QWidget>

class QHBoxLayout;

// 白色圆角工具栏卡片：内部按"组"横向排列，组之间画浅色分隔线。
// 卡片四周留出内边距用于绘制投影，因此高度需要按 kShadowPad 加高。
class RibbonPanel : public QWidget
{
    Q_OBJECT

public:
    explicit RibbonPanel(QWidget *parent = nullptr);

    void addWidget(QWidget *widget);
    void addSeparator();
    void addStretch();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QHBoxLayout *m_layout = nullptr;
};
