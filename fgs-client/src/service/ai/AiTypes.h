#pragma once

#include <QDateTime>
#include <QString>
#include <QVector>

namespace ai {

struct Message
{
    enum class Role { User, Assistant };
    Role role = Role::User;
    QString content;
    QDateTime timestamp;
};

struct Conversation
{
    QString id;
    QString title;
    QDateTime createdAt;
    QDateTime updatedAt;
    QVector<Message> messages;
};

struct ChatTurn
{
    QString role; // "user" / "assistant"
    QString content;
};

struct AiConfig
{
    QString baseUrl;
    QString apiKey;
    QString model;
};

} // namespace ai
