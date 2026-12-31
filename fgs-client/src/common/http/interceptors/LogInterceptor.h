#pragma once

#include "common/http/Interceptor.h"

namespace http {

// 基础请求日志拦截器：记录方法、路径、状态码、业务码与耗时，不记录令牌与请求体内容。
class LogInterceptor final : public Interceptor {
public:
    void intercept(Request request,
                   Next next,
                   ResponseCallback done) override;
};

} // namespace http
