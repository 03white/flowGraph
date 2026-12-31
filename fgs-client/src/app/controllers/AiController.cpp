#include "app/controllers/AiController.h"

#include "core/AiActions.h"
#include "core/Flowchart.h"
#include "service/ai/AiService.h"

#include <QDateTime>

AiController::AiController(bool drawerMode, const QString &historyPath, QObject *parent)
    : QObject(parent)
    , m_service(new OpenAiCompatibleService(this))
    , m_store(historyPath)
    , m_drawerMode(drawerMode)
{
    m_service->setConfig(ai::loadConfig());
    connect(m_service, &IAiService::chunk, this, &AiController::onServiceChunk);
    connect(m_service, &IAiService::finished, this, &AiController::onServiceFinished);
    connect(m_service, &IAiService::failed, this, &AiController::onServiceFailed);

    if (!m_drawerMode) {
        m_store.load();
        m_store.sortByUpdatedDesc();
        if (!m_store.conversations().isEmpty())
            m_activeId = m_store.conversations().first().id;
    }
}

AiController::~AiController()
{
    if (m_service && m_service->isStreaming())
        m_service->cancel();
    saveHistory();
}

ai::AiConfig AiController::config() const
{
    return m_service->config();
}

bool AiController::isConfigured() const
{
    return m_service && m_service->isConfigured();
}

void AiController::reloadConfig()
{
    if (!m_service)
        return;
    m_service->setConfig(ai::loadConfig());
    emit configChanged();
}

QString AiController::configError(const ai::AiConfig &config) const
{
    return ai::configError(config);
}

void AiController::saveConfig(const ai::AiConfig &config)
{
    ai::saveConfig(config);
    if (m_service)
        m_service->setConfig(config);
    emit configChanged();
}

void AiController::reloadHistory()
{
    if (m_streaming)
        return;
    reloadConfig();
    if (m_drawerMode)
        return;

    m_store.load();
    m_store.sortByUpdatedDesc();
    if (!m_activeId.isEmpty() && !m_store.find(m_activeId))
        m_activeId.clear();
    if (m_activeId.isEmpty() && !m_store.conversations().isEmpty())
        m_activeId = m_store.conversations().first().id;
    emit historyChanged();
}

const ai::Conversation *AiController::activeConversation() const
{
    if (m_activeId.isEmpty())
        return nullptr;
    return m_store.find(m_activeId);
}

void AiController::selectConversation(const QString &id)
{
    if (m_streaming)
        cancel();
    if (!m_store.find(id))
        return;
    m_activeId = id;
    m_store.sortByUpdatedDesc();
    emit historyChanged();
}

void AiController::startNewConversation()
{
    if (m_streaming)
        cancel();
    m_activeId.clear();
    emit historyChanged();
}

void AiController::renameConversation(const QString &id, const QString &title)
{
    if (!m_store.renameConversation(id, title))
        return;
    saveHistory();
    emit historyChanged();
}

void AiController::removeConversation(const QString &id)
{
    if (!m_store.removeConversation(id))
        return;
    if (id == m_activeId)
        m_activeId.clear();
    saveHistory();
    emit historyChanged();
}

void AiController::clearConversations()
{
    m_store.clear();
    m_activeId.clear();
    saveHistory();
    emit historyChanged();
}

void AiController::resetCanvasSession()
{
    if (!m_drawerMode)
        return;
    if (m_streaming)
        cancel();
    m_activeId.clear();
    m_store.clear();
    emit historyChanged();
}

void AiController::sortByUpdatedDesc()
{
    m_store.sortByUpdatedDesc();
}

bool AiController::sendPrompt(const QString &text)
{
    const QString prompt = text.trimmed();
    if (prompt.isEmpty() || m_streaming || !m_service || !m_service->isConfigured())
        return false;

    ai::Conversation *conv = m_activeId.isEmpty() ? nullptr : m_store.find(m_activeId);
    QVector<ai::ChatTurn> history;
    if (conv) {
        for (const ai::Message &message : conv->messages) {
            if (message.content.trimmed().isEmpty())
                continue;
            history.append({message.role == ai::Message::Role::User
                                ? QStringLiteral("user")
                                : QStringLiteral("assistant"),
                            message.content});
        }
    }
    if (!conv) {
        ai::Conversation &created = m_store.createConversation(makeConversationTitle(prompt));
        m_activeId = created.id;
        conv = m_store.find(m_activeId);
    }
    if (!conv)
        return false;

    const QDateTime now = QDateTime::currentDateTime();
    ai::Message userMessage;
    userMessage.role = ai::Message::Role::User;
    userMessage.content = prompt;
    userMessage.timestamp = now;
    conv->messages.append(userMessage);
    conv->updatedAt = now;

    ai::Message assistantMessage;
    assistantMessage.role = ai::Message::Role::Assistant;
    assistantMessage.content = QString();
    assistantMessage.timestamp = now;
    conv->messages.append(assistantMessage);

    m_streamingText.clear();
    m_streaming = true;
    saveHistory();

    m_service->setCanvasMode(m_drawerMode);
    if (m_drawerMode)
        m_service->setCanvasContext(m_canvasContextProvider ? m_canvasContextProvider() : QString());
    else
        m_service->setCanvasContext(QString());

    emit historyChanged();
    m_service->sendMessage(prompt, history);
    emit streamingChanged(true);
    return true;
}

void AiController::cancel()
{
    if (!m_streaming || !m_service)
        return;
    m_service->cancel();
}

void AiController::setCanvasContextProvider(std::function<QString()> provider)
{
    m_canvasContextProvider = std::move(provider);
}

void AiController::onServiceChunk(const QString &delta)
{
    if (!m_streaming)
        return;
    m_streamingText += delta;
    ai::Conversation *conv = m_activeId.isEmpty() ? nullptr : m_store.find(m_activeId);
    if (conv && !conv->messages.isEmpty()
        && conv->messages.last().role == ai::Message::Role::Assistant) {
        conv->messages.last().content = m_streamingText;
    }
    emit streamChunk(delta);
}

void AiController::onServiceFinished(const QString &fullText)
{
    if (!m_streaming)
        return;
    m_streaming = false;
    m_streamingText = fullText;
    const QDateTime now = QDateTime::currentDateTime();
    ai::Conversation *conv = m_activeId.isEmpty() ? nullptr : m_store.find(m_activeId);
    if (conv && !conv->messages.isEmpty()
        && conv->messages.last().role == ai::Message::Role::Assistant) {
        conv->messages.last().content = fullText;
        conv->messages.last().timestamp = now;
        conv->updatedAt = now;
    }
    saveHistory();

    bool hasPlan = false;
    bool hasFlow = false;
    if (m_drawerMode) {
        aiactions::Plan plan;
        flowchart::Spec fallback;
        hasPlan = aiactions::parsePlan(fullText, &plan);
        hasFlow = !hasPlan && flowchart::parseSpec(fullText, &fallback);
    } else {
        flowchart::Spec generated;
        hasFlow = flowchart::parseSpec(fullText, &generated);
    }

    emit streamingChanged(false);
    emit streamFinished(fullText, hasFlow, hasPlan);
}

void AiController::onServiceFailed(const QString &error)
{
    if (!m_streaming)
        return;
    m_streaming = false;
    const QString message = QStringLiteral("> ⚠️ 请求失败：%1").arg(error);
    const QDateTime now = QDateTime::currentDateTime();
    ai::Conversation *conv = m_activeId.isEmpty() ? nullptr : m_store.find(m_activeId);
    if (conv && !conv->messages.isEmpty()
        && conv->messages.last().role == ai::Message::Role::Assistant) {
        conv->messages.last().content = message;
        conv->messages.last().timestamp = now;
        conv->updatedAt = now;
    }
    saveHistory();
    emit streamingChanged(false);
    emit streamFailed(error);
}

QString AiController::makeConversationTitle(const QString &firstMessage) const
{
    QString title = firstMessage.simplified();
    if (title.isEmpty())
        title = QStringLiteral("新对话");
    if (title.size() > 18)
        title = title.left(18) + QStringLiteral("…");
    return title;
}

void AiController::saveHistory()
{
    if (!m_drawerMode)
        m_store.save();
}
