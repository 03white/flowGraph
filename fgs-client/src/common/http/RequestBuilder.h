#pragma once

#include "common/http/HttpTypes.h"
#include "common/http/JsonCodec.h"

#include <QJsonDocument>
#include <QJsonObject>

namespace http {

class HttpClient;

class RequestBuilder {
public:
    RequestBuilder(HttpClient &client, Request request);

    RequestBuilder &header(const QByteArray &name, const QByteArray &value);
    RequestBuilder &query(const QString &key, const QString &value);
    RequestBuilder &json(const QJsonObject &body);

    template <typename T>
    RequestBuilder &json(const T &body)
    {
        return json(json::encode(body));
    }

    RequestBuilder &raw(const QByteArray &body,
                        const QByteArray &contentType = QByteArrayLiteral("application/json"));
    RequestBuilder &timeout(int timeoutMs);
    void send(ResponseCallback callback);

private:
    HttpClient *m_client = nullptr;
    Request m_request;
};

} // namespace http
