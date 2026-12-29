#include "ui/component/ai/AiHistoryStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>

namespace {

QString isoString(const QDateTime &dt)
{
    return dt.toString(Qt::ISODateWithMs);
}

QDateTime parseTime(const QJsonValue &value)
{
    const QString str = value.toString();
    QDateTime dt = QDateTime::fromString(str, Qt::ISODateWithMs);
    if (!dt.isValid())
        dt = QDateTime::fromString(str, Qt::ISODate);
    return dt;
}

} // namespace

AiHistoryStore::AiHistoryStore(const QString &filePath)
{
    if (!filePath.isEmpty()) {
        m_filePath = filePath;
    } else {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                            + QStringLiteral("/ai");
        m_filePath = dir + QStringLiteral("/conversations.json");
    }
}

void AiHistoryStore::load()
{
    m_conversations.clear();
    QFile file(m_filePath);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject())
        return;
    const QJsonArray list = doc.object().value(QStringLiteral("conversations")).toArray();
    for (const QJsonValue &value : list) {
        const QJsonObject obj = value.toObject();
        ai::Conversation conv;
        conv.id = obj.value(QStringLiteral("id")).toString();
        if (conv.id.isEmpty())
            conv.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        conv.title = obj.value(QStringLiteral("title")).toString();
        if (conv.title.trimmed().isEmpty())
            conv.title = QStringLiteral("新对话");
        conv.createdAt = parseTime(obj.value(QStringLiteral("createdAt")));
        conv.updatedAt = parseTime(obj.value(QStringLiteral("updatedAt")));
        if (!conv.createdAt.isValid())
            conv.createdAt = QDateTime::currentDateTime();
        if (!conv.updatedAt.isValid())
            conv.updatedAt = conv.createdAt;
        const QJsonArray messages = obj.value(QStringLiteral("messages")).toArray();
        for (const QJsonValue &messageValue : messages) {
            const QJsonObject messageObj = messageValue.toObject();
            ai::Message message;
            message.role = messageObj.value(QStringLiteral("role")).toString() == QLatin1String("assistant")
                               ? ai::Message::Role::Assistant
                               : ai::Message::Role::User;
            message.content = messageObj.value(QStringLiteral("content")).toString();
            message.timestamp = parseTime(messageObj.value(QStringLiteral("timestamp")));
            if (!message.timestamp.isValid())
                message.timestamp = conv.updatedAt;
            conv.messages.append(message);
        }
        m_conversations.append(conv);
    }
    sortByUpdatedDesc();
}

bool AiHistoryStore::save() const
{
    const QFileInfo info(m_filePath);
    QDir().mkpath(info.absolutePath());

    QJsonArray list;
    for (const ai::Conversation &conv : m_conversations) {
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), conv.id);
        obj.insert(QStringLiteral("title"), conv.title);
        obj.insert(QStringLiteral("createdAt"), isoString(conv.createdAt));
        obj.insert(QStringLiteral("updatedAt"), isoString(conv.updatedAt));
        QJsonArray messages;
        for (const ai::Message &message : conv.messages) {
            QJsonObject messageObj;
            messageObj.insert(QStringLiteral("role"),
                              message.role == ai::Message::Role::Assistant
                                  ? QStringLiteral("assistant")
                                  : QStringLiteral("user"));
            messageObj.insert(QStringLiteral("content"), message.content);
            messageObj.insert(QStringLiteral("timestamp"), isoString(message.timestamp));
            messages.append(messageObj);
        }
        obj.insert(QStringLiteral("messages"), messages);
        list.append(obj);
    }
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("conversations"), list);

    QSaveFile file(m_filePath);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return file.commit();
}

ai::Conversation *AiHistoryStore::find(const QString &id)
{
    for (ai::Conversation &conv : m_conversations) {
        if (conv.id == id)
            return &conv;
    }
    return nullptr;
}

const ai::Conversation *AiHistoryStore::find(const QString &id) const
{
    for (const ai::Conversation &conv : m_conversations) {
        if (conv.id == id)
            return &conv;
    }
    return nullptr;
}

ai::Conversation &AiHistoryStore::createConversation(const QString &title)
{
    ai::Conversation conv;
    conv.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    conv.title = title.trimmed().isEmpty() ? QStringLiteral("新对话") : title.trimmed();
    conv.createdAt = QDateTime::currentDateTime();
    conv.updatedAt = conv.createdAt;
    m_conversations.prepend(conv);
    return m_conversations.first();
}

bool AiHistoryStore::removeConversation(const QString &id)
{
    for (int i = 0; i < m_conversations.size(); ++i) {
        if (m_conversations.at(i).id == id) {
            m_conversations.removeAt(i);
            return true;
        }
    }
    return false;
}

bool AiHistoryStore::renameConversation(const QString &id, const QString &title)
{
    ai::Conversation *conv = find(id);
    if (!conv || title.trimmed().isEmpty())
        return false;
    conv->title = title.trimmed();
    conv->updatedAt = QDateTime::currentDateTime();
    return true;
}

void AiHistoryStore::clear()
{
    m_conversations.clear();
}

void AiHistoryStore::sortByUpdatedDesc()
{
    std::sort(m_conversations.begin(), m_conversations.end(),
              [](const ai::Conversation &a, const ai::Conversation &b) {
                  return a.updatedAt > b.updatedAt;
              });
}
