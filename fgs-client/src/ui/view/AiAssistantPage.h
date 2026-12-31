#pragma once

#include <QWidget>

#include <functional>

class AiController;
class IconButton;
class QLabel;
class QListWidget;
class QListWidgetItem;
class QPlainTextEdit;
class QPushButton;
class QPropertyAnimation;
class QScrollArea;
class QVBoxLayout;

// AI 助手页面：纯 UI 展示与交互，业务逻辑、历史存储与服务调用由 AiController 负责。
class AiAssistantPage : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(int sidebarWidth READ sidebarWidth WRITE setSidebarWidth)
    Q_PROPERTY(int bottomSpacerHeight READ bottomSpacerHeight WRITE setBottomSpacerHeight)

public:
    explicit AiAssistantPage(AiController *controller, QWidget *parent = nullptr,
                             bool drawerMode = false);
    ~AiAssistantPage() override;

    QString activeConversationId() const;
    int sidebarWidth() const { return m_sidebarWidth; }
    void setSidebarWidth(int width);
    int bottomSpacerHeight() const { return m_bottomSpacerHeight; }
    void setBottomSpacerHeight(int height);
    // 外部入口（例如顶部 AI 页签）预填并发送一条消息；未配置服务时先打开设置
    void sendPrompt(const QString &text);
    bool openSettingsDialog();
    // 重新加载配置与历史
    void reloadHistory();
    void focusInput();
    // 画布 AI 抽屉：由主窗口提供当前画布上下文序列化；切换文档时重置会话（不落盘）
    void setCanvasContextProvider(std::function<QString()> provider);
    void resetCanvasSession();

signals:
    void flowchartInsertRequested(const QString &sourceText);
    void aiDrawingRequested(const QString &sourceText);
    void closeRequested();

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
    void updateContentMargins();
    void updateAiStatus();
    bool isEmptyChat() const;
    void updateBottomSpacer(bool animate);
    void onHistoryChanged();
    void onStreamingChanged(bool streaming);
    void onStreamChunk(const QString &delta);
    void onStreamFinished(const QString &fullText, bool hasFlowchart, bool hasDrawingPlan);
    void onStreamFailed(const QString &error);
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

    AiController *m_controller = nullptr;
    QString m_streamingText;
    bool m_streaming = false;
    bool m_drawerMode = false;

    QWidget *m_sidebar = nullptr;
    QWidget *m_sidebarContent = nullptr;
    IconButton *m_sidebarToggleButton = nullptr;
    IconButton *m_attachButton = nullptr;
    IconButton *m_voiceButton = nullptr;
    QPropertyAnimation *m_sidebarAnim = nullptr;
    QPropertyAnimation *m_bottomSpacerAnim = nullptr;
    QWidget *m_chatBody = nullptr;
    QWidget *m_inputArea = nullptr;
    QVBoxLayout *m_inputAreaLayout = nullptr;
    QWidget *m_bottomSpacer = nullptr;
    int m_bottomSpacerHeight = 0;
    int m_sidebarWidth = 184;
    bool m_sidebarExpanded = true;
    QListWidget *m_historyList = nullptr;
    QPushButton *m_newChatButton = nullptr;
    QPushButton *m_clearHistoryButton = nullptr;
    QLabel *m_chatTitle = nullptr;
    QLabel *m_chatSubtitle = nullptr;
    QLabel *m_badge = nullptr;
    QLabel *m_inputHint = nullptr;
    QScrollArea *m_chatScroll = nullptr;
    QWidget *m_messagesWidget = nullptr;
    QVBoxLayout *m_messagesLayout = nullptr;
    QPlainTextEdit *m_input = nullptr;
    QPushButton *m_sendButton = nullptr;
    QLabel *m_streamLabel = nullptr;
};
