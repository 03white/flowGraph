#pragma once

#include "common/http/JsonCodec.h"

#include <QMetaType>
#include <QString>
#include <QStringList>

struct EmailCodeRequest {
    QString email;
    QString scene = QStringLiteral("login");
};

struct LoginEmailRequest {
    QString email;
    QString code;
    QString scene = QStringLiteral("login");
};

struct RefreshTokenRequest {
    QString refreshToken;
};

struct AuthUser {
    QString id;
    QString email;
    QString nickname;
    QStringList roles;
    QString createdAt;
};

struct EmailCodeResult {
    QString email;
    int expiresIn = 300;
    int cooldownSeconds = 60;
    QString devCode;
};

struct TokenData {
    QString accessToken;
    QString refreshToken;
    QString tokenType;
};

struct LoginData {
    QString accessToken;
    QString refreshToken;
    QString tokenType;
    QString expiresIn;
    AuthUser user;
};

Q_DECLARE_METATYPE(EmailCodeRequest)
Q_DECLARE_METATYPE(LoginEmailRequest)
Q_DECLARE_METATYPE(RefreshTokenRequest)
Q_DECLARE_METATYPE(AuthUser)
Q_DECLARE_METATYPE(EmailCodeResult)
Q_DECLARE_METATYPE(TokenData)
Q_DECLARE_METATYPE(LoginData)

namespace json {

template <>
inline QJsonObject encode<EmailCodeRequest>(const EmailCodeRequest &value)
{
    QJsonObject obj;
    FGS_JSON_SET_STR(obj, value, email);
    FGS_JSON_SET_STR(obj, value, scene);
    return obj;
}

template <>
inline QJsonObject encode<LoginEmailRequest>(const LoginEmailRequest &value)
{
    QJsonObject obj;
    FGS_JSON_SET_STR(obj, value, email);
    FGS_JSON_SET_STR(obj, value, code);
    FGS_JSON_SET_STR(obj, value, scene);
    return obj;
}

template <>
inline QJsonObject encode<RefreshTokenRequest>(const RefreshTokenRequest &value)
{
    QJsonObject obj;
    FGS_JSON_SET_STR(obj, value, refreshToken);
    return obj;
}

template <>
inline QJsonObject encode<AuthUser>(const AuthUser &value)
{
    QJsonObject obj;
    FGS_JSON_SET_STR(obj, value, id);
    FGS_JSON_SET_STR(obj, value, email);
    FGS_JSON_SET_STR(obj, value, nickname);
    QJsonArray roles;
    for (const QString &role : value.roles)
        roles.append(role);
    obj.insert(QStringLiteral("roles"), roles);
    FGS_JSON_SET_STR(obj, value, createdAt);
    return obj;
}

template <>
inline bool decode<AuthUser>(const QJsonValue &value, AuthUser &out, QString *error)
{
    QJsonObject obj;
    if (!decodeObject(value, obj, error, QStringLiteral("用户信息")))
        return false;
    FGS_JSON_GET_STR(obj, out, id);
    FGS_JSON_GET_STR(obj, out, email);
    FGS_JSON_GET_STR(obj, out, nickname);
    out.roles = toStringList(obj.value(QStringLiteral("roles")));
    FGS_JSON_GET_STR(obj, out, createdAt);
    return true;
}

template <>
inline bool decode<EmailCodeResult>(const QJsonValue &value, EmailCodeResult &out, QString *error)
{
    QJsonObject obj;
    if (!decodeObject(value, obj, error, QStringLiteral("验证码响应")))
        return false;
    FGS_JSON_GET_STR(obj, out, email);
    FGS_JSON_GET_INT(obj, out, expiresIn);
    FGS_JSON_GET_INT(obj, out, cooldownSeconds);
    FGS_JSON_GET_STR(obj, out, devCode);
    return true;
}

template <>
inline bool decode<TokenData>(const QJsonValue &value, TokenData &out, QString *error)
{
    QJsonObject obj;
    if (!decodeObject(value, obj, error, QStringLiteral("令牌响应")))
        return false;
    FGS_JSON_GET_STR(obj, out, accessToken);
    FGS_JSON_GET_STR(obj, out, refreshToken);
    FGS_JSON_GET_STR(obj, out, tokenType);
    return true;
}

template <>
inline bool decode<LoginData>(const QJsonValue &value, LoginData &out, QString *error)
{
    QJsonObject obj;
    if (!decodeObject(value, obj, error, QStringLiteral("登录响应")))
        return false;
    FGS_JSON_GET_STR(obj, out, accessToken);
    FGS_JSON_GET_STR(obj, out, refreshToken);
    FGS_JSON_GET_STR(obj, out, tokenType);
    FGS_JSON_GET_STR(obj, out, expiresIn);
    if (!decode(obj.value(QStringLiteral("user")), out.user, error))
        return false;
    return true;
}

} // namespace json
