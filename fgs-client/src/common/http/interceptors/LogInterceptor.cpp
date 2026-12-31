#include "common/http/interceptors/LogInterceptor.h"

#include <QDebug>
#include <QElapsedTimer>

#include <memory>

namespace http {

void LogInterceptor::intercept(Request request, Next next, ResponseCallback done)
{
    const auto timer = std::make_shared<QElapsedTimer>();
    timer->start();
    const QString method = request.method;
    const QString path = request.path;
    const qsizetype bodySize = request.body.size();

    qInfo().noquote() << QStringLiteral("[http] --> %1 %2 body=%3B")
                             .arg(method, path)
                             .arg(bodySize);

    next(std::move(request),
         [done = std::move(done), timer, method, path](const Response &response) {
             const qint64 elapsed = timer->elapsed();
             qInfo().noquote() << QStringLiteral("[http] <-- %1 %2 status=%3 code=%4 ok=%5 %6ms")
                                      .arg(method, path)
                                      .arg(response.httpStatus)
                                      .arg(response.code)
                                      .arg(response.success() ? QStringLiteral("true")
                                                              : QStringLiteral("false"))
                                      .arg(elapsed);
             done(response);
         });
}

} // namespace http
