#pragma once

#include <QAbstractButton>
#include <QFont>
#include <QIcon>
#include <QList>
#include <QString>
#include <QVariant>

class QAction;
class QMenu;
class QPropertyAnimation;

// 工具栏下拉按钮：左侧图标 / 文字 + 右侧下拉指示器。
// 菜单展开时指示器旋转 180°（带缓动动画），可直观表示内容列表的展开状态。
// 菜单选择同步（syncSelection=true）时，按钮的图标与文字会跟随选中项更新。
class DropdownButton : public QAbstractButton
{
    Q_OBJECT
    Q_PROPERTY(qreal indicatorAngle READ indicatorAngle WRITE setIndicatorAngle)

public:
    explicit DropdownButton(QWidget *parent = nullptr);

    // 使用 SVG 图标（按正常/悬停/展开/禁用状态自动着色）
    void setIconName(const QString &name, int size = 16);
    // 使用位图 / QIcon 图标（如线宽、线型等动态图标）
    void setIcon(const QIcon &icon);
    void setLabel(const QString &label);
    // 仅显示图标 + 指示器（不显示文字，选中项也不替换文字）
    void setIconOnly(bool iconOnly);
    // 选中项是否把菜单文字同步为按钮标签；false 保留 setLabel() 设定的语义标签（如“线条宽度”）
    void setSelectionUpdatesLabel(bool update);

    // 绑定下拉菜单；syncSelection 为 true 时菜单动作的图标/文字会同步到按钮
    void setMenu(QMenu *menu, bool syncSelection = true);
    QMenu *menu() const { return m_menu; }

    void setCurrentIndex(int index);
    int currentIndex() const { return m_currentIndex; }
    int count() const;
    QString itemText(int index) const;
    QVariant itemData(int index) const;
    int findText(const QString &text) const;
    QString currentText() const;
    QVariant currentData() const;
    bool isOpen() const { return m_open; }
    void popupMenu();

    qreal indicatorAngle() const { return m_indicatorAngle; }
    void setIndicatorAngle(qreal angle);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

signals:
    void currentIndexChanged(int index);

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    void setOpen(bool open);
    int iconWidth() const;
    QList<QAction *> actionable() const;

    QString m_iconName;
    QIcon m_icon;
    QIcon m_activeIcon;
    int m_iconSize = 16;
    QString m_label;
    QFont m_labelFont;
    bool m_iconOnly = false;
    bool m_updateLabel = true;
    bool m_hover = false;
    bool m_open = false;
    bool m_syncSelection = true;
    int m_currentIndex = -1;
    QMenu *m_menu = nullptr;
    qreal m_indicatorAngle = 0.0;
    QPropertyAnimation *m_angleAnim = nullptr;
};
