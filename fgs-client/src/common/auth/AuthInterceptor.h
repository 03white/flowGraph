#pragma once

#include "common/http/Interceptor.h"

#include <vector>

namespace http {

class HttpClient;
class Session;

// 鉴权拦截器：请求前附加令牌，401 或 30007 时单飞刷新令牌并重试一次，30008 时通知账号禁用。
class AuthInterceptor final : public Interceptor {
public:
    AuthInterceptor(HttpClient &client, Session &session);

    void intercept(Request request,
                   Next next,
                   ResponseCallback done) override;

private:
    struct PendingRetry {
        Request request;
        Next next;
        ResponseCallback done;
        Response originalResponse;
    };

    static bool isPublicAuthPath(const QString &path);
    static void applyAuthHeaders(Request &request, const QString &accessToken);

    void beginRefresh(Request request, Next next, ResponseCallback done,
                      const Response &originalResponse);
    void finishRefresh(const Response &response);

    HttpClient &m_client;
    Session &m_session;
    bool m_refreshing = false;
    std::vector<PendingRetry> m_waiters;
};

} // namespace http
