#pragma once

#include "common/http/HttpTypes.h"

#include <memory>

namespace http {

// 洋葱拦截器：请求按注册顺序进入，响应按相反顺序返回。
// 拦截器可以修改 request 后调用 next，可在 next 回调中改写 response 再调用 done，
// 也可以直接调用 done 短路，或在异步完成后再调用 next 重试。
class Interceptor {
public:
    using Next = std::function<void(Request, ResponseCallback)>;

    virtual ~Interceptor() = default;
    virtual void intercept(Request request,
                           Next next,
                           ResponseCallback done) = 0;
};

using InterceptorPtr = std::unique_ptr<Interceptor>;

} // namespace http
