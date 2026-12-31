#pragma once

#include <QWidget>

class AiAssistantPage;
class AiController;
class SettingsController;
class IconButton;
class QLabel;
class QLineEdit;
class QScrollArea;
class QVBoxLayout;

// 启动首页（UX-27）：左侧导航栏 + 右侧搜索与内容区
class HomePage : public QWidget
{
    Q_OBJECT

public:
    explicit HomePage(QWidget *parent = nullptr, AiController *aiController = nullptr,
                      SettingsController *settingsController = nullptr);

    void refresh();
    // 供顶部 AI 页签 / 外部入口直接切到 AI 助手并发送需求
    void showAiAssistant();
    void sendAiPrompt(const QString &prompt);

signals:
    void newBlankRequested(const QString &preset);
    void openRequested();
    void recentRequested(const QString &path);
    void templateRequested(int index);
    void customTemplateRequested(const QString &path);
    void aiFlowchartInsertRequested(const QString &sourceText);

protected:
    void showEvent(QShowEvent *event) override;

private:
    enum class Section { AiAssistant, Recent, Templates, MyTemplates, Import, Favorites, Cloud, Collaboration, Trash };

    void setSection(Section section);
    void updateNavStates();
    void rebuildContent();
    void buildRecentSection();
    void buildTemplatesSection();
    void buildMyTemplatesSection();
    void addEmptyState(const QString &title, const QString &hint);

    QVBoxLayout *m_mainLayout = nullptr;
    QVBoxLayout *m_contentLayout = nullptr;
    QLineEdit *m_search = nullptr;
    QLabel *m_title = nullptr;
    QLabel *m_count = nullptr;
    QWidget *m_searchBar = nullptr;
    QWidget *m_titleBar = nullptr;
    QScrollArea *m_contentScroll = nullptr;
    AiAssistantPage *m_aiPanel = nullptr;
    SettingsController *m_settingsController = nullptr;
    IconButton *m_navAiAssistant = nullptr;
    IconButton *m_navRecent = nullptr;
    IconButton *m_navTemplates = nullptr;
    IconButton *m_navMy = nullptr;
    IconButton *m_navImport = nullptr;
    IconButton *m_navFavorites = nullptr;
    IconButton *m_navCloud = nullptr;
    IconButton *m_navCollab = nullptr;
    IconButton *m_navTrash = nullptr;
    Section m_section = Section::Recent;
};
