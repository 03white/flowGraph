#include "ui/component/ai/AiAssistantPanel.h"

#include "ui/component/ai/AiMarkdown.h"
#include "core/AiActions.h"
#include "core/Flowchart.h"
#include "ui/component/ai/AiService.h"
#include "ui/component/button/IconButton.h"
#include "ui/component/icon/SvgIcon.h"
#include "ui/component/popup/ContextMenu.h"
#include "ui/component/popup/Dialog.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QFormLayout>
#include <QLineEdit>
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
#include <QSignalBlocker>
#include <QShowEvent>
#include <QStyle>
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
QLabel#AiChatBadge[configured="true"] { background: #EAF7EF; color: #2BA471; }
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
    background: #EEF0F3; color: #1F2329; border-radius: 12px; padding: 10px 14px;
    font-size: 13px;
}
QWidget#AiAssistantBubble {
    background: transparent; border: none; border-radius: 0px;
}
QLabel#AiMessageText { background: transparent; color: #1F2329; font-size: 13px; }
QWidget#AiFlowchartCard {
    background: #F7F9FF; border: 1px solid #D6E2FF; border-radius: 8px;
}
QLabel#AiFlowchartTitle { color: #1F2329; font-size: 13px; font-weight: 600; }
QLabel#AiFlowchartMeta { color: #86909C; font-size: 11px; }
QPushButton#AiFlowchartInsertButton {
    background: #4A7AF0; color: #FFFFFF; border: none; border-radius: 6px;
    font-size: 12px; font-weight: 600; padding: 6px 12px;
}
QPushButton#AiFlowchartInsertButton:hover { background: #3E6CE0; }
QPushButton#AiFlowchartInsertButton:pressed { background: #3668D8; }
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

// 抽屉模式覆盖样式：背景透出外层 Card 的 #F5F5F5，与属性面板保持一致
const char *kAiDrawerStyleOverride = R"(
QWidget#AiPanelCard,
QWidget#AiChatArea,
QScrollArea#AiChatScroll,
QScrollArea#AiChatScroll > QWidget > QWidget,
QWidget#AiMessagesContainer,
QWidget#AiInputArea { background: transparent; }
QLabel#AiChatBadge { background: #E8EAEE; }
QLabel#AiUserBubble { background: #E6EAF0; }
QWidget#AiInputCard { background: #FFFFFF; border: 1px solid #E2E4E9; border-radius: 10px; }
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

AiAssistantPanel::AiAssistantPanel(QWidget *parent, bool drawerMode)
    : QWidget(parent)
    , m_drawerMode(drawerMode)
{
    setObjectName(QStringLiteral("AiAssistantPanel"));
    QString style = QString::fromUtf8(kAiStyle);
    if (m_drawerMode)
        style += QString::fromUtf8(kAiDrawerStyleOverride);
    setStyleSheet(style);
    if (!m_drawerMode)
        m_store.load();
    buildUi();

    if (m_drawerMode) {
        // 画布 AI 抽屉仅作用于当前画布：不显示历史侧栏与历史折叠入口，会话仅保存在内存中
        m_sidebarExpanded = false;
        if (m_sidebar)
            m_sidebar->hide();
        if (m_sidebarContent)
            m_sidebarContent->hide();
        if (m_sidebarToggleButton)
            m_sidebarToggleButton->hide();
    }

    if (!m_drawerMode && !m_store.conversations().isEmpty()) {
        const ai::Conversation &latest = m_store.conversations().first();
        m_activeId = latest.id;
    }
    updateChatHeader();
    rebuildMessagesView();
    refreshHistoryList();
    updateAiStatus();
    updateContentMargins();
    QTimer::singleShot(0, this, [this] {
        updateContentMargins();
        updateBottomSpacer(false);
    });
}

AiAssistantPanel::~AiAssistantPanel()
{
    if (m_service && m_service->isStreaming())
        m_service->cancel();
    saveHistory();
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
    updateContentMargins();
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
                saveHistory();
                refreshHistoryList();
                if (id == m_activeId)
                    updateChatHeader();
            }
        } else if (chosen == remove) {
            if (!Dialog::confirm(this, QStringLiteral("删除对话"),
                                 QStringLiteral("确定删除对话「%1」吗？删除后无法恢复。").arg(item->text())))
                return;
            m_store.removeConversation(id);
            saveHistory();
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
        saveHistory();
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
    headerLayout->setContentsMargins(m_drawerMode ? 12 : 10, 8, m_drawerMode ? 10 : 20, 8);
    headerLayout->setSpacing(m_drawerMode ? 4 : 8);
    m_sidebarToggleButton = new IconButton(header);
    m_sidebarToggleButton->setObjectName(QStringLiteral("AiSidebarToggleButton"));
    m_sidebarToggleButton->setIconName(QStringLiteral("sidebar"), 16);
    m_sidebarToggleButton->setToolTip(QStringLiteral("收起历史对话"));
    m_sidebarToggleButton->setFixedSize(28, 28);
    connect(m_sidebarToggleButton, &IconButton::clicked, this, &AiAssistantPanel::toggleSidebar);
    if (!m_drawerMode)
        headerLayout->addWidget(m_sidebarToggleButton, 0, Qt::AlignVCenter);
    m_chatTitle = new QLabel(header);
    m_chatTitle->setObjectName(QStringLiteral("AiChatTitle"));
    if (m_drawerMode) {
        const QPixmap aiLogo = svgicons::pixmapFitHeight(QStringLiteral("ai"), 18);
        if (!aiLogo.isNull())
            m_chatTitle->setPixmap(aiLogo);
        else
            m_chatTitle->setText(QStringLiteral("AI"));
        m_chatTitle->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        m_chatTitle->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        m_chatTitle->setToolTip(QStringLiteral("AI 助手"));
        m_chatTitle->setAccessibleName(QStringLiteral("AI"));
        headerLayout->addWidget(m_chatTitle, 0, Qt::AlignVCenter);
        headerLayout->addStretch(1);
    } else {
        m_chatTitle->setText(QStringLiteral("新对话"));
        headerLayout->addWidget(m_chatTitle, 0);
    }
    m_chatSubtitle = new QLabel(header);
    m_chatSubtitle->setObjectName(QStringLiteral("AiChatSubtitle"));
    if (m_drawerMode) {
        m_chatSubtitle->hide();
    } else {
        headerLayout->addWidget(m_chatSubtitle);
        headerLayout->addStretch(1);
    }
    m_badge = new QLabel(QStringLiteral("未配置 AI"), header);
    m_badge->setObjectName(QStringLiteral("AiChatBadge"));
    headerLayout->addWidget(m_badge);
    auto *settingsButton = new IconButton(header);
    settingsButton->setObjectName(QStringLiteral("AiSettingsButton"));
    settingsButton->setIconName(QStringLiteral("settings"), 16);
    settingsButton->setToolTip(QStringLiteral("AI 服务设置"));
    settingsButton->setFixedSize(28, 28);
    connect(settingsButton, &IconButton::clicked, this, [this] { openSettingsDialog(); });
    headerLayout->addWidget(settingsButton);
    if (m_drawerMode) {
        auto *closeButton = new IconButton(header);
        closeButton->setObjectName(QStringLiteral("AiDrawerCloseButton"));
        closeButton->setIconName(QStringLiteral("close"), 14);
        closeButton->setToolTip(QStringLiteral("关闭 AI 对话框"));
        closeButton->setFixedSize(28, 28);
        connect(closeButton, &IconButton::clicked, this, &AiAssistantPanel::closeRequested);
        headerLayout->addWidget(closeButton);
    }
    chatLayout->addWidget(header);
    auto *headerLine = new QFrame(chatArea);
    headerLine->setFixedHeight(1);
    headerLine->setStyleSheet(m_drawerMode
                                  ? QStringLiteral("background: #E5E6EB; border: none;")
                                  : QStringLiteral("background: #EEF0F3; border: none;"));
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
    if (m_drawerMode && m_chatScroll->viewport())
        m_chatScroll->viewport()->setAutoFillBackground(false);
    m_messagesWidget = new QWidget(m_chatScroll);
    m_messagesWidget->setObjectName(QStringLiteral("AiMessagesContainer"));
    m_messagesLayout = new QVBoxLayout(m_messagesWidget);
    m_messagesLayout->setContentsMargins(m_drawerMode ? 14 : 32, 16, m_drawerMode ? 14 : 32, 16);
    m_messagesLayout->setSpacing(14);
    m_chatScroll->setWidget(m_messagesWidget);
    chatBodyLayout->addWidget(m_chatScroll, 1);

    // 输入区
    auto *inputArea = new QWidget(m_chatBody);
    inputArea->setObjectName(QStringLiteral("AiInputArea"));
    auto *inputAreaLayout = new QVBoxLayout(inputArea);
    inputAreaLayout->setContentsMargins(m_drawerMode ? 10 : 32, 8, m_drawerMode ? 10 : 32, m_drawerMode ? 12 : 16);
    inputAreaLayout->setSpacing(4);
    m_inputAreaLayout = inputAreaLayout;

    auto *inputCard = new QWidget(inputArea);
    inputCard->setObjectName(QStringLiteral("AiInputCard"));
    auto *inputCardLayout = new QVBoxLayout(inputCard);
    inputCardLayout->setContentsMargins(12, 8, 10, 8);
    inputCardLayout->setSpacing(4);

    auto *inputEdit = new AiInputEdit(inputCard);
    inputEdit->setObjectName(QStringLiteral("AiInputEdit"));
    inputEdit->setPlaceholderText(m_drawerMode
                                      ? QStringLiteral("对当前画布说：画一个圆、把连线改成虚线曲线…")
                                      : QStringLiteral("给 FGS AI 助手发送消息…（Enter 发送，Shift+Enter 换行）"));
    inputEdit->setFrameShape(QFrame::NoFrame);
    inputEdit->setFixedHeight(m_drawerMode ? 56 : 94);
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
                     QStringLiteral("当前版本暂不支持文件上传，请直接用文字描述你想要的流程。"));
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
                     QStringLiteral("语音输入功能暂未开放，请直接输入文字描述。"));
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

    m_inputHint = new QLabel(inputArea);
    m_inputHint->setObjectName(QStringLiteral("AiInputHint"));
    m_inputHint->setWordWrap(true);
    inputAreaLayout->addWidget(m_inputHint);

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

    m_service = new OpenAiCompatibleService(this);
    m_service->setConfig(ai::loadConfig());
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
    if (m_drawerMode) {
        m_chatTitle->setToolTip(conv ? conv->title : QStringLiteral("AI 助手"));
        return;
    }
    if (conv) {
        m_chatTitle->setText(conv->title);
        m_chatTitle->setToolTip(conv->title);
        m_chatSubtitle->setText(QStringLiteral("· %1 条消息").arg(conv->messages.size()));
    } else {
        m_chatTitle->setText(QStringLiteral("新对话"));
        m_chatTitle->setToolTip(QStringLiteral("新对话"));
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

    auto *title = new QLabel(m_drawerMode ? QStringLiteral("当前画布 AI 助手")
                                          : QStringLiteral("你好，我是 FGS AI 助手"),
                             box);
    title->setObjectName(QStringLiteral("AiWelcomeTitle"));
    title->setAlignment(Qt::AlignCenter);
    layout->addWidget(title);

    auto *hint = new QLabel(
        m_drawerMode
            ? QStringLiteral("直接告诉我你想在画布上画什么或改什么，我会实时绘制到当前画布。\n例如：画一个圆、把连线改成虚线曲线、把矩形改成红色。")
            : QStringLiteral("描述你想要的流程，我会生成可编辑的流程图，点击卡片上的按钮即可插入画布。\n也可以让我帮你梳理步骤、优化布局或解释流程。"),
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
    const Suggestion canvasSuggestions[] = {
        {"画一个圆", "在画布上画一个圆"},
        {"画矩形和菱形并连线", "在画布上画一个圆角矩形和一个菱形，并用一条虚线箭头把它们连起来"},
        {"把连线改成曲线", "把画布上所有连接线改成曲线、2px 线宽"},
    };
    const Suggestion flowchartSuggestions[] = {
        {"生成审批流程图", "请帮我生成一个请假审批流程图，包含提交、审批、通过归档和驳回修改分支"},
        {"生成登录流程图", "请生成一个用户登录流程图，包括账号密码校验、登录成功和失败重试分支"},
        {"生成订单流程图", "请生成一个电商订单处理流程图，包含下单、支付、发货、收货和取消分支"},
    };
    const Suggestion *suggestions = m_drawerMode ? canvasSuggestions : flowchartSuggestions;
    const int suggestionCount = m_drawerMode
                                    ? int(sizeof(canvasSuggestions) / sizeof(canvasSuggestions[0]))
                                    : int(sizeof(flowchartSuggestions) / sizeof(flowchartSuggestions[0]));
    for (int si = 0; si < suggestionCount; ++si) {
        const Suggestion &suggestion = suggestions[si];
        auto *button = new QPushButton(QString::fromUtf8(suggestion.text), box);
        button->setObjectName(QStringLiteral("AiSuggestion"));
        button->setCursor(Qt::PointingHandCursor);
        button->setMinimumWidth(m_drawerMode ? 210 : 280);
        button->setMaximumWidth(m_drawerMode ? 260 : 360);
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
    bubble->setMaximumWidth(m_drawerMode ? 210 : 560);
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

    flowchart::Spec spec;
    aiactions::Plan canvasPlan;
    const bool hasPlan = m_drawerMode && aiactions::parsePlan(markdown, &canvasPlan);
    const bool hasFlowchart = flowchart::parseSpec(markdown, &spec);
    QString displayMarkdown = markdown;
    if (hasPlan)
        displayMarkdown = aiactions::stripPlanBlock(markdown);
    else if (hasFlowchart)
        displayMarkdown = flowchart::stripSpecBlock(markdown);
    if ((hasPlan || hasFlowchart) && displayMarkdown.trimmed().isEmpty()) {
        displayMarkdown = m_drawerMode
                              ? QStringLiteral("已在当前画布中完成绘制，可继续告诉我要调整什么。")
                              : QStringLiteral("已为你生成可编辑的流程图，可点击下方按钮插入画布。");
    }

    auto *textLabel = new QLabel(bubble);
    textLabel->setObjectName(QStringLiteral("AiMessageText"));
    textLabel->setWordWrap(true);
    textLabel->setTextFormat(Qt::RichText);
    textLabel->setOpenExternalLinks(true);
    textLabel->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::LinksAccessibleByMouse);
    textLabel->setMaximumWidth(m_drawerMode ? 220 : 760);
    textLabel->setProperty("markdown", displayMarkdown);
    textLabel->setText(ai::markdown::toHtml(displayMarkdown));
    bubbleLayout->addWidget(textLabel);

    if (hasFlowchart && !m_drawerMode) {
        auto *card = new QWidget(bubble);
        card->setObjectName(QStringLiteral("AiFlowchartCard"));
        auto *cardLayout = new QHBoxLayout(card);
        cardLayout->setContentsMargins(10, 8, 10, 8);
        cardLayout->setSpacing(8);
        auto *icon = new QLabel(card);
        icon->setPixmap(svgicons::pixmap(QStringLiteral("template"), 20,
                                         svgicons::activeColor()));
        icon->setFixedSize(20, 20);
        cardLayout->addWidget(icon, 0, Qt::AlignVCenter);
        auto *textBox = new QVBoxLayout();
        textBox->setContentsMargins(0, 0, 0, 0);
        textBox->setSpacing(1);
        auto *titleLabel = new QLabel(
            spec.title.trimmed().isEmpty() ? QStringLiteral("AI 生成流程图") : spec.title.trimmed(),
            card);
        titleLabel->setObjectName(QStringLiteral("AiFlowchartTitle"));
        textBox->addWidget(titleLabel);
        auto *metaLabel = new QLabel(
            QStringLiteral("%1 个节点 · %2 条连线 · 可插入画布编辑")
                .arg(spec.nodes.size())
                .arg(spec.edges.size()),
            card);
        metaLabel->setObjectName(QStringLiteral("AiFlowchartMeta"));
        textBox->addWidget(metaLabel);
        cardLayout->addLayout(textBox, 1);
        auto *insertButton = new QPushButton(QStringLiteral("插入到画布"), card);
        insertButton->setObjectName(QStringLiteral("AiFlowchartInsertButton"));
        insertButton->setCursor(Qt::PointingHandCursor);
        connect(insertButton, &QPushButton::clicked, this,
                [this, markdown] { emit flowchartInsertRequested(markdown); });
        cardLayout->addWidget(insertButton, 0, Qt::AlignVCenter);
        bubbleLayout->addWidget(card);
    }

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
    if (!m_service->isConfigured() && !openSettingsDialog())
        return;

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
    saveHistory();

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
    m_service->setCanvasMode(m_drawerMode);
    if (m_drawerMode) {
        m_service->setCanvasContext(m_canvasContextProvider ? m_canvasContextProvider() : QString());
    } else {
        m_service->setCanvasContext(QString());
    }
    m_service->sendMessage(text, history);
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
    saveHistory();
    if (m_drawerMode) {
        aiactions::Plan plan;
        flowchart::Spec fallbackSpec;
        const bool hasPlan = aiactions::parsePlan(fullText, &plan);
        const bool hasFlow = !hasPlan && flowchart::parseSpec(fullText, &fallbackSpec);
        if (hasPlan || hasFlow) {
            rebuildMessagesView();
            emit aiDrawingRequested(fullText);
        } else if (m_streamLabel) {
            m_streamLabel->setProperty("markdown", fullText);
            m_streamLabel->setText(ai::markdown::toHtml(fullText));
        }
    } else {
        flowchart::Spec generated;
        if (flowchart::parseSpec(fullText, &generated)) {
            rebuildMessagesView();
        } else if (m_streamLabel) {
            m_streamLabel->setProperty("markdown", fullText);
            m_streamLabel->setText(ai::markdown::toHtml(fullText));
        }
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
    saveHistory();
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
    const int height = qBound(m_drawerMode ? 52 : 86, int(preferred) + 14, 190);
    if (m_input->height() != height)
        m_input->setFixedHeight(height);
    if (m_sendButton && !m_streaming)
        m_sendButton->setEnabled(!m_input->toPlainText().trimmed().isEmpty());
    if (isEmptyChat())
        updateBottomSpacer(false);
}

void AiAssistantPanel::reloadHistory()
{
    if (m_streaming)
        return;
    // 首页与右侧抽屉可能先后打开，重新加载磁盘配置，避免一边修改设置另一边仍用旧配置
    if (m_service) {
        m_service->setConfig(ai::loadConfig());
        updateAiStatus();
    }
    if (m_drawerMode)
        return; // 画布抽屉仅作用于当前画布，不读写全局历史
    m_store.load();
    m_store.sortByUpdatedDesc();
    if (!m_activeId.isEmpty() && !m_store.find(m_activeId))
        m_activeId.clear();
    if (m_activeId.isEmpty() && !m_store.conversations().isEmpty())
        m_activeId = m_store.conversations().first().id;
    updateChatHeader();
    rebuildMessagesView();
    refreshHistoryList();
    updateBottomSpacer(false);
}

void AiAssistantPanel::focusInput()
{
    if (m_input)
        m_input->setFocus();
}

void AiAssistantPanel::setCanvasContextProvider(std::function<QString()> provider)
{
    m_canvasContextProvider = std::move(provider);
}

void AiAssistantPanel::resetCanvasSession()
{
    if (!m_drawerMode)
        return;
    if (m_streaming)
        stopStreaming();
    m_activeId.clear();
    m_store.clear();
    updateChatHeader();
    rebuildMessagesView();
    refreshHistoryList();
    if (m_historyList)
        m_historyList->clearSelection();
    updateBottomSpacer(false);
}

void AiAssistantPanel::saveHistory()
{
    if (!m_drawerMode)
        m_store.save();
}

void AiAssistantPanel::updateContentMargins()
{
    // 首页 AI 助手：聊天内容与输入框限制在居中 760px 的对话列内，两侧与区域边缘保留足够留白；
    // 右侧抽屉模式保持窄边距以充分利用 320px 宽度。
    if (m_drawerMode) {
        if (m_messagesLayout)
            m_messagesLayout->setContentsMargins(14, 16, 14, 16);
        if (m_inputAreaLayout)
            m_inputAreaLayout->setContentsMargins(10, 8, 10, 12);
        return;
    }
    const int listWidth = (m_chatScroll && m_chatScroll->viewport())
                              ? m_chatScroll->viewport()->width()
                              : (m_chatBody ? m_chatBody->width() : width());
    const int bodyWidth = m_inputArea ? m_inputArea->width() : width();
    // 左右留白为原最小 32px 的 5 倍（160px）；足够宽时保持 760px 对话列居中
    const int listSide = qMax(160, (listWidth - 760) / 2);
    const int inputSide = qMax(160, (bodyWidth - 760) / 2);
    if (m_messagesLayout)
        m_messagesLayout->setContentsMargins(listSide, 16, listSide, 16);
    if (m_inputAreaLayout)
        m_inputAreaLayout->setContentsMargins(inputSide, 8, inputSide, 16);
}

void AiAssistantPanel::updateAiStatus()
{
    const bool ready = m_service && m_service->isConfigured();
    if (m_badge) {
        m_badge->setText(ready ? QStringLiteral("已连接") : QStringLiteral("未配置 AI"));
        if (ready) {
            const ai::AiConfig config = m_service->config();
            m_badge->setToolTip(QStringLiteral("%1 · %2").arg(config.model, config.baseUrl));
        } else {
            m_badge->setToolTip(QStringLiteral("点击右侧设置按钮填写 AI 服务信息"));
        }
        m_badge->setProperty("configured", ready);
        m_badge->style()->unpolish(m_badge);
        m_badge->style()->polish(m_badge);
    }
    if (m_inputHint) {
        if (ready) {
            m_inputHint->setText(
                QStringLiteral("已连接 %1 · 输入需求即可生成可编辑流程图，结果可一键插入画布")
                    .arg(m_service->config().model));
        } else {
            m_inputHint->setText(
                QStringLiteral("未配置 AI 服务 · 点击右上角设置按钮填写接口地址 / API Key / 模型"));
        }
    }
}

void AiAssistantPanel::sendPrompt(const QString &text)
{
    const QString prompt = text.trimmed();
    if (prompt.isEmpty() || m_streaming || !m_input)
        return;
    if (!m_service || !m_service->isConfigured()) {
        if (!openSettingsDialog())
            return;
    }
    m_input->setPlainText(prompt);
    m_input->moveCursor(QTextCursor::End);
    sendMessage();
}

bool AiAssistantPanel::openSettingsDialog()
{
    if (!m_service)
        return false;
    struct Preset
    {
        const char *name;
        const char *baseUrl;
        const char *model;
    };
    const Preset presets[] = {
        {"DeepSeek", "https://api.deepseek.com/v1", "deepseek-chat"},
        {"讯飞星火", "https://spark-api-open.xf-yun.com/v1", "generalv3.5"},
        {"通义千问", "https://dashscope.aliyuncs.com/compatible-mode/v1", "qwen-plus"},
        {"OpenAI", "https://api.openai.com/v1", "gpt-4o-mini"},
        {"Ollama 本地", "http://127.0.0.1:11434/v1", "qwen2.5:7b"},
        {"自定义", "", ""},
    };
    const int presetCount = int(sizeof(presets) / sizeof(presets[0]));
    const int customIndex = presetCount - 1;

    const ai::AiConfig current = m_service->config();
    Dialog dialog(this);
    dialog.setTitle(QStringLiteral("AI 服务设置"));
    dialog.setMessage(QStringLiteral(
        "支持 OpenAI 兼容接口（DeepSeek / 讯飞星火 / 通义千问 / OpenAI / Ollama 等）。"
        "API Key 仅保存在本机设置中；本地 Ollama 可留空。"));

    auto *form = new QWidget(&dialog);
    form->setMinimumWidth(420);
    auto *formLayout = new QFormLayout(form);
    formLayout->setContentsMargins(0, 0, 0, 0);
    formLayout->setHorizontalSpacing(12);
    formLayout->setVerticalSpacing(10);
    formLayout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    formLayout->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    auto makeLabel = [form](const QString &text) {
        auto *label = new QLabel(text, form);
        label->setObjectName(QStringLiteral("DialogFieldLabel"));
        return label;
    };

    auto *presetCombo = new QComboBox(form);
    presetCombo->setObjectName(QStringLiteral("AiProviderPreset"));
    presetCombo->setMinimumWidth(300);
    for (const Preset &preset : presets)
        presetCombo->addItem(QString::fromUtf8(preset.name));

    auto *baseEdit = new QLineEdit(current.baseUrl, form);
    baseEdit->setObjectName(QStringLiteral("AiBaseUrlEdit"));
    baseEdit->setPlaceholderText(QStringLiteral("https://api.deepseek.com/v1"));
    baseEdit->setMinimumWidth(300);
    auto *keyEdit = new QLineEdit(current.apiKey, form);
    keyEdit->setObjectName(QStringLiteral("AiApiKeyEdit"));
    keyEdit->setEchoMode(QLineEdit::Password);
    keyEdit->setPlaceholderText(QStringLiteral("sk-...（本地 Ollama 服务可留空）"));
    auto *modelEdit = new QLineEdit(current.model, form);
    modelEdit->setObjectName(QStringLiteral("AiModelEdit"));
    modelEdit->setPlaceholderText(QStringLiteral("deepseek-chat"));
    keyEdit->setMinimumWidth(300);
    modelEdit->setMinimumWidth(300);
    auto *showKey = new QCheckBox(QStringLiteral("显示 API Key"), form);
    showKey->setCursor(Qt::PointingHandCursor);
    connect(showKey, &QCheckBox::toggled, this, [keyEdit](bool on) {
        keyEdit->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
    });

    formLayout->addRow(makeLabel(QStringLiteral("服务预设")), presetCombo);
    formLayout->addRow(makeLabel(QStringLiteral("接口地址")), baseEdit);
    formLayout->addRow(makeLabel(QStringLiteral("API Key")), keyEdit);
    formLayout->addRow(QStringLiteral(""), showKey);
    formLayout->addRow(makeLabel(QStringLiteral("模型")), modelEdit);

    auto *errorLabel = new QLabel(form);
    errorLabel->setStyleSheet(QStringLiteral("color: #F53F3F; font-size: 12px;"));
    errorLabel->setWordWrap(true);
    errorLabel->hide();

    int initialPreset = customIndex;
    for (int i = 0; i < customIndex; ++i) {
        if (current.baseUrl == QLatin1String(presets[i].baseUrl)
            && current.model == QLatin1String(presets[i].model)) {
            initialPreset = i;
            break;
        }
    }
    {
        const QSignalBlocker blocker(presetCombo);
        presetCombo->setCurrentIndex(initialPreset);
    }
    connect(presetCombo, &QComboBox::currentIndexChanged, this, [&](int index) {
        if (index < 0 || index >= customIndex)
            return;
        baseEdit->setText(QString::fromLatin1(presets[index].baseUrl));
        modelEdit->setText(QString::fromLatin1(presets[index].model));
        errorLabel->clear();
        errorLabel->hide();
    });

    dialog.contentLayout()->addWidget(form);
    dialog.contentLayout()->addWidget(errorLabel);
    dialog.resize(500, dialog.sizeHint().height());

    dialog.addButton(QStringLiteral("取消"), Dialog::ButtonRole::Secondary);
    QPushButton *saveButton = dialog.addButton(QStringLiteral("保存"),
                                               Dialog::ButtonRole::Primary, false);
    connect(saveButton, &QPushButton::clicked, &dialog, [&] {
        ai::AiConfig next;
        next.baseUrl = baseEdit->text().trimmed();
        next.apiKey = keyEdit->text().trimmed();
        next.model = modelEdit->text().trimmed();
        const QString issue = ai::configError(next);
        if (!issue.isEmpty()) {
            errorLabel->setText(issue);
            errorLabel->show();
            return;
        }
        ai::saveConfig(next);
        m_service->setConfig(next);
        updateAiStatus();
        dialog.accept();
    });

    const bool accepted = dialog.exec() == QDialog::Accepted;
    return accepted && m_service->isConfigured();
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
