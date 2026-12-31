#pragma once

#include "service/auth/AuthTypes.h"

#include <QJsonObject>
#include <QObject>
#include <QString>

namespace http {
class HttpClient;
class Session;
}

// 鉴权服务：邮箱验证码登录、令牌会话、刷新令牌与当前用户，通过注入的 HttpClient 调用 fgs-service。
class AuthService : public QObject
{
    Q_OBJECT

public:
    AuthService(http::HttpClient *http, http::Session *session, QObject *parent = nullptr);
    ~AuthService() override;

    http::HttpClient *http() const { return m_http; }
    http::Session *session() const { return m_session; }

    void configure(const QString &baseUrl);

    void sendEmailCode(const EmailCodeRequest &request);
    void loginWithEmailCode(const LoginEmailRequest &request);
    void refreshAccessToken();
    void fetchCurrentUser();
    void logout();

    bool isAuthenticated() const;
    QString accessToken() const;
    QString refreshToken() const;
    QJsonObject currentUser() const;

signals:
    void emailCodeSent(const EmailCodeResult &result);
    void emailCodeFailed(const QString &message);
    void loginSucceeded(const LoginData &data);
    void loginFailed(const QString &message);
    void tokenRefreshed(const TokenData &data);
    void tokenRefreshFailed(const QString &message);
    void currentUserFetched(const AuthUser &user);
    void currentUserFetchFailed(const QString &message);
    void loggedOut();

private:
    http::HttpClient *m_http = nullptr;
    http::Session *m_session = nullptr;
};
