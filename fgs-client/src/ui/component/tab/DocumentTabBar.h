#pragma once

#include <QWidget>

class QHBoxLayout;
class QIcon;
class QPaintEvent;
class QPropertyAnimation;
class QResizeEvent;
class QTabBar;
class QToolButton;

// 文档标签条：承载多文档标签 + 「＋ 新建流程图 ▾」菜单按钮；
// Windows 内嵌自绘标题栏，macOS 置于内容区顶部
class DocumentTabBar : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(int leftMargin READ leftMargin WRITE setLeftMargin)

public:
    explicit DocumentTabBar(QWidget *parent = nullptr);

    void addTab(const QString &title);
    void insertTab(int index, const QString &title);
    void removeTab(int index);
    void setCurrentIndex(int index);
    int currentIndex() const;
    int count() const;
    void setTabLabel(int index, const QString &title, const QString &tooltip);
    void setTabIcon(int index, const QIcon &icon);
    void setTabClosable(int index, bool closable);
    int leftMargin() const { return m_leftMargin; }
    void setLeftMargin(int margin);
    // macOS 全屏时红绿灯隐藏，首标签左移填补空白；退出全屏时让回位置（带动画）
    void setFirstTabInset(int margin, bool animate);

signals:
    void currentChanged(int index);
    void addRequested();
    void closeRequested(int index);
    void tabMoveRequested(int from, int to);
    void contextMenuRequested(int index, const QPoint &globalPos);
    void newBlankRequested(const QString &preset);
    void newTemplateRequested(int index);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void installCloseButton(int index);
    void syncTabsWidth();

    QHBoxLayout *m_layout = nullptr;
    QPropertyAnimation *m_leftMarginAnim = nullptr;
    int m_leftMargin = 8;
    QTabBar *m_tabs = nullptr;
    QToolButton *m_addButton = nullptr;
    int m_hoverIndex = -1;
    bool m_addHover = false;
};
