#pragma once

#include <QMenu>

// 统一右键/弹出小菜单板：圆角白卡 + 圆角悬停项 + 柔和分隔线
class ContextMenu : public QMenu
{
    Q_OBJECT

public:
    explicit ContextMenu(QWidget *parent = nullptr);
};
