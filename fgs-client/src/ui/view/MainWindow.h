#pragma once

#include "ui/component/window/FramelessWindow.h"
#include "core/Shapes.h"
#include "service/auth/AuthTypes.h"

#include <QVector>
#include <QByteArray>

#include <memory>

class AiAssistantPage;
class Canvas;
class DropdownButton;
class IconButton;
class NavTabBar;
class QComboBox;
class QDockWidget;
class QLabel;
class QSlider;
class QStackedWidget;
class QScrollArea;
class QToolButton;
class QSystemTrayIcon;
class QAction;
class QPropertyAnimation;
class QVariantAnimation;
class QTabBar;
class QVBoxLayout;
class QHBoxLayout;
class QGridLayout;
class SearchBox;
class ShapePalette;
class PropertyPanel;
class DocumentTabBar;
class HomePage;
class LoginPage;
class LoginController;
class AiController;
class SettingsController;
class DocumentController;
class MacWindowObserver;

class MainWindow : public FramelessWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr, bool startWithHome = true,
                        LoginController *loginController = nullptr,
                        AiController *homeAiController = nullptr,
                        AiController *drawerAiController = nullptr,
                        SettingsController *settingsController = nullptr,
                        DocumentController *documentController = nullptr);
    ~MainWindow() override;

    // 开发辅助：切换到指定顶部标签（0 开始 / 1 排列 / 2 页面）
    void selectRibbonTab(int index);
    // 开发辅助：放入示例图元，用于视觉回归
    void loadDemoContent();
    // 开发辅助/外部控制：展开或收起属性抽屉
    void setPropertyPanelOpen(bool open, bool animate = true);
    void setAiDrawerOpen(bool open, bool animate = true);
    void setSidebarWidth(int width, bool persist = false);
    int sidebarWidth() const { return m_sidebarWidth; }
    bool isSidebarCollapsed() const { return m_sidebarCollapsed; }
    // 外部打开文件（命令行参数 / macOS 文件打开事件）
    bool openFile(const QString &path);
    // 新建空白文档标签并激活（命令行开发参数等场景使用）
    void newBlankDocument();
    // 显示登录页（覆盖整个应用区域）；当前版本不接入真实鉴权
    void showLoginPage();
    // 顶部左侧文件入口弹出菜单（开发截图/自动化验证使用）
    void showFilePopup();
    bool isLoginVisible() const { return m_loginVisible; }
    Canvas *canvas() const { return m_canvas; }

public slots:
    void finishLogin(const LoginData &data);

protected:
    void showEvent(QShowEvent *event) override;
    void changeEvent(QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    struct ShapeGroup
    {
        QWidget *header = nullptr;
        ShapePalette *palette = nullptr;
        bool collapsible = true;
        bool userCollapsed = false;
        bool enabled = true;
    };

    struct TabEntry
    {
        enum class Type { Home, Document };
        Type type = Type::Document;
        Canvas *canvas = nullptr;
        QWidget *page = nullptr;
    };

    void setupCollapsibleGroup(ShapeGroup &group, const QString &title);
    void recordRecentShape(shapes::Kind kind);
    void refreshRecentShapes();

    QWidget *buildTopArea();
    QWidget *buildRibbonHolder(QWidget *parent);
    QWidget *buildRibbonStart();
    QWidget *buildRibbonArrange();
    QWidget *buildRibbonPage();
    QWidget *buildRibbonExport();
    QWidget *buildRibbonAi();
    QWidget *buildSidebar();
    QWidget *buildCanvasArea();
    QWidget *buildRail(QWidget *parent);
    void positionFloatingTools();
    void positionSidebarSplitter();
    void applySidebarWidthImmediate(int width);
    void animateSidebarToWidth(int targetWidth, bool collapsed);
    void updateRibbonArrows();
    void scrollRibbonBy(int direction);
    void setPropertyDrawerOpen(bool open, bool animate = true);
    void positionDrawerCard();
    void buildStatusBar();
    void buildPropertyDock();
    void buildAiDock();
    void positionAiDrawerCard();
    void ensureRightDrawerAnimation();
    void applyRightDrawerWidths(int propW, int aiW, bool finished);
    void transitionRightDrawers(bool propertyOpen, bool aiOpen, bool animate);
    void applyStyle();

    void addShapeGroup(QVBoxLayout *layout, const QString &title,
                       const QVector<shapes::Kind> &kinds);
    void filterShapes(const QString &text);

    IconButton *iconButton(const QString &iconName, const QString &tooltip,
                           bool withText = false, const QString &text = QString());
    IconButton *labelButton(const QString &text, const QString &tooltip,
                            bool checkable = false);
    QWidget *makeSeparator();

    void choosePageBackground();
    void applyPagePreset(const QSizeF &size);
    void syncZoomUi(double zoom);
    void syncTextUi();
    void updateWindowTitle();
    void refreshPageTabs();
    void syncCurrentPageTab(int index);
    void renamePageAt(int index);

    void setupDocumentTabs();
    Canvas *createDocumentTab(bool activate);
    void attachCanvas(Canvas *canvas);
    void activateTab(int index);
    int indexOfCanvas(Canvas *canvas) const;
    void updateTabLabel(Canvas *canvas);
    void syncActiveTabUi();
    void showHomeTab();
    void closeTabAt(int index);
    void closeOtherTabs(int index);
    void closeTabsToRight(int index);
    void closeSavedTabs();
    void showTabContextMenu(int index, const QPoint &globalPos);
    bool maybeSaveCanvas(Canvas *canvas);
    bool openFileInNewTab(const QString &path);
    void applyNewBlankPreset(const QString &preset);
    bool loadTemplateFileInNewTab(const QString &path);

    void newDocument();
    void openDocument();
    bool loadFileInternal(const QString &path);
    bool saveDocument();
    bool saveDocumentAs();
    bool maybeSave();
    void exportPng();
    void exportPdf();
    void exportSvg();
    void exportGif();
    void copyAsImage();
    QString suggestedExportPath(const QString &extension) const;
    void setGridVisible(bool on);
    void showTodo(const QString &message);
    void togglePropertyDock();
    void updatePropertyControlStates(int selectionCount);
    void setRibbonVisible(bool visible, bool persist = true);
    void addRecentFile(const QString &path);
    void showRecentMenu();
    void promptCustomPageSize();
    void swapPageOrientation();
    void showTemplateMenu();
    void applyBuiltinTemplate(int index);
    void promptAiGenerateFlowchart();
    void insertAiFlowchart(const QString &sourceText);
    void applyAiDrawingToCurrentCanvas(const QString &sourceText);
    void doAutosave();
    void checkAutosaveRecovery();
    void clearAutosave();
#ifdef Q_OS_WIN
    void setupSystemTray();
    void showWindowFromTray();
    void hideToTray();
    void quitFromTray();
#endif

    QWidget *m_ribbonHolder = nullptr;
    IconButton *m_fileMenuButton = nullptr;
    QWidget *m_filePopup = nullptr;
#ifdef Q_OS_MACOS
    std::unique_ptr<MacWindowObserver> m_macWindowObserver;
#endif
    PropertyPanel *m_propertyPanel = nullptr;
    QVector<QWidget *> m_propertyControls;
    QTimer *m_autosaveTimer = nullptr;
    QString m_autosavePath;
#ifdef Q_OS_WIN
    QSystemTrayIcon *m_trayIcon = nullptr;
    QAction *m_closeToTrayAction = nullptr;
    bool m_quitRequested = false;
    bool m_trayHintShown = false;
#endif

    Canvas *m_canvas = nullptr;
    QStackedWidget *m_centralStack = nullptr;
    QWidget *m_appRoot = nullptr;
    LoginPage *m_loginPage = nullptr;
    LoginController *m_loginController = nullptr;
    AiController *m_homeAiController = nullptr;
    AiController *m_aiDrawerController = nullptr;
    SettingsController *m_settingsController = nullptr;
    DocumentController *m_documentController = nullptr;
    bool m_loginVisible = false;
    QString m_loginUser;
    QByteArray m_preLoginGeometry;

    QStackedWidget *m_canvasStack = nullptr;
    DocumentTabBar *m_docTabs = nullptr;
    HomePage *m_homePage = nullptr;
    QVector<TabEntry> m_tabEntries;
    int m_activeTab = -1;
    QWidget *m_topArea = nullptr;
    QWidget *m_sidebar = nullptr;
    QWidget *m_sidebarContent = nullptr;
    QWidget *m_sidebarInner = nullptr;
    QWidget *m_sidebarRailSep = nullptr;
    QWidget *m_sidebarSplitter = nullptr;
    QVariantAnimation *m_sidebarAnim = nullptr;
    bool m_sidebarAnimTargetCollapsed = false;
    int m_sidebarWidth = 300;
    int m_sidebarExpandedWidth = 300;
    bool m_sidebarCollapsed = false;
    QWidget *m_statusPageTabs = nullptr;
    QWidget *m_statusZoomBox = nullptr;
    NavTabBar *m_ribbonTabs = nullptr;
    QScrollArea *m_ribbonScroll = nullptr;
    QToolButton *m_ribbonLeftArrow = nullptr;
    QToolButton *m_ribbonRightArrow = nullptr;
    QPropertyAnimation *m_ribbonScrollAnim = nullptr;
    QVector<QWidget *> m_ribbonPages;
    QStackedWidget *m_ribbonStack = nullptr;
    NavTabBar *m_sideTabs = nullptr;
    SearchBox *m_search = nullptr;
    QStackedWidget *m_sidebarStack = nullptr;
    QTabBar *m_pageTabs = nullptr;

    QDockWidget *m_propertyDock = nullptr;
    QWidget *m_propertyPanelCard = nullptr;
    QWidget *m_propertyDrawer = nullptr;
    int m_drawerWidth = 0;
    bool m_propertyDrawerOpen = false;
    QWidget *m_aiDrawerCard = nullptr;
    QWidget *m_aiDrawer = nullptr;
    int m_aiDrawerWidth = 0;
    bool m_aiDrawerOpen = false;
    QVariantAnimation *m_rightDrawerAnim = nullptr;
    int m_drawerStartPropW = 0;
    int m_drawerTargetPropW = 0;
    int m_drawerStartAiW = 0;
    int m_drawerTargetAiW = 0;
    AiAssistantPage *m_aiDrawerPanel = nullptr;
    Canvas *m_aiDrawerCanvas = nullptr;
    QGridLayout *m_contentGrid = nullptr;
    QWidget *m_canvasColumn = nullptr;
    QWidget *m_floatingTools = nullptr;
    IconButton *m_propertyButton = nullptr;
    IconButton *m_railGridButton = nullptr;
    IconButton *m_railAnimButton = nullptr;
    IconButton *m_ribbonGridButton = nullptr;
    DropdownButton *m_pageSizeCombo = nullptr;
    DropdownButton *m_zoomCombo = nullptr;
    DropdownButton *m_fontCombo = nullptr;
    DropdownButton *m_sizeCombo = nullptr;
    DropdownButton *m_alignDropdown = nullptr;
    DropdownButton *m_connectorRouteDropdown = nullptr;
    IconButton *m_boldButton = nullptr;
    IconButton *m_italicButton = nullptr;
    IconButton *m_underlineButton = nullptr;
    DropdownButton *m_textColorDropdown = nullptr;
    IconButton *m_undoButton = nullptr;
    IconButton *m_redoButton = nullptr;

    QLabel *m_statChars = nullptr;
    QLabel *m_hintLabel = nullptr;
    class QTimer *m_hintTimer = nullptr;
    QLabel *m_statShapes = nullptr;
    QLabel *m_zoomLabel = nullptr;
    QSlider *m_zoomSlider = nullptr;

    QVector<ShapeGroup> m_shapeGroups;
    ShapePalette *m_recentPalette = nullptr;
    QWidget *m_recentHeader = nullptr;
    int m_moreGroupIndex = -1;
    bool m_firstShow = true;
};
