#pragma once

#include "service/auth/AuthTypes.h"

#include <QObject>

class AuthService;
class SettingsController;

// 登录控制器：接收 UI 数据实体，调用 AuthService，把结果实体发回 UI 与 MainWindow。
class LoginController : public QObject
{
    Q_OBJECT

public:
    explicit LoginController(AuthService *authService, SettingsController *settings,
                             QObject *parent = nullptr);

    bool rememberAccount() const;
    QString rememberedUsername() const;

public slots:
    void requestEmailCode(const EmailCodeRequest &request);
    void loginWithEmail(const LoginEmailRequest &request);
    void saveRememberedAccount(bool remember, const QString &username);

signals:
    void emailCodeSent(const EmailCodeResult &result);
    void emailCodeFailed(const QString &message);
    void loginSucceeded(const LoginData &data);
    void loginFailed(const QString &message);

private:
    AuthService *m_authService = nullptr;
    SettingsController *m_settingsController = nullptr;
};
