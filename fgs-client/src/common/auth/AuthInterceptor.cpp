#include "common/auth/AuthInterceptor.h"

#include "common/http/HttpClient.h"
#include "common/auth/Session.h"

#include <QJsonObject>

namespace http {

AuthInterceptor::AuthInterceptor(HttpClient &client, Session &session)
    : m_client(client)
    , m_session(session)
{
}

bool AuthInterceptor::isPublicAuthPath(const QString &path)
{
    return path.startsWith(QLatin1String("/api/v1/auth/email-code"))
           || path.startsWith(QLatin1String("/api/v1/auth/login/email"))
           || path.startsWith(QLatin1String("/api/v1/auth/refresh"));
}

void AuthInterceptor::applyAuthHeaders(Request &request, const QString &accessToken)
{
    request.setHeader("Authorization", QByteArray("Bearer ") + accessToken.toUtf8());
    request.setHeader("x-access-token", accessToken.toUtf8());
}

void AuthInterceptor::intercept(Request request, Next next, ResponseCallback done)
{
    const bool publicPath = isPublicAuthPath(request.path);
    if (!publicPath && !m_session.accessToken().isEmpty())
        applyAuthHeaders(request, m_session.accessToken());

    Request originalRequest = request;
    next(std::move(request),
         [this, publicPath, next, done = std::move(done),
          originalRequest = std::move(originalRequest)](const Response &response) mutable {
             if (publicPath) {
                 done(response);
                 return;
             }

             if (response.code == 30008) {
                 m_session.disable();
                 done(response);
                 return;
             }

             const bool unauthorized = response.httpStatus == 401 || response.code == 30007;
             if (!unauthorized) {
                 done(response);
                 return;
             }

             if (originalRequest.authRetryCount > 0 || m_session.refreshToken().isEmpty()) {
                 if (m_session.isAuthenticated())
                     m_session.expire();
                 done(response);
                 return;
             }

             if (m_refreshing) {
                 m_waiters.push_back(PendingRetry{std::move(originalRequest), std::move(next),
                                                  std::move(done), response});
                 return;
             }

             beginRefresh(std::move(originalRequest), std::move(next), std::move(done), response);
         });
}

void AuthInterceptor::beginRefresh(Request request, Next next, ResponseCallback done,
                                   const Response &originalResponse)
{
    m_refreshing = true;
    m_waiters.push_back(PendingRetry{std::move(request), std::move(next), std::move(done),
                                     originalResponse});

    const QString refreshToken = m_session.refreshToken();
    m_client.endpoint<POST>(
        QStringLiteral("/api/v1/auth/refresh"),
        QJsonObject{{QStringLiteral("refreshToken"), refreshToken}},
        [this](const Response &response) { finishRefresh(response); });
}

void AuthInterceptor::finishRefresh(const Response &response)
{
    m_refreshing = false;
    std::vector<PendingRetry> waiters = std::move(m_waiters);
    m_waiters.clear();

    QString newAccessToken;
    QString newRefreshToken;
    if (response.success()) {
        const QJsonObject data = response.data.toObject();
        newAccessToken = data.value(QStringLiteral("accessToken")).toString().trimmed();
        newRefreshToken = data.value(QStringLiteral("refreshToken")).toString().trimmed();
        if (!newAccessToken.isEmpty()) {
            m_session.setTokens(newAccessToken,
                                newRefreshToken.isEmpty() ? m_session.refreshToken()
                                                          : newRefreshToken);
        }
    }

    if (newAccessToken.isEmpty()) {
        m_session.expire();
        for (auto &waiter : waiters)
            waiter.done(waiter.originalResponse);
        return;
    }

    for (auto &waiter : waiters) {
        waiter.request.authRetryCount += 1;
        applyAuthHeaders(waiter.request, newAccessToken);
        waiter.next(std::move(waiter.request), std::move(waiter.done));
    }
}

} // namespace http
