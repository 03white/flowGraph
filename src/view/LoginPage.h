#pragma once

#include <QWidget>

class QAction;
class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;

// 登录页：左侧品牌/介绍区 + 右侧登录表单卡片。
// 当前版本仅实现登录界面与基础输入校验，不接入真实鉴权/网络请求。
class LoginPage : public QWidget
{
    Q_OBJECT

public:
    explicit LoginPage(QWidget *parent = nullptr);

    QString username() const;
    void resetForShow();

signals:
    void loginSucceeded(const QString &username);

protected:
    void showEvent(QShowEvent *event) override;

private:
    void attemptLogin();
    void showError(const QString &message);
    void clearError();
    void togglePasswordVisibility();

    QLineEdit *m_userEdit = nullptr;
    QLineEdit *m_passwordEdit = nullptr;
    QCheckBox *m_remember = nullptr;
    QLabel *m_error = nullptr;
    QAction *m_eyeAction = nullptr;
    QPushButton *m_loginButton = nullptr;
    bool m_passwordVisible = false;
};
