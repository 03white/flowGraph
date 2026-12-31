#pragma once

#include <QLineEdit>

// 带放大镜图标的搜索框（自绘图标，样式仍由样式表控制边框）
class SearchBox : public QLineEdit
{
    Q_OBJECT

public:
    explicit SearchBox(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;
};
