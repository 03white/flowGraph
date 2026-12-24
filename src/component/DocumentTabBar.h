#pragma once

#include <QWidget>

class QIcon;
class QPaintEvent;
class QTabBar;
class QToolButton;

// 文档标签条：承载多文档标签 + 「＋ 新建流程图 ▾」菜单按钮；
// Windows 内嵌自绘标题栏，macOS 置于内容区顶部
class DocumentTabBar : public QWidget
{
    Q_OBJECT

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

private:
    void installCloseButton(int index);

    QTabBar *m_tabs = nullptr;
    QToolButton *m_addButton = nullptr;
    int m_hoverIndex = -1;
    bool m_addHover = false;
};
