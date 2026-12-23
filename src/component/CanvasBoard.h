#pragma once

#include <QWidget>

class QVBoxLayout;

// 画板容器：包裹画布与页面页签，提供统一的圆角边框与圆角裁剪遮罩。
class CanvasBoard : public QWidget
{
    Q_OBJECT

public:
    explicit CanvasBoard(QWidget *parent = nullptr);

    QVBoxLayout *contentLayout() const { return m_layout; }

protected:
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    QVBoxLayout *m_layout = nullptr;
    QWidget *m_overlay = nullptr;
};
