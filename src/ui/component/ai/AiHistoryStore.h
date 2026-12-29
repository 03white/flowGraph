#pragma once

#include "ui/component/ai/AiTypes.h"

#include <QString>
#include <QVector>

// AI 助手本地历史会话存储：JSON 文件，位于 AppDataLocation/ai/conversations.json。
class AiHistoryStore
{
public:
    explicit AiHistoryStore(const QString &filePath = QString());

    QString filePath() const { return m_filePath; }
    const QVector<ai::Conversation> &conversations() const { return m_conversations; }

    void load();
    bool save() const;

    ai::Conversation *find(const QString &id);
    const ai::Conversation *find(const QString &id) const;
    ai::Conversation &createConversation(const QString &title = QStringLiteral("新对话"));
    bool removeConversation(const QString &id);
    bool renameConversation(const QString &id, const QString &title);
    void clear();
    void sortByUpdatedDesc();

private:
    QString m_filePath;
    QVector<ai::Conversation> m_conversations;
};
