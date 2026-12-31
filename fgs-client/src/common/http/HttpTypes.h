#pragma once

#include "common/http/JsonCodec.h"

#include <QByteArray>
#include <QJsonValue>
#include <QList>
#include <QPair>
#include <QString>
#include <QUrlQuery>

#include <functional>

namespace http {

struct GET {};
struct POST {};
struct PUT {};
struct PATCH {};
struct DELETE {};

template <typename Method>
inline QString methodName();

template <>
inline QString methodName<GET>()
{
    return QStringLiteral("GET");
}

template <>
inline QString methodName<POST>()
{
    return QStringLiteral("POST");
}

template <>
inline QString methodName<PUT>()
{
    return QStringLiteral("PUT");
}

template <>
inline QString methodName<PATCH>()
{
    return QStringLiteral("PATCH");
}

template <>
inline QString methodName<DELETE>()
{
    return QStringLiteral("DELETE");
}

struct Request {
    QString method = QStringLiteral("GET");
    QString path;
    QUrlQuery query;
    QList<QPair<QByteArray, QByteArray>> headers;
    QByteArray body;
    QByteArray contentType = QByteArrayLiteral("application/json");
    bool hasBody = false;
    int timeoutMs = 15000;
    int retryCount = 0;
    int authRetryCount = 0;

    void setHeader(const QByteArray &name, const QByteArray &value)
    {
        for (auto &header : headers) {
            if (header.first.compare(name, Qt::CaseInsensitive) == 0) {
                header.second = value;
                return;
            }
        }
        headers.append({name, value});
    }

    QByteArray header(const QByteArray &name) const
    {
        for (const auto &header : headers) {
            if (header.first.compare(name, Qt::CaseInsensitive) == 0)
                return header.second;
        }
        return {};
    }
};

struct Response {
    int httpStatus = 0;
    bool transportOk = false;
    QString transportError;
    int code = 0;
    bool ok = false;
    QString message;
    QJsonValue data;
    QByteArray rawBody;

    bool success() const { return transportOk && ok; }

    template <typename T>
    bool dataAs(T &out, QString *error = nullptr) const
    {
        return json::decode(data, out, error);
    }
};

using ResponseCallback = std::function<void(const Response &)>;

} // namespace http
