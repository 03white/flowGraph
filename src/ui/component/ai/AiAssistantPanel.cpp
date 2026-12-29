#include "ui/component/ai/AiAssistantPanel.h"

#include "ui/component/ai/AiMarkdown.h"
#include "ui/component/ai/AiService.h"
#include "ui/component/button/IconButton.h"
#include "ui/component/icon/SvgIcon.h"
#include "ui/component/popup/ContextMenu.h"
#include "ui/component/popup/Dialog.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDate>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QIcon>
#include <QPropertyAnimation>
#include <QResizeEvent>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QShowEvent>
#include <QTextCursor>
#include <QTextDocument>
#include <QTimer>
#include <QVBoxLayout>

#include <functional>

namespace {

// 多行输入框：Enter 发送，Shift+Enter 换行
class AiInputEdit : public QPlainTextEdit
{
public:
    explicit AiInputEdit(QWidget *parent = nullptr)
        : QPlainTextEdit(parent)
    {
    }

    std::function<void()> onSubmit;

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        const bool enter = event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter;
        if (enter && !(event->modifiers() & Qt::ShiftModifier)) {
            event->accept();
            if (onSubmit)
                onSubmit();
            return;
        }
        QPlainTextEdit::keyPressEvent(event);
    }
};

constexpr int kSidebarExpandedWidth = 184;
constexpr int kSidebarContentWidth = 168;

const char *kAiStyle = R"(
QWidget#AiPanelCard { background: #FFFFFF; border: none; border-radius: 0px; }
QWidget#AiSidebar {
    background: #F7F8FA; border: none; border-right: 1px solid #EEF0F3;
    border-radius: 0px;
}
QPushButton#AiNewChatButton {
    background: transparent; color: #1F2329; border: none; border-radius: 8px;
    font-size: 13px; font-weight: 500; padding: 0 8px; min-height: 34px; text-align: left;
}
QPushButton#AiNewChatButton:hover { background: #E8EAED; }
QPushButton#AiNewChatButton:pressed { background: #E1E4E8; }
QPushButton#AiNewChatButton:disabled { color: #C9CDD4; }
QLabel#AiSidebarLabel { color: #86909C; font-size: 11px; padding: 4px 2px 0 2px; }
QLabel#AiLocalHint { color: #A2A7AF; font-size: 11px; }
QListWidget#AiHistoryList {
    background: transparent; border: none; outline: none;
    font-size: 13px; color: #4E5969;
}
QListWidget#AiHistoryList::item {
    padding: 7px 8px; border-radius: 8px; margin: 1px 0; color: #4E5969;
}
QListWidget#AiHistoryList::item:hover { background: #E8EAED; color: #1F2329; }
QListWidget#AiHistoryList::item:selected { background: #E1E4E8; color: #1F2329; font-weight: 600; }
QListWidget#AiHistoryList::item:disabled {
    color: #A2A7AF; font-size: 11px; padding: 8px 4px 2px 4px; background: transparent;
}
QPushButton#AiClearHistoryButton {
    background: transparent; border: none; color: #86909C; font-size: 11px; padding: 2px 0;
    text-align: left;
}
QPushButton#AiClearHistoryButton:hover { color: #E8503A; }
QPushButton#AiClearHistoryButton:disabled { color: #C9CDD4; }

QWidget#AiChatArea { background: #FFFFFF; border-radius: 0px; }
QWidget#AiChatBody, QWidget#AiInputBottomSpacer { background: transparent; }
QWidget#AiChatHeader { background: transparent; border: none; }
QLabel#AiChatTitle { color: #1F2329; font-size: 15px; font-weight: 600; }
QLabel#AiChatSubtitle { color: #86909C; font-size: 12px; }
QLabel#AiChatBadge {
    background: #F2F3F5; color: #86909C; border-radius: 6px; font-size: 11px;
    padding: 2px 8px;
}
QScrollArea#AiChatScroll { background: #FFFFFF; border: none; }
QWidget#AiMessagesContainer { background: #FFFFFF; }
QLabel#AiWelcomeTitle { color: #1F2329; font-size: 18px; font-weight: 600; }
QLabel#AiWelcomeHint { color: #86909C; font-size: 13px; }
QPushButton#AiSuggestion {
    background: transparent; color: #4E5969; border: none; border-radius: 0px;
    font-size: 13px; padding: 4px 8px; text-align: left;
}
QPushButton#AiSuggestion:hover { background: transparent; color: #3668D8; }
QLabel#AiUserBubble {
    background: #E4E7EB; color: #1F2329; border-radius: 12px; padding: 10px 14px;
    font-size: 13px;
}
QWidget#AiAssistantBubble {
    background: transparent; border: none; border-radius: 0px;
}
QLabel#AiMessageText { background: transparent; color: #1F2329; font-size: 13px; }
QPushButton#AiMsgAction {
    background: transparent; border: none; color: #86909C; font-size: 11px; padding: 0;
}
QPushButton#AiMsgAction:hover { color: #3668D8; }
QWidget#AiInputArea { background: #FFFFFF; border: none; }
QWidget#AiInputCard {
    background: #FFFFFF; border: 1px solid #E5E6EB; border-radius: 10px;
}
QPlainTextEdit#AiInputEdit {
    background: transparent; border: none; color: #1F2329; font-size: 13px;
    selection-background-color: #4A7AF0; selection-color: #FFFFFF; padding: 0;
}
QLabel#AiInputHint { color: #A2A7AF; font-size: 11px; }
QPushButton#AiSendButton {
    background: #4A7AF0; color: #FFFFFF; border: none; border-radius: 16px; padding: 0;
}
QPushButton#AiSendButton:hover { background: #3E6CE0; }
QPushButton#AiSendButton:pressed { background: #3668D8; }
QPushButton#AiSendButton:disabled { background: #C9CDD4; }
)";

void clearLayoutItems(QLayout *layout)
{
    if (!layout)
        return;
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        } else if (QLayout *child = item->layout()) {
            clearLayoutItems(child);
            delete child;
        }
        delete item;
    }
}

} // namespace

AiAssistantPanel::AiAssistantPanel(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("AiAssistantPanel"));
    setStyleSheet(QString::fromUtf8(kAiStyle));
    m_store.load();
    buildUi();

    if (!m_store.conversations().isEmpty()) {
        const ai::Conversation &latest = m_store.conversations().first();
        m_activeId = latest.id;
        updateChatHeader();
        rebuildMessagesView();
    } else {
        updateChatHeader();
        rebuildMessagesView();
    }
    refreshHistoryList();
    QTimer::singleShot(0, this, [this] { updateBottomSpacer(false); });
}

AiAssistantPanel::~AiAssistantPanel()
{
    if (m_service && m_service->isStreaming())
        m_service->cancel();
    m_store.save();
}

void AiAssistantPanel::setSidebarWidth(int width)
{
    m_sidebarWidth = width;
    if (m_sidebar)
        m_sidebar->setFixedWidth(width);
}

void AiAssistantPanel::setBottomSpacerHeight(int height)
{
    m_bottomSpacerHeight = qMax(0, height);
    if (m_bottomSpacer)
        m_bottomSpacer->setFixedHeight(m_bottomSpacerHeight);
}

bool AiAssistantPanel::isEmptyChat() const
{
    if (m_activeId.isEmpty())
        return true;
    const ai::Conversation *conv = m_store.find(m_activeId);
    return !conv || conv->messages.isEmpty();
}

void AiAssistantPanel::updateBottomSpacer(bool animate)
{
    if (!m_chatBody || !m_inputArea || !m_bottomSpacer)
        return;
    int target = 0;
    if (isEmptyChat()) {
        const int available = m_chatBody->height() - m_inputArea->height();
        target = qMax(0, available / 2);
    }
    if (!animate || !isVisible() || target == m_bottomSpacerHeight || !m_bottomSpacerAnim) {
        if (m_bottomSpacerAnim)
            m_bottomSpacerAnim->stop();
        setBottomSpacerHeight(target);
        return;
    }
    m_bottomSpacerAnim->stop();
    m_bottomSpacerAnim->setStartValue(m_bottomSpacerHeight);
    m_bottomSpacerAnim->setEndValue(target);
    m_bottomSpacerAnim->start();
}

void AiAssistantPanel::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateBottomSpacer(false);
}

void AiAssistantPanel::toggleSidebar()
{
    if (!m_sidebar || !m_sidebarAnim)
        return;
    m_sidebarExpanded = !m_sidebarExpanded;
    const int target = m_sidebarExpanded ? kSidebarExpandedWidth : 0;
    if (m_sidebarExpanded && m_sidebarContent)
        m_sidebarContent->show();
    m_sidebarAnim->stop();
    m_sidebarAnim->setStartValue(m_sidebar->width());
    m_sidebarAnim->setEndValue(target);
    m_sidebarAnim->start();
    if (m_sidebarToggleButton)
        m_sidebarToggleButton->setToolTip(m_sidebarExpanded ? QStringLiteral("收起历史对话")
                                                            : QStringLiteral("展开历史对话"));
}

void AiAssistantPanel::buildUi()
{
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto *card = new QWidget(this);
    card->setObjectName(QStringLiteral("AiPanelCard"));
    root->addWidget(card);
    auto *cardLayout = new QHBoxLayout(card);
    cardLayout->setContentsMargins(0, 0, 0, 0);
    cardLayout->setSpacing(0);

    // ---------------- 左侧历史对话栏（可折叠） ----------------
    auto *sidebar = new QWidget(card);
    sidebar->setObjectName(QStringLiteral("AiSidebar"));
    sidebar->setFixedWidth(kSidebarExpandedWidth);
    m_sidebar = sidebar;
    auto *sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(8, 10, 8, 10);
    sideLayout->setSpacing(6);

    m_sidebarContent = new QWidget(sidebar);
    m_sidebarContent->setFixedWidth(kSidebarContentWidth);
    auto *contentLayout = new QVBoxLayout(m_sidebarContent);
    contentLayout->setContentsMargins(0, 2, 0, 0);
    contentLayout->setSpacing(8);

    m_newChatButton = new QPushButton(QStringLiteral("＋  新对话"), m_sidebarContent);
    m_newChatButton->setObjectName(QStringLiteral("AiNewChatButton"));
    m_newChatButton->setCursor(Qt::PointingHandCursor);
    connect(m_newChatButton, &QPushButton::clicked, this, &AiAssistantPanel::startNewConversation);
    contentLayout->addWidget(m_newChatButton);

    auto *historyLabel = new QLabel(QStringLiteral("历史对话"), m_sidebarContent);
    historyLabel->setObjectName(QStringLiteral("AiSidebarLabel"));
    contentLayout->addWidget(historyLabel);

    m_historyList = new QListWidget(m_sidebarContent);
    m_historyList->setObjectName(QStringLiteral("AiHistoryList"));
    m_historyList->setFrameShape(QFrame::NoFrame);
    m_historyList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_historyList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_historyList->setContextMenuPolicy(Qt::CustomContextMenu);
    m_historyList->setSpacing(0);
    connect(m_historyList, &QListWidget::currentItemChanged, this,
            [this](QListWidgetItem *current, QListWidgetItem *) {
                if (!current)
                    return;
                const QString id = current->data(Qt::UserRole).toString();
                if (!id.isEmpty() && id != m_activeId)
                    selectConversation(id);
            });
    connect(m_historyList, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QListWidgetItem *item = m_historyList->itemAt(pos);
        if (!item)
            return;
        const QString id = item->data(Qt::UserRole).toString();
        if (id.isEmpty())
            return;
        ContextMenu menu(this);
        QAction *rename = menu.addAction(QStringLiteral("重命名…"));
        QAction *remove = menu.addAction(QStringLiteral("删除对话"));
        QAction *chosen = menu.exec(m_historyList->viewport()->mapToGlobal(pos));
        if (chosen == rename) {
            bool ok = false;
            const QString name = Dialog::inputText(this, QStringLiteral("重命名对话"),
                                                   QStringLiteral("对话标题："),
                                                   item->text(), &ok);
            if (ok && !name.trimmed().isEmpty()) {
                m_store.renameConversation(id, name);
                m_store.save();
                refreshHistoryList();
                if (id == m_activeId)
                    updateChatHeader();
            }
        } else if (chosen == remove) {
            if (!Dialog::confirm(this, QStringLiteral("删除对话"),
                                 QStringLiteral("确定删除对话「%1」吗？删除后无法恢复。").arg(item->text())))
                return;
            m_store.removeConversation(id);
            m_store.save();
            if (id == m_activeId)
                startNewConversation();
            else
                refreshHistoryList();
        }
    });
    contentLayout->addWidget(m_historyList, 1);

    auto *footerRow = new QHBoxLayout();
    footerRow->setContentsMargins(0, 0, 0, 0);
    footerRow->setSpacing(6);
    auto *localHint = new QLabel(QStringLiteral("历史保存在本地"), m_sidebarContent);
    localHint->setObjectName(QStringLiteral("AiLocalHint"));
    footerRow->addWidget(localHint);
    footerRow->addStretch(1);
    m_clearHistoryButton = new QPushButton(QStringLiteral("清空"), m_sidebarContent);
    m_clearHistoryButton->setObjectName(QStringLiteral("AiClearHistoryButton"));
    m_clearHistoryButton->setCursor(Qt::PointingHandCursor);
    connect(m_clearHistoryButton, &QPushButton::clicked, this, [this] {
        if (m_store.conversations().isEmpty())
            return;
        if (!Dialog::confirm(this, QStringLiteral("清空历史对话"),
                             QStringLiteral("确定清空全部历史对话吗？删除后无法恢复。")))
            return;
        m_store.clear();
        m_store.save();
        startNewConversation();
    });
    footerRow->addWidget(m_clearHistoryButton);
    contentLayout->addLayout(footerRow);
    sideLayout->addWidget(m_sidebarContent, 1);

    m_sidebarAnim = new QPropertyAnimation(this, "sidebarWidth", this);
    m_sidebarAnim->setDuration(220);
    m_sidebarAnim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_sidebarAnim, &QPropertyAnimation::finished, this, [this] {
        if (m_sidebar && m_sidebarContent) {
            if (m_sidebarExpanded)
                m_sidebarContent->show();
            else
                m_sidebarContent->hide();
        }
    });
    cardLayout->addWidget(sidebar);

    // ---------------- 右侧聊天区 ----------------
    auto *chatArea = new QWidget(card);
    chatArea->setObjectName(QStringLiteral("AiChatArea"));
    auto *chatLayout = new QVBoxLayout(chatArea);
    chatLayout->setContentsMargins(0, 0, 0, 0);
    chatLayout->setSpacing(0);

    auto *header = new QWidget(chatArea);
    header->setObjectName(QStringLiteral("AiChatHeader"));
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(10, 8, 20, 8);
    headerLayout->setSpacing(8);
    m_sidebarToggleButton = new IconButton(header);
    m_sidebarToggleButton->setObjectName(QStringLiteral("AiSidebarToggleButton"));
    m_sidebarToggleButton->setIconName(QStringLiteral("sidebar"), 16);
    m_sidebarToggleButton->setToolTip(QStringLiteral("收起历史对话"));
    m_sidebarToggleButton->setFixedSize(28, 28);
    connect(m_sidebarToggleButton, &IconButton::clicked, this, &AiAssistantPanel::toggleSidebar);
    headerLayout->addWidget(m_sidebarToggleButton, 0, Qt::AlignVCenter);
    m_chatTitle = new QLabel(QStringLiteral("新对话"), header);
    m_chatTitle->setObjectName(QStringLiteral("AiChatTitle"));
    headerLayout->addWidget(m_chatTitle);
    m_chatSubtitle = new QLabel(header);
    m_chatSubtitle->setObjectName(QStringLiteral("AiChatSubtitle"));
    headerLayout->addWidget(m_chatSubtitle);
    headerLayout->addStretch(1);
    auto *badge = new QLabel(QStringLiteral("Mock 演示"), header);
    badge->setObjectName(QStringLiteral("AiChatBadge"));
    headerLayout->addWidget(badge);
    chatLayout->addWidget(header);
    auto *headerLine = new QFrame(chatArea);
    headerLine->setFixedHeight(1);
    headerLine->setStyleSheet(QStringLiteral("background: #EEF0F3; border: none;"));
    chatLayout->addWidget(headerLine);

    m_chatBody = new QWidget(chatArea);
    m_chatBody->setObjectName(QStringLiteral("AiChatBody"));
    auto *chatBodyLayout = new QVBoxLayout(m_chatBody);
    chatBodyLayout->setContentsMargins(0, 0, 0, 0);
    chatBodyLayout->setSpacing(0);

    m_chatScroll = new QScrollArea(m_chatBody);
    m_chatScroll->setObjectName(QStringLiteral("AiChatScroll"));
    m_chatScroll->setWidgetResizable(true);
    m_chatScroll->setFrameShape(QFrame::NoFrame);
    m_chatScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_messagesWidget = new QWidget(m_chatScroll);
    m_messagesWidget->setObjectName(QStringLiteral("AiMessagesContainer"));
    m_messagesLayout = new QVBoxLayout(m_messagesWidget);
    m_messagesLayout->setContentsMargins(20, 16, 20, 16);
    m_messagesLayout->setSpacing(14);
    m_chatScroll->setWidget(m_messagesWidget);
    chatBodyLayout->addWidget(m_chatScroll, 1);

    // 输入区
    auto *inputArea = new QWidget(m_chatBody);
    inputArea->setObjectName(QStringLiteral("AiInputArea"));
    auto *inputAreaLayout = new QVBoxLayout(inputArea);
    inputAreaLayout->setContentsMargins(16, 8, 16, 12);
    inputAreaLayout->setSpacing(4);

    auto *inputCard = new QWidget(inputArea);
    inputCard->setObjectName(QStringLiteral("AiInputCard"));
    auto *inputCardLayout = new QVBoxLayout(inputCard);
    inputCardLayout->setContentsMargins(12, 8, 10, 8);
    inputCardLayout->setSpacing(4);

    auto *inputEdit = new AiInputEdit(inputCard);
    inputEdit->setObjectName(QStringLiteral("AiInputEdit"));
    inputEdit->setPlaceholderText(QStringLiteral("给 FGS AI 助手发送消息…（Enter 发送，Shift+Enter 换行）"));
    inputEdit->setFrameShape(QFrame::NoFrame);
    inputEdit->setFixedHeight(48);
    inputEdit->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    inputEdit->onSubmit = [this] { sendMessage(); };
    m_input = inputEdit;
    inputCardLayout->addWidget(m_input);

    auto *inputFooter = new QHBoxLayout();
    inputFooter->setContentsMargins(0, 0, 0, 0);
    inputFooter->setSpacing(4);

    m_attachButton = new IconButton(inputCard);
    m_attachButton->setObjectName(QStringLiteral("AiAttachButton"));
    m_attachButton->setIconName(QStringLiteral("plus"), 16);
    m_attachButton->setToolTip(QStringLiteral("上传文件（即将支持）"));
    m_attachButton->setFixedSize(28, 28);
    connect(m_attachButton, &IconButton::clicked, this, [this] {
        Dialog::info(this, QStringLiteral("上传文件"),
                     QStringLiteral("文件上传功能将在接入真实 AI 服务后开放。"));
    });
    inputFooter->addWidget(m_attachButton, 0, Qt::AlignVCenter);
    inputFooter->addStretch(1);

    m_voiceButton = new IconButton(inputCard);
    m_voiceButton->setObjectName(QStringLiteral("AiVoiceButton"));
    m_voiceButton->setIconName(QStringLiteral("mic"), 16);
    m_voiceButton->setToolTip(QStringLiteral("语音输入（即将支持）"));
    m_voiceButton->setFixedSize(28, 28);
    connect(m_voiceButton, &IconButton::clicked, this, [this] {
        Dialog::info(this, QStringLiteral("语音输入"),
                     QStringLiteral("语音输入功能将在接入真实 AI 服务后开放。"));
    });
    inputFooter->addWidget(m_voiceButton, 0, Qt::AlignVCenter);

    m_sendButton = new QPushButton(inputCard);
    m_sendButton->setObjectName(QStringLiteral("AiSendButton"));
    m_sendButton->setFixedSize(32, 32);
    m_sendButton->setIconSize(QSize(16, 16));
    m_sendButton->setIcon(QIcon(svgicons::pixmap(QStringLiteral("send"), 16, Qt::white)));
    m_sendButton->setToolTip(QStringLiteral("发送"));
    m_sendButton->setCursor(Qt::PointingHandCursor);
    connect(m_sendButton, &QPushButton::clicked, this, [this] {
        if (m_streaming)
            stopStreaming();
        else
            sendMessage();
    });
    inputFooter->addWidget(m_sendButton, 0, Qt::AlignVCenter);
    inputCardLayout->addLayout(inputFooter);
    inputAreaLayout->addWidget(inputCard);

    auto *tip = new QLabel(QStringLiteral("当前为本地 Mock 回复 · 历史记录保存在本地；接入真实 AI 服务后可生成可编辑流程图。"),
                           inputArea);
    tip->setObjectName(QStringLiteral("AiInputHint"));
    inputAreaLayout->addWidget(tip);

    m_inputArea = inputArea;
    chatBodyLayout->addWidget(m_inputArea);
    m_bottomSpacer = new QWidget(m_chatBody);
    m_bottomSpacer->setObjectName(QStringLiteral("AiInputBottomSpacer"));
    m_bottomSpacer->setFixedHeight(0);
    chatBodyLayout->addWidget(m_bottomSpacer);
    chatLayout->addWidget(m_chatBody, 1);
    cardLayout->addWidget(chatArea, 1);

    connect(m_input, &QPlainTextEdit::textChanged, this, [this] { updateInputHeight(); });

    m_bottomSpacerAnim = new QPropertyAnimation(this, "bottomSpacerHeight", this);
    m_bottomSpacerAnim->setDuration(220);
    m_bottomSpacerAnim->setEasingCurve(QEasingCurve::OutCubic);

    m_service = new MockAiService(this);
    connect(m_service, &IAiService::started, this, &AiAssistantPanel::onServiceStarted);
    connect(m_service, &IAiService::chunk, this, &AiAssistantPanel::onServiceChunk);
    connect(m_service, &IAiService::finished, this, &AiAssistantPanel::onServiceFinished);
    connect(m_service, &IAiService::failed, this, &AiAssistantPanel::onServiceFailed);

    updateInputHeight();
}

QString AiAssistantPanel::makeConversationTitle(const QString &firstMessage) const
{
    QString title = firstMessage.simplified();
    if (title.isEmpty())
        title = QStringLiteral("新对话");
    if (title.size() > 18)
        title = title.left(18) + QStringLiteral("…");
    return title;
}

void AiAssistantPanel::updateChatHeader()
{
    if (!m_chatTitle || !m_chatSubtitle)
        return;
    const ai::Conversation *conv = m_activeId.isEmpty() ? nullptr : m_store.find(m_activeId);
    if (conv) {
        m_chatTitle->setText(conv->title);
        m_chatSubtitle->setText(QStringLiteral("· %1 条消息").arg(conv->messages.size()));
    } else {
        m_chatTitle->setText(QStringLiteral("新对话"));
        m_chatSubtitle->setText(QStringLiteral("· 随时开始新的对话"));
    }
}

void AiAssistantPanel::refreshHistoryList()
{
    if (!m_historyList)
        return;
    m_store.sortByUpdatedDesc();
    const QSignalBlocker blocker(m_historyList);
    m_historyList->clear();

    const QDate today = QDate::currentDate();
    int lastCategory = -1;
    const auto categoryOf = [today](const QDateTime &dt) {
        const qint64 days = dt.date().daysTo(today);
        if (days <= 0)
            return 0; // 今天
        if (days <= 7)
            return 1; // 近 7 天
        return 2; // 更早
    };
    const QStringList categories = {QStringLiteral("今天"), QStringLiteral("近 7 天"),
                                    QStringLiteral("更早")};

    QListWidgetItem *currentItem = nullptr;
    for (const ai::Conversation &conv : m_store.conversations()) {
        const int cat = categoryOf(conv.updatedAt);
        if (cat != lastCategory) {
            lastCategory = cat;
            auto *header = new QListWidgetItem(categories.at(cat), m_historyList);
            header->setFlags(Qt::NoItemFlags);
            header->setSizeHint(QSize(0, 26));
        }
        auto *item = new QListWidgetItem(conv.title, m_historyList);
        item->setData(Qt::UserRole, conv.id);
        item->setToolTip(conv.title);
        item->setSizeHint(QSize(0, 34));
        if (conv.id == m_activeId)
            currentItem = item;
    }
    if (currentItem)
        m_historyList->setCurrentItem(currentItem);
    if (m_clearHistoryButton)
        m_clearHistoryButton->setEnabled(!m_store.conversations().isEmpty());
}

void AiAssistantPanel::clearMessagesLayout()
{
    m_streamLabel = nullptr;
    clearLayoutItems(m_messagesLayout);
}

QWidget *AiAssistantPanel::createWelcomeWidget()
{
    auto *box = new QWidget(m_messagesWidget);
    box->setObjectName(QStringLiteral("AiWelcomeBox"));
    auto *layout = new QVBoxLayout(box);
    layout->setContentsMargins(24, 8, 24, 8);
    layout->setSpacing(6);
    layout->addStretch(1);

    auto *icon = new QLabel(box);
    icon->setPixmap(svgicons::pixmap(QStringLiteral("ai-assistant"), 44, Qt::white));
    icon->setAlignment(Qt::AlignCenter);
    layout->addWidget(icon);

    auto *title = new QLabel(QStringLiteral("你好，我是 FGS AI 助手"), box);
    title->setObjectName(QStringLiteral("AiWelcomeTitle"));
    title->setAlignment(Qt::AlignCenter);
    layout->addWidget(title);

    auto *hint = new QLabel(
        QStringLiteral("可以让我帮你梳理业务流程、整理审批/登录流程，或给出流程图布局建议。\n当前为本地 Mock 演示，回复会以 Markdown 格式呈现。"),
        box);
    hint->setObjectName(QStringLiteral("AiWelcomeHint"));
    hint->setAlignment(Qt::AlignCenter);
    hint->setWordWrap(true);
    layout->addWidget(hint);
    layout->addSpacing(2);

    struct Suggestion
    {
        const char *text;
        const char *prompt;
    };
    const Suggestion suggestions[] = {
        {"帮我设计一个审批流程", "帮我设计一个审批流程，包含通过和驳回分支"},
        {"梳理用户登录流程", "帮我梳理一个用户登录流程，包括异常分支"},
        {"优化流程图布局", "给我一些优化流程图布局的建议"},
    };
    for (const Suggestion &suggestion : suggestions) {
        auto *button = new QPushButton(QString::fromUtf8(suggestion.text), box);
        button->setObjectName(QStringLiteral("AiSuggestion"));
        button->setCursor(Qt::PointingHandCursor);
        button->setMinimumWidth(280);
        button->setMaximumWidth(360);
        button->setFixedHeight(32);
        const QString prompt = QString::fromUtf8(suggestion.prompt);
        connect(button, &QPushButton::clicked, this, [this, prompt] {
            if (m_streaming)
                return;
            m_input->setPlainText(prompt);
            m_input->moveCursor(QTextCursor::End);
            sendMessage();
        });
        layout->addWidget(button, 0, Qt::AlignHCenter);
    }
    layout->addStretch(1);
    return box;
}

QWidget *AiAssistantPanel::createUserBubble(const QString &text)
{
    auto *row = new QWidget(m_messagesWidget);
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addStretch(1);

    auto *bubble = new QLabel(text, row);
    bubble->setObjectName(QStringLiteral("AiUserBubble"));
    bubble->setWordWrap(true);
    bubble->setTextFormat(Qt::PlainText);
    bubble->setTextInteractionFlags(Qt::TextSelectableByMouse);
    bubble->setMaximumWidth(560);
    bubble->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
    layout->addWidget(bubble, 0, Qt::AlignTop);
    return row;
}

QWidget *AiAssistantPanel::createAssistantBubble(const QString &markdown, QLabel **textLabelOut)
{
    auto *row = new QWidget(m_messagesWidget);
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    auto *avatar = new QLabel(row);
    avatar->setFixedSize(28, 28);
    avatar->setPixmap(svgicons::pixmap(QStringLiteral("ai-assistant"), 24, Qt::white));
    avatar->setAlignment(Qt::AlignCenter);
    layout->addWidget(avatar, 0, Qt::AlignTop);

    auto *bubble = new QWidget(row);
    bubble->setObjectName(QStringLiteral("AiAssistantBubble"));
    auto *bubbleLayout = new QVBoxLayout(bubble);
    bubbleLayout->setContentsMargins(0, 2, 0, 0);
    bubbleLayout->setSpacing(6);

    auto *textLabel = new QLabel(bubble);
    textLabel->setObjectName(QStringLiteral("AiMessageText"));
    textLabel->setWordWrap(true);
    textLabel->setTextFormat(Qt::RichText);
    textLabel->setOpenExternalLinks(true);
    textLabel->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::LinksAccessibleByMouse);
    textLabel->setMaximumWidth(760);
    textLabel->setProperty("markdown", markdown);
    textLabel->setText(ai::markdown::toHtml(markdown));
    bubbleLayout->addWidget(textLabel);

    auto *actionRow = new QHBoxLayout();
    actionRow->setContentsMargins(0, 0, 0, 0);
    actionRow->setSpacing(10);
    auto *copyButton = new QPushButton(QStringLiteral("复制"), bubble);
    copyButton->setObjectName(QStringLiteral("AiMsgAction"));
    copyButton->setCursor(Qt::PointingHandCursor);
    connect(copyButton, &QPushButton::clicked, this, [textLabel, copyButton] {
        QApplication::clipboard()->setText(textLabel->property("markdown").toString());
        copyButton->setText(QStringLiteral("已复制"));
        QTimer::singleShot(1200, copyButton, [copyButton] {
            if (copyButton)
                copyButton->setText(QStringLiteral("复制"));
        });
    });
    actionRow->addWidget(copyButton);
    actionRow->addStretch(1);
    bubbleLayout->addLayout(actionRow);

    layout->addWidget(bubble, 0, Qt::AlignTop);
    layout->addStretch(1);

    if (textLabelOut)
        *textLabelOut = textLabel;
    return row;
}

QLabel *AiAssistantPanel::lastAssistantMessageLabel() const
{
    if (!m_messagesLayout)
        return nullptr;
    for (int i = m_messagesLayout->count() - 1; i >= 0; --i) {
        QLayoutItem *item = m_messagesLayout->itemAt(i);
        if (!item || !item->widget())
            continue;
        if (auto *label = item->widget()->findChild<QLabel *>(QStringLiteral("AiMessageText")))
            return label;
    }
    return nullptr;
}

void AiAssistantPanel::rebuildMessagesView()
{
    clearMessagesLayout();
    const ai::Conversation *conv = m_activeId.isEmpty() ? nullptr : m_store.find(m_activeId);
    if (!conv || conv->messages.isEmpty()) {
        m_messagesLayout->addWidget(createWelcomeWidget(), 1);
    } else {
        for (const ai::Message &message : conv->messages) {
            if (message.role == ai::Message::Role::User)
                m_messagesLayout->addWidget(createUserBubble(message.content));
            else
                m_messagesLayout->addWidget(createAssistantBubble(message.content, nullptr));
        }
        m_messagesLayout->addStretch(1);
    }
    scrollToBottom();
}

void AiAssistantPanel::selectConversation(const QString &id)
{
    if (m_streaming)
        stopStreaming();
    const ai::Conversation *conv = m_store.find(id);
    if (!conv)
        return;
    m_activeId = id;
    m_store.sortByUpdatedDesc();
    updateChatHeader();
    rebuildMessagesView();
    updateBottomSpacer(true);
    refreshHistoryList();
    if (m_input)
        m_input->setFocus();
}

void AiAssistantPanel::startNewConversation()
{
    if (m_streaming)
        stopStreaming();
    m_activeId.clear();
    updateChatHeader();
    rebuildMessagesView();
    updateBottomSpacer(true);
    refreshHistoryList();
    if (m_historyList)
        m_historyList->clearSelection();
    if (m_input)
        m_input->setFocus();
}

void AiAssistantPanel::sendMessage()
{
    if (m_streaming || !m_input)
        return;
    const QString text = m_input->toPlainText().trimmed();
    if (text.isEmpty())
        return;
    if (!m_service)
        return;

    ai::Conversation *conv = m_activeId.isEmpty() ? nullptr : m_store.find(m_activeId);
    if (!conv) {
        ai::Conversation &created = m_store.createConversation(makeConversationTitle(text));
        m_activeId = created.id;
        conv = m_store.find(m_activeId);
        refreshHistoryList();
    }
    if (!conv)
        return;

    const QDateTime now = QDateTime::currentDateTime();
    ai::Message userMessage;
    userMessage.role = ai::Message::Role::User;
    userMessage.content = text;
    userMessage.timestamp = now;
    conv->messages.append(userMessage);
    conv->updatedAt = now;

    // 占位的助手消息将在流式回复结束后回填
    ai::Message assistantMessage;
    assistantMessage.role = ai::Message::Role::Assistant;
    assistantMessage.content = QString();
    assistantMessage.timestamp = now;
    conv->messages.append(assistantMessage);
    m_streamingText.clear();
    m_store.save();

    m_input->clear();
    updateInputHeight();
    updateChatHeader();
    rebuildMessagesView();
    updateBottomSpacer(true);

    // 重新取 pointer（rebuild 不改 store，但保险起见）
    conv = m_store.find(m_activeId);
    if (!conv || conv->messages.size() < 2)
        return;
    m_streamLabel = lastAssistantMessageLabel();

    m_streaming = true;
    setStreamingUi(true);
    m_service->sendMessage(text);
}

void AiAssistantPanel::stopStreaming()
{
    if (!m_streaming || !m_service)
        return;
    m_service->cancel();
}

void AiAssistantPanel::onServiceStarted()
{
    // 已经开始流式输出（占位气泡已在发送时创建）
}

void AiAssistantPanel::onServiceChunk(const QString &delta)
{
    if (!m_streaming)
        return;
    m_streamingText += delta;
    m_streamLabel = lastAssistantMessageLabel();
    if (m_streamLabel) {
        m_streamLabel->setProperty("markdown", m_streamingText);
        m_streamLabel->setText(ai::markdown::toHtml(m_streamingText));
    }
    ai::Conversation *conv = m_activeId.isEmpty() ? nullptr : m_store.find(m_activeId);
    if (conv && !conv->messages.isEmpty()
        && conv->messages.last().role == ai::Message::Role::Assistant) {
        conv->messages.last().content = m_streamingText;
    }
    scrollToBottom();
}

void AiAssistantPanel::onServiceFinished(const QString &fullText)
{
    if (!m_streaming)
        return;
    m_streaming = false;
    m_streamingText = fullText;
    ai::Conversation *conv = m_activeId.isEmpty() ? nullptr : m_store.find(m_activeId);
    if (conv && !conv->messages.isEmpty()
        && conv->messages.last().role == ai::Message::Role::Assistant) {
        conv->messages.last().content = fullText;
        conv->messages.last().timestamp = QDateTime::currentDateTime();
        conv->updatedAt = QDateTime::currentDateTime();
    }
    m_store.save();
    if (m_streamLabel) {
        m_streamLabel->setProperty("markdown", fullText);
        m_streamLabel->setText(ai::markdown::toHtml(fullText));
    }
    setStreamingUi(false);
    updateChatHeader();
    refreshHistoryList();
    scrollToBottom();
}

void AiAssistantPanel::onServiceFailed(const QString &error)
{
    if (!m_streaming)
        return;
    m_streaming = false;
    const QString message = QStringLiteral("> ⚠️ 请求失败：%1").arg(error);
    ai::Conversation *conv = m_activeId.isEmpty() ? nullptr : m_store.find(m_activeId);
    if (conv && !conv->messages.isEmpty()
        && conv->messages.last().role == ai::Message::Role::Assistant) {
        conv->messages.last().content = message;
        conv->updatedAt = QDateTime::currentDateTime();
    }
    m_store.save();
    if (m_streamLabel) {
        m_streamLabel->setProperty("markdown", message);
        m_streamLabel->setText(ai::markdown::toHtml(message));
    }
    setStreamingUi(false);
    updateChatHeader();
    refreshHistoryList();
}

void AiAssistantPanel::setStreamingUi(bool streaming)
{
    if (m_sendButton) {
        m_sendButton->setIcon(QIcon(svgicons::pixmap(streaming ? QStringLiteral("stop")
                                                               : QStringLiteral("send"),
                                                     streaming ? 12 : 16, Qt::white)));
        m_sendButton->setToolTip(streaming ? QStringLiteral("停止生成") : QStringLiteral("发送"));
        m_sendButton->setEnabled(streaming || (m_input && !m_input->toPlainText().trimmed().isEmpty()));
    }
    if (m_input)
        m_input->setReadOnly(streaming);
    if (m_historyList)
        m_historyList->setEnabled(!streaming);
    if (m_newChatButton)
        m_newChatButton->setEnabled(!streaming);
    if (m_clearHistoryButton)
        m_clearHistoryButton->setEnabled(!streaming && !m_store.conversations().isEmpty());
}

void AiAssistantPanel::updateInputHeight()
{
    if (!m_input)
        return;
    const int preferred = m_input->document()->size().height();
    const int height = qBound(44, int(preferred) + 14, 130);
    if (m_input->height() != height)
        m_input->setFixedHeight(height);
    if (m_sendButton && !m_streaming)
        m_sendButton->setEnabled(!m_input->toPlainText().trimmed().isEmpty());
    if (isEmptyChat())
        updateBottomSpacer(false);
}

void AiAssistantPanel::scrollToBottom()
{
    if (!m_chatScroll)
        return;
    QTimer::singleShot(0, this, [this] {
        if (m_chatScroll && m_chatScroll->verticalScrollBar())
            m_chatScroll->verticalScrollBar()->setValue(m_chatScroll->verticalScrollBar()->maximum());
    });
}
