#pragma once

#include "common/http/HttpTypes.h"
#include "common/http/Interceptor.h"
#include "common/http/RequestBuilder.h"

#include <QJsonObject>
#include <QObject>
#include <QString>

#include <cstddef>
#include <utility>
#include <vector>

class QNetworkAccessManager;

namespace http {

class HttpClient : public QObject {
    Q_OBJECT

public:
    explicit HttpClient(QString baseUrl = defaultBaseUrl(), QObject *parent = nullptr);
    ~HttpClient() override;

    HttpClient &setBaseUrl(const QString &baseUrl);
    QString baseUrl() const { return m_baseUrl; }

    HttpClient &setDefaultTimeout(int timeoutMs);
    int defaultTimeoutMs() const { return m_defaultTimeoutMs; }

    HttpClient &use(InterceptorPtr interceptor);

    template <class Method>
    RequestBuilder endpoint(const QString &path)
    {
        Request request;
        request.method = methodName<Method>();
        request.path = path;
        return RequestBuilder(*this, std::move(request));
    }

    template <class Method, class Handler>
    void endpoint(const QString &path, Handler handler)
    {
        endpoint<Method>(path).send(std::forward<Handler>(handler));
    }

    template <class Method, typename Body, class Handler>
    void endpoint(const QString &path, const Body &body, Handler handler)
    {
        endpoint<Method>(path).json(body).send(std::forward<Handler>(handler));
    }

    void send(Request request, ResponseCallback callback);

    static QString defaultBaseUrl();

private:
    void dispatch(std::size_t index, Request request, ResponseCallback callback);
    void sendDirect(Request request, ResponseCallback callback);

    QNetworkAccessManager *m_manager = nullptr;
    QString m_baseUrl;
    int m_defaultTimeoutMs = 15000;
    std::vector<InterceptorPtr> m_interceptors;
};

} // namespace http
