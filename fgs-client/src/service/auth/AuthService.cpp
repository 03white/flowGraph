#include "service/auth/AuthService.h"

#include "common/http/HttpClient.h"
#include "common/auth/Session.h"

using http::GET;
using http::POST;

AuthService::AuthService(http::HttpClient *http, http::Session *session, QObject *parent)
    : QObject(parent)
    , m_http(http)
    , m_session(session)
{
}

AuthService::~AuthService() = default;

void AuthService::configure(const QString &baseUrl)
{
    if (m_http && !baseUrl.trimmed().isEmpty())
        m_http->setBaseUrl(baseUrl);
}

bool AuthService::isAuthenticated() const
{
    return m_session && m_session->isAuthenticated();
}

QString AuthService::accessToken() const
{
    return m_session ? m_session->accessToken() : QString();
}

QString AuthService::refreshToken() const
{
    return m_session ? m_session->refreshToken() : QString();
}

QJsonObject AuthService::currentUser() const
{
    return m_session ? m_session->user() : QJsonObject();
}

void AuthService::sendEmailCode(const EmailCodeRequest &request)
{
    if (!m_http || !m_session) {
        emit emailCodeFailed(QStringLiteral("鉴权服务未初始化"));
        return;
    }
    m_http->endpoint<POST>(
        QStringLiteral("/api/v1/auth/email-code"),
        request,
        [this](const http::Response &response) {
            if (!response.success()) {
                emit emailCodeFailed(response.message);
                return;
            }
            EmailCodeResult result;
            QString error;
            if (!response.dataAs(result, &error)) {
                emit emailCodeFailed(error);
                return;
            }
            emit emailCodeSent(result);
        });
}

void AuthService::loginWithEmailCode(const LoginEmailRequest &request)
{
    if (!m_http || !m_session) {
        emit loginFailed(QStringLiteral("鉴权服务未初始化"));
        return;
    }
    m_http->endpoint<POST>(
        QStringLiteral("/api/v1/auth/login/email"),
        request,
        [this](const http::Response &response) {
            if (!response.success()) {
                emit loginFailed(response.message);
                return;
            }
            LoginData data;
            QString error;
            if (!response.dataAs(data, &error)) {
                emit loginFailed(error);
                return;
            }
            m_session->setSession(data.accessToken, data.refreshToken, json::encode(data.user));
            emit loginSucceeded(data);
        });
}

void AuthService::refreshAccessToken()
{
    if (!m_http || !m_session) {
        emit tokenRefreshFailed(QStringLiteral("鉴权服务未初始化"));
        return;
    }
    const QString refreshToken = m_session->refreshToken();
    if (refreshToken.isEmpty()) {
        emit tokenRefreshFailed(QStringLiteral("登录状态已失效，请重新登录"));
        return;
    }

    m_http->endpoint<POST>(
        QStringLiteral("/api/v1/auth/refresh"),
        RefreshTokenRequest{refreshToken},
        [this](const http::Response &response) {
            if (!response.success()) {
                emit tokenRefreshFailed(response.message);
                return;
            }
            TokenData data;
            QString error;
            if (!response.dataAs(data, &error)) {
                emit tokenRefreshFailed(error);
                return;
            }
            m_session->setTokens(data.accessToken, data.refreshToken);
            emit tokenRefreshed(data);
        });
}

void AuthService::fetchCurrentUser()
{
    if (!m_http || !m_session) {
        emit currentUserFetchFailed(QStringLiteral("鉴权服务未初始化"));
        return;
    }
    if (!m_session->isAuthenticated()) {
        emit currentUserFetchFailed(QStringLiteral("未登录"));
        return;
    }

    m_http->endpoint<GET>(
        QStringLiteral("/api/v1/auth/me"),
        [this](const http::Response &response) {
            if (!response.success()) {
                emit currentUserFetchFailed(response.message);
                return;
            }
            AuthUser user;
            QString error;
            if (!response.dataAs(user, &error)) {
                emit currentUserFetchFailed(error);
                return;
            }
            m_session->setSession(m_session->accessToken(), m_session->refreshToken(),
                                  json::encode(user));
            emit currentUserFetched(user);
        });
}

void AuthService::logout()
{
    if (m_session)
        m_session->clear();
    emit loggedOut();
}
