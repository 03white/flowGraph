#pragma once

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>

namespace json {

template <typename T>
QJsonObject encode(const T &value);

template <typename T>
bool decode(const QJsonValue &value, T &out, QString *error = nullptr);

inline bool decodeObject(const QJsonValue &value, QJsonObject &out, QString *error,
                         const QString &typeName)
{
    if (!value.isObject()) {
        if (error)
            *error = QStringLiteral("%1格式错误").arg(typeName);
        return false;
    }
    out = value.toObject();
    return true;
}

inline QStringList toStringList(const QJsonValue &value)
{
    QStringList list;
    for (const QJsonValue &item : value.toArray())
        list.append(item.toString());
    return list;
}

} // namespace json

// 简单字段读写宏：仅用于 JsonCodec 内部，字段名通过 #field 转成 JSON key。
#define FGS_JSON_SET_STR(obj, value, field) \
    (obj).insert(QStringLiteral(#field), QJsonValue((value).field))

#define FGS_JSON_GET_STR(obj, target, field) \
    (target).field = (obj).value(QStringLiteral(#field)).toString()

#define FGS_JSON_SET_INT(obj, value, field) \
    (obj).insert(QStringLiteral(#field), QJsonValue((value).field))

#define FGS_JSON_GET_INT(obj, target, field) \
    (target).field = (obj).value(QStringLiteral(#field)).toInt()

#define FGS_JSON_SET_BOOL(obj, value, field) \
    (obj).insert(QStringLiteral(#field), QJsonValue((value).field))

#define FGS_JSON_GET_BOOL(obj, target, field) \
    (target).field = (obj).value(QStringLiteral(#field)).toBool()

#define FGS_JSON_SET_DOUBLE(obj, value, field) \
    (obj).insert(QStringLiteral(#field), QJsonValue((value).field))

#define FGS_JSON_GET_DOUBLE(obj, target, field) \
    (target).field = (obj).value(QStringLiteral(#field)).toDouble()
