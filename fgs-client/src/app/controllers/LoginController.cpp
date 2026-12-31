#include "app/controllers/LoginController.h"

#include "app/controllers/SettingsController.h"
#include "service/auth/AuthService.h"

LoginController::LoginController(AuthService *authService, SettingsController *settings,
                                 QObject *parent)
    : QObject(parent)
    , m_authService(authService)
    , m_settingsController(settings)
{
    if (!m_authService)
        return;
    connect(m_authService, &AuthService::emailCodeSent, this, &LoginController::emailCodeSent);
    connect(m_authService, &AuthService::emailCodeFailed, this, &LoginController::emailCodeFailed);
    connect(m_authService, &AuthService::loginSucceeded, this, &LoginController::loginSucceeded);
    connect(m_authService, &AuthService::loginFailed, this, &LoginController::loginFailed);
}

bool LoginController::rememberAccount() const
{
    return m_settingsController && m_settingsController->loginRemember();
}

QString LoginController::rememberedUsername() const
{
    return m_settingsController ? m_settingsController->loginUsername() : QString();
}

void LoginController::saveRememberedAccount(bool remember, const QString &username)
{
    if (!m_settingsController)
        return;
    m_settingsController->setLoginRemember(remember);
    if (remember)
        m_settingsController->setLoginUsername(username);
    else
        m_settingsController->clearLoginUsername();
}

void LoginController::requestEmailCode(const EmailCodeRequest &request)
{
    if (!m_authService) {
        emit emailCodeFailed(QStringLiteral("登录服务未初始化"));
        return;
    }
    m_authService->sendEmailCode(request);
}

void LoginController::loginWithEmail(const LoginEmailRequest &request)
{
    if (!m_authService) {
        emit loginFailed(QStringLiteral("登录服务未初始化"));
        return;
    }
    m_authService->loginWithEmailCode(request);
}
