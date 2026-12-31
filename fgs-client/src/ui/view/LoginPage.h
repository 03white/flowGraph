#pragma once

#include "service/auth/AuthTypes.h"

#include <QWidget>

class QAction;
class QButtonGroup;
class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QTimer;

// 登录页：左侧流程图动画展示区 + 右侧登录卡片（账号密码 / 邮箱 / 扫码 / 微信QQ 四种方式）。
// 邮箱验证码登录通过信号交给 MainWindow 与 AuthService 处理；其余方式为占位提示。
class LoginPage : public QWidget
{
    Q_OBJECT

public:
    explicit LoginPage(QWidget *parent = nullptr);

    QString username() const;
    void resetForShow();

signals:
    // 兼容保留：页面内部不再通过假账号或假验证码发出该信号
    void loginSucceeded(const QString &username);
    void rememberAccountRequested(bool remember, const QString &username);
    void emailCodeRequested(const EmailCodeRequest &request);
    void emailLoginRequested(const LoginEmailRequest &request);

public slots:
    void onEmailCodeSent(const EmailCodeResult &result);
    void onEmailCodeFailed(const QString &message);
    void onLoginFailed(const QString &message);
    void setEmailBusy(bool busy);
    void setRememberedAccount(const QString &username, bool remember);

protected:
    void showEvent(QShowEvent *event) override;

private:
    void buildAccountPage(QWidget *page);
    void buildEmailPage(QWidget *page);
    void buildQrPage(QWidget *page);
    void buildThirdPartyPage(QWidget *page);
    void setMethod(int index);
    void attemptAccountLogin();
    void attemptEmailLogin();
    void requestEmailCode();
    void showAccountError(const QString &message);
    void showEmailError(const QString &message);
    void clearErrors();
    void updateEmailButtons();
    void togglePasswordVisibility();

    QLineEdit *m_userEdit = nullptr;
    QLineEdit *m_passwordEdit = nullptr;
    QLineEdit *m_emailEdit = nullptr;
    QLineEdit *m_codeEdit = nullptr;
    QCheckBox *m_remember = nullptr;
    QLabel *m_accountError = nullptr;
    QLabel *m_emailError = nullptr;
    QLabel *m_emailInfo = nullptr;
    QAction *m_eyeAction = nullptr;
    QPushButton *m_loginButton = nullptr;
    QPushButton *m_emailLoginButton = nullptr;
    QPushButton *m_codeButton = nullptr;
    QStackedWidget *m_methodStack = nullptr;
    QButtonGroup *m_methodGroup = nullptr;
    QWidget *m_qrView = nullptr;
    QTimer *m_codeTimer = nullptr;
    int m_codeCountdown = 0;
    int m_method = 0;
    bool m_passwordVisible = false;
    bool m_emailBusy = false;
    bool m_codeSentOnce = false;
};
