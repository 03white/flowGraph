#pragma once

#include "ui/component/ai/AiHistoryStore.h"

#include <QWidget>

class IconButton;
class QLabel;
class QListWidget;
class QListWidgetItem;
class QPlainTextEdit;
class QPushButton;
class QPropertyAnimation;
class QScrollArea;
class QVBoxLayout;
class IAiService;

// 内嵌在首页右侧的 AI 助手页面：左侧历史对话 + 右侧聊天区（Markdown 消息、流式 Mock 回复）。
class AiAssistantPanel : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(int sidebarWidth READ sidebarWidth WRITE setSidebarWidth)
    Q_PROPERTY(int bottomSpacerHeight READ bottomSpacerHeight WRITE setBottomSpacerHeight)

public:
    explicit AiAssistantPanel(QWidget *parent = nullptr);
    ~AiAssistantPanel() override;

    QString activeConversationId() const { return m_activeId; }
    int sidebarWidth() const { return m_sidebarWidth; }
    void setSidebarWidth(int width);
    int bottomSpacerHeight() const { return m_bottomSpacerHeight; }
    void setBottomSpacerHeight(int height);

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    void buildUi();
    void refreshHistoryList();
    void selectConversation(const QString &id);
    void startNewConversation();
    void sendMessage();
    void stopStreaming();
    void toggleSidebar();
    bool isEmptyChat() const;
    void updateBottomSpacer(bool animate);
    void onServiceStarted();
    void onServiceChunk(const QString &delta);
    void onServiceFinished(const QString &fullText);
    void onServiceFailed(const QString &error);
    void rebuildMessagesView();
    QWidget *createWelcomeWidget();
    QWidget *createUserBubble(const QString &text);
    QWidget *createAssistantBubble(const QString &markdown, QLabel **textLabelOut);
    QLabel *lastAssistantMessageLabel() const;
    void updateChatHeader();
    void updateInputHeight();
    void setStreamingUi(bool streaming);
    void scrollToBottom();
    void clearMessagesLayout();
    QString makeConversationTitle(const QString &firstMessage) const;

    AiHistoryStore m_store;
    IAiService *m_service = nullptr;
    QString m_activeId;
    QString m_streamingText;
    bool m_streaming = false;

    QWidget *m_sidebar = nullptr;
    QWidget *m_sidebarContent = nullptr;
    IconButton *m_sidebarToggleButton = nullptr;
    IconButton *m_attachButton = nullptr;
    IconButton *m_voiceButton = nullptr;
    QPropertyAnimation *m_sidebarAnim = nullptr;
    QPropertyAnimation *m_bottomSpacerAnim = nullptr;
    QWidget *m_chatBody = nullptr;
    QWidget *m_inputArea = nullptr;
    QWidget *m_bottomSpacer = nullptr;
    int m_bottomSpacerHeight = 0;
    int m_sidebarWidth = 184;
    bool m_sidebarExpanded = true;
    QListWidget *m_historyList = nullptr;
    QPushButton *m_newChatButton = nullptr;
    QPushButton *m_clearHistoryButton = nullptr;
    QLabel *m_chatTitle = nullptr;
    QLabel *m_chatSubtitle = nullptr;
    QScrollArea *m_chatScroll = nullptr;
    QWidget *m_messagesWidget = nullptr;
    QVBoxLayout *m_messagesLayout = nullptr;
    QPlainTextEdit *m_input = nullptr;
    QPushButton *m_sendButton = nullptr;
    QLabel *m_streamLabel = nullptr;
};
