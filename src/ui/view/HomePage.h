#pragma once

#include <QWidget>

class AiAssistantPanel;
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
    explicit HomePage(QWidget *parent = nullptr);

    void refresh();

signals:
    void newBlankRequested(const QString &preset);
    void openRequested();
    void recentRequested(const QString &path);
    void templateRequested(int index);
    void customTemplateRequested(const QString &path);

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
    AiAssistantPanel *m_aiPanel = nullptr;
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
