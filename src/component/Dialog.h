#pragma once

#include <QDialog>
#include <QPoint>
#include <QString>

class QHBoxLayout;
class QLabel;
class QPushButton;
class QVBoxLayout;
class QWidget;

// 统一对话框组件：圆角卡片 + 投影 + 可拖动标题栏 + 统一主次按钮与输入控件样式
class Dialog : public QDialog
{
    Q_OBJECT

public:
    enum class ButtonRole { Primary, Secondary };
    enum class IconType { None, Info, Warning, Error, Question, Success };
    enum class SaveChoice { Save, Discard, Cancel };

    explicit Dialog(QWidget *parent = nullptr);

    void setTitle(const QString &title);
    void setIconType(IconType type);
    void setMessage(const QString &text);
    QVBoxLayout *contentLayout() const { return m_contentLayout; }
    QPushButton *addButton(const QString &text, ButtonRole role = ButtonRole::Secondary,
                           bool autoConnect = true);

    static void info(QWidget *parent, const QString &title, const QString &text);
    static void success(QWidget *parent, const QString &title, const QString &text);
    static void warning(QWidget *parent, const QString &title, const QString &text);
    static void error(QWidget *parent, const QString &title, const QString &text);
    static bool confirm(QWidget *parent, const QString &title, const QString &text,
                        const QString &confirmText = QString(),
                        const QString &cancelText = QString());
    static SaveChoice askSave(QWidget *parent, const QString &title, const QString &text,
                              const QString &saveText = QString(),
                              const QString &discardText = QString(),
                              const QString &cancelText = QString());
    static QString inputText(QWidget *parent, const QString &title, const QString &label,
                             const QString &defaultText, bool *ok, bool password = false);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    void applyIcon(IconType type);
    static void showMessage(QWidget *parent, const QString &title, const QString &text,
                            IconType type);

    QWidget *m_titleBar = nullptr;
    QLabel *m_titleLabel = nullptr;
    QWidget *m_messageRow = nullptr;
    QLabel *m_iconBadge = nullptr;
    QLabel *m_messageLabel = nullptr;
    QVBoxLayout *m_contentLayout = nullptr;
    QHBoxLayout *m_buttonLayout = nullptr;
    bool m_dragging = false;
    QPoint m_dragOffset;
    bool m_centered = false;
};
