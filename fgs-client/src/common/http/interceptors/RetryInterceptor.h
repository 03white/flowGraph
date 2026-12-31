#pragma once

#include "common/http/Interceptor.h"

namespace http {

// 失败重试拦截器：仅对网络错误或 5xx 响应重试，不对 4xx 业务错误重试。
class RetryInterceptor final : public Interceptor {
public:
    explicit RetryInterceptor(int maxRetries = 1, int delayMs = 200);

    void intercept(Request request,
                   Next next,
                   ResponseCallback done) override;

private:
    static bool shouldRetry(const Response &response);

    int m_maxRetries = 1;
    int m_delayMs = 200;
};

} // namespace http
