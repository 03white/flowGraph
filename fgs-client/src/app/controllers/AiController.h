#pragma once

#include "service/ai/AiHistoryStore.h"
#include "service/ai/AiTypes.h"

#include <QObject>
#include <QString>
#include <QVector>

#include <functional>

class OpenAiCompatibleService;

// AI 控制器：管理 AI 服务配置、对话历史、本地历史存储与流式会话状态，不依赖 Qt Widgets。
class AiController : public QObject
{
    Q_OBJECT

public:
    explicit AiController(bool drawerMode = false, const QString &historyPath = QString(),
                          QObject *parent = nullptr);
    ~AiController() override;

    bool isDrawerMode() const { return m_drawerMode; }

    // 配置
    ai::AiConfig config() const;
    bool isConfigured() const;
    void reloadConfig();
    QString configError(const ai::AiConfig &config) const;
    void saveConfig(const ai::AiConfig &config);

    // 对话历史
    void reloadHistory();
    const QVector<ai::Conversation> &conversations() const { return m_store.conversations(); }
    const ai::Conversation *conversation(const QString &id) const { return m_store.find(id); }
    const ai::Conversation *activeConversation() const;
    QString activeConversationId() const { return m_activeId; }
    void selectConversation(const QString &id);
    void startNewConversation();
    void renameConversation(const QString &id, const QString &title);
    void removeConversation(const QString &id);
    void clearConversations();
    void resetCanvasSession();
    void sortByUpdatedDesc();

    // 对话请求
    bool isStreaming() const { return m_streaming; }
    QString streamingText() const { return m_streamingText; }
    bool sendPrompt(const QString &text);
    void cancel();
    void setCanvasContextProvider(std::function<QString()> provider);

signals:
    void historyChanged();
    void streamingChanged(bool streaming);
    void streamChunk(const QString &delta);
    void streamFinished(const QString &fullText, bool hasFlowchart, bool hasDrawingPlan);
    void streamFailed(const QString &error);
    void configChanged();

private:
    void onServiceChunk(const QString &delta);
    void onServiceFinished(const QString &fullText);
    void onServiceFailed(const QString &error);
    QString makeConversationTitle(const QString &firstMessage) const;
    void saveHistory();

    OpenAiCompatibleService *m_service = nullptr;
    AiHistoryStore m_store;
    bool m_drawerMode = false;
    QString m_activeId;
    QString m_streamingText;
    bool m_streaming = false;
    std::function<QString()> m_canvasContextProvider;
};
