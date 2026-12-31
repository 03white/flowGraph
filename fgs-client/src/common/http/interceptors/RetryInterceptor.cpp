#include "common/http/interceptors/RetryInterceptor.h"

#include <QTimer>

#include <algorithm>
#include <functional>
#include <memory>

namespace http {

RetryInterceptor::RetryInterceptor(int maxRetries, int delayMs)
    : m_maxRetries(std::max(0, maxRetries))
    , m_delayMs(std::max(0, delayMs))
{
}

bool RetryInterceptor::shouldRetry(const Response &response)
{
    if (!response.transportOk)
        return true;
    return response.httpStatus >= 500 && response.httpStatus < 600;
}

void RetryInterceptor::intercept(Request request, Next next, ResponseCallback done)
{
    auto attempt = std::make_shared<std::function<void(Request)>>();
    *attempt = [this, next, done, attempt](Request current) {
        const int retryCount = current.retryCount;
        Request retryRequest = current;
        retryRequest.retryCount = retryCount + 1;

        next(std::move(current),
             [this, next, done, attempt, retryCount,
              retryRequest = std::move(retryRequest)](const Response &response) mutable {
                 if (!shouldRetry(response) || retryCount >= m_maxRetries) {
                     done(response);
                     return;
                 }

                 auto retry = [next, attempt, retryRequest = std::move(retryRequest)]() mutable {
                     (*attempt)(std::move(retryRequest));
                 };
                 if (m_delayMs > 0)
                     QTimer::singleShot(m_delayMs, std::move(retry));
                 else
                     retry();
             });
    };

    (*attempt)(std::move(request));
}

} // namespace http
