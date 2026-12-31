#include "common/http/HttpClient.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

#include <memory>

namespace {

QString normalizedBaseUrl(QString baseUrl)
{
    baseUrl = baseUrl.trimmed();
    while (baseUrl.endsWith(QLatin1Char('/')))
        baseUrl.chop(1);
    return baseUrl;
}

QJsonObject parseEnvelopeBody(const QByteArray &rawBody, bool *validJson)
{
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(rawBody, &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        if (validJson)
            *validJson = false;
        return {};
    }
    if (validJson)
        *validJson = true;
    return doc.object();
}

} // namespace

namespace http {

HttpClient::HttpClient(QString baseUrl, QObject *parent)
    : QObject(parent)
    , m_manager(new QNetworkAccessManager(this))
    , m_baseUrl(normalizedBaseUrl(std::move(baseUrl)))
{
}

HttpClient::~HttpClient() = default;

HttpClient &HttpClient::setBaseUrl(const QString &baseUrl)
{
    m_baseUrl = normalizedBaseUrl(baseUrl);
    return *this;
}

HttpClient &HttpClient::setDefaultTimeout(int timeoutMs)
{
    m_defaultTimeoutMs = timeoutMs > 0 ? timeoutMs : 15000;
    return *this;
}

HttpClient &HttpClient::use(InterceptorPtr interceptor)
{
    if (interceptor)
        m_interceptors.push_back(std::move(interceptor));
    return *this;
}

QString HttpClient::defaultBaseUrl()
{
    const QString env = QString::fromUtf8(qgetenv("FGS_API_BASE_URL")).trimmed();
    return env.isEmpty() ? QStringLiteral("http://127.0.0.1:3000") : env;
}

void HttpClient::send(Request request, ResponseCallback callback)
{
    auto delivered = std::make_shared<bool>(false);
    ResponseCallback once = [delivered, callback = std::move(callback)](const Response &response) {
        if (*delivered)
            return;
        *delivered = true;
        if (callback)
            callback(response);
    };
    dispatch(0, std::move(request), std::move(once));
}

void HttpClient::dispatch(std::size_t index, Request request, ResponseCallback callback)
{
    if (index >= m_interceptors.size()) {
        sendDirect(std::move(request), std::move(callback));
        return;
    }

    Interceptor::Next next = [this, index](Request nextRequest, ResponseCallback nextCallback) {
        dispatch(index + 1, std::move(nextRequest), std::move(nextCallback));
    };
    m_interceptors[index]->intercept(std::move(request), std::move(next), std::move(callback));
}

void HttpClient::sendDirect(Request request, ResponseCallback callback)
{
    QString base = normalizedBaseUrl(m_baseUrl);
    if (base.isEmpty())
        base = defaultBaseUrl();

    QString path = request.path.trimmed();
    if (!path.startsWith(QLatin1Char('/')))
        path.prepend(QLatin1Char('/'));

    QUrl url(base + path);
    if (!request.query.isEmpty())
        url.setQuery(request.query);

    QNetworkRequest networkRequest(url);
    networkRequest.setRawHeader("Accept", "application/json");
    networkRequest.setRawHeader("User-Agent", "FGS-Client/1.7.0");
    for (const auto &header : request.headers)
        networkRequest.setRawHeader(header.first, header.second);

    if (request.hasBody || !request.body.isEmpty()) {
        if (!request.contentType.isEmpty())
            networkRequest.setHeader(QNetworkRequest::ContentTypeHeader,
                                     QString::fromLatin1(request.contentType));
    }

    const int timeoutMs = request.timeoutMs > 0 ? request.timeoutMs : m_defaultTimeoutMs;
    networkRequest.setTransferTimeout(timeoutMs);

    QNetworkReply *reply = nullptr;
    const QString method = request.method.trimmed().toUpper();
    if (method == QLatin1String("GET")) {
        reply = m_manager->get(networkRequest);
    } else if (method == QLatin1String("DELETE")) {
        reply = m_manager->deleteResource(networkRequest);
    } else if (method == QLatin1String("POST")) {
        reply = m_manager->post(networkRequest, request.body);
    } else if (method == QLatin1String("PUT")) {
        reply = m_manager->put(networkRequest, request.body);
    } else {
        reply = m_manager->sendCustomRequest(networkRequest, method.toLatin1(), request.body);
    }

    connect(reply, &QNetworkReply::finished, this, [reply, callback = std::move(callback)]() {
        Response response;
        response.httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        response.rawBody = reply->readAll();

        if (response.httpStatus > 0) {
            response.transportOk = true;
        } else {
            response.transportOk = false;
            response.transportError = reply->errorString();
            response.message = response.transportError;
        }

        if (response.transportOk) {
            bool validJson = false;
            const QJsonObject envelope = parseEnvelopeBody(response.rawBody, &validJson);
            if (validJson) {
                response.code = envelope.value(QStringLiteral("code")).toInt();
                response.message = envelope.value(QStringLiteral("msg")).toString();
                response.data = envelope.value(QStringLiteral("data"));
                const bool envelopeOk = envelope.value(QStringLiteral("ok")).toBool(false);
                response.ok = envelopeOk && response.httpStatus >= 200 && response.httpStatus < 300;
                if (!response.ok && response.message.isEmpty()) {
                    response.message = QStringLiteral("请求失败，HTTP %1").arg(response.httpStatus);
                }
            } else {
                response.ok = false;
                response.message = QStringLiteral("服务端返回了无效响应");
            }
        }

        if (callback)
            callback(response);
        reply->deleteLater();
    });
}

} // namespace http
