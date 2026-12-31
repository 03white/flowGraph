#include "common/http/RequestBuilder.h"

#include "common/http/HttpClient.h"

namespace http {

RequestBuilder::RequestBuilder(HttpClient &client, Request request)
    : m_client(&client)
    , m_request(std::move(request))
{
}

RequestBuilder &RequestBuilder::header(const QByteArray &name, const QByteArray &value)
{
    m_request.setHeader(name, value);
    return *this;
}

RequestBuilder &RequestBuilder::query(const QString &key, const QString &value)
{
    m_request.query.addQueryItem(key, value);
    return *this;
}

RequestBuilder &RequestBuilder::json(const QJsonObject &body)
{
    m_request.body = QJsonDocument(body).toJson(QJsonDocument::Compact);
    m_request.contentType = QByteArrayLiteral("application/json");
    m_request.hasBody = true;
    return *this;
}

RequestBuilder &RequestBuilder::raw(const QByteArray &body, const QByteArray &contentType)
{
    m_request.body = body;
    m_request.contentType = contentType;
    m_request.hasBody = true;
    return *this;
}

RequestBuilder &RequestBuilder::timeout(int timeoutMs)
{
    m_request.timeoutMs = timeoutMs;
    return *this;
}

void RequestBuilder::send(ResponseCallback callback)
{
    if (!m_client) {
        Response response;
        response.transportOk = false;
        response.transportError = QStringLiteral("网络客户端未初始化");
        response.message = response.transportError;
        if (callback)
            callback(response);
        return;
    }
    m_client->send(std::move(m_request), std::move(callback));
}

} // namespace http
