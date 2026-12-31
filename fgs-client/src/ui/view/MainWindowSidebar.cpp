#include "MainWindowCommon.h"

void MainWindow::applySidebarWidthImmediate(int width)
{
    const int w = std::max(kSidebarRailWidth, width);
    m_sidebarWidth = w;
    const bool collapsed = (w <= kSidebarRailWidth);
    m_sidebarCollapsed = collapsed;
    if (m_sidebarContent)
        m_sidebarContent->setVisible(!collapsed);
    if (m_sidebarRailSep)
        m_sidebarRailSep->setVisible(!collapsed);
    if (m_sidebar)
        m_sidebar->setFixedWidth(w);
    positionSidebarSplitter();
}

void MainWindow::animateSidebarToWidth(int targetWidth, bool collapsed)
{
    if (!m_sidebarAnim) {
        m_sidebarAnim = new QVariantAnimation(this);
        m_sidebarAnim->setDuration(160);
        m_sidebarAnim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_sidebarAnim, &QVariantAnimation::valueChanged, this,
                [this](const QVariant &value) { applySidebarWidthImmediate(value.toInt()); });
        connect(m_sidebarAnim, &QVariantAnimation::finished, this, [this] {
            applySidebarWidthImmediate(m_sidebarAnimTargetCollapsed ? kSidebarRailWidth
                                                                    : m_sidebarAnim->endValue().toInt());
        });
    }
    m_sidebarAnim->stop();
    m_sidebarAnimTargetCollapsed = collapsed;
    m_sidebarAnim->setStartValue(m_sidebarWidth);
    m_sidebarAnim->setEndValue(targetWidth);
    m_sidebarAnim->start();
}

void MainWindow::setSidebarWidth(int width, bool persist)
{
    if (m_sidebarAnim)
        m_sidebarAnim->stop();

    int maxAllowed = kSidebarMaxWidth;
    if (this->width() > 0) {
        const int drawerUsed = m_drawerWidth + m_aiDrawerWidth;
        const int dynamicMax = this->width() - drawerUsed - 320;
        if (dynamicMax >= kSidebarMinWidth)
            maxAllowed = std::min(kSidebarMaxWidth, dynamicMax);
    }

    const int clamped = std::clamp(width, kSidebarRailWidth, maxAllowed);

    if (!persist) {
        // 拖动过程中全程线性跟随（44px～maxAllowed），彻底消除 176px～120px 死区停滞感；
        // 程序直接传入 <= 44px（如初始化/自测）同样即时进入折叠态。
        if (clamped >= kSidebarMinWidth)
            m_sidebarExpandedWidth = clamped;
        applySidebarWidthImmediate(clamped);
        return;
    }

    // 松手 / 持久化时：低于折叠阈值平滑吸附至 44px 图标列，介于 120px～176px 平滑回弹至最小展开宽 176px
    if (clamped < kSidebarCollapseThreshold) {
        m_settingsController->setSidebarCollapsed(true);
        m_settingsController->setSidebarWidth(m_sidebarExpandedWidth);
        if (isVisible() && m_sidebarWidth != kSidebarRailWidth)
            animateSidebarToWidth(kSidebarRailWidth, true);
        else
            applySidebarWidthImmediate(kSidebarRailWidth);
        return;
    }

    if (clamped < kSidebarMinWidth) {
        m_sidebarExpandedWidth = kSidebarMinWidth;
        m_settingsController->setSidebarCollapsed(false);
        m_settingsController->setSidebarWidth(kSidebarMinWidth);
        if (isVisible() && m_sidebarWidth != kSidebarMinWidth)
            animateSidebarToWidth(kSidebarMinWidth, false);
        else
            applySidebarWidthImmediate(kSidebarMinWidth);
        return;
    }

    m_sidebarExpandedWidth = clamped;
    applySidebarWidthImmediate(clamped);
    m_settingsController->setSidebarCollapsed(false);
    m_settingsController->setSidebarWidth(clamped);
}

QWidget *MainWindow::buildSidebar()
{
    auto *card = new Card(this);
    card->setFillColor(QColor(0xF7, 0xF8, 0xFA));
    card->setBorderVisible(true);
    card->setCornerRadii(10, 0, 0, 10);
    card->setFixedWidth(m_sidebarWidth);

    auto *outerLayout = new QHBoxLayout(card);
    outerLayout->setContentsMargins(0, 0, 0, 0);
    outerLayout->setSpacing(0);

    // ---------------- 左侧竖向图标栏 ----------------
    auto *rail = new QWidget(card);
    rail->setObjectName(QStringLiteral("SidebarRail"));
    rail->setFixedWidth(44);
    auto *railLayout = new QVBoxLayout(rail);
    railLayout->setContentsMargins(5, 10, 5, 10);
    railLayout->setSpacing(6);

    auto *railGroup = new QButtonGroup(card);
    railGroup->setExclusive(true);

    auto makeRailButton = [rail](const QString &icon, const QString &tip) {
        auto *button = new IconButton(rail);
        button->setIconName(icon, 18);
        button->setToolTip(tip);
        button->setCheckable(true);
        button->setFixedSize(34, 34);
        return button;
    };
    // 顶部：模板；中部：图形（默认选中）；底部：风格
    IconButton *templateRailButton = makeRailButton(QStringLiteral("template"), QStringLiteral("模板"));
    IconButton *shapesRailButton = makeRailButton(QStringLiteral("shapes"), QStringLiteral("图形"));
    IconButton *styleRailButton = makeRailButton(QStringLiteral("beautify"), QStringLiteral("风格"));
    templateRailButton->setObjectName(QStringLiteral("SidebarTemplateRailButton"));
    shapesRailButton->setObjectName(QStringLiteral("SidebarShapesRailButton"));
    styleRailButton->setObjectName(QStringLiteral("SidebarStyleRailButton"));
    railGroup->addButton(templateRailButton, 1);
    railGroup->addButton(shapesRailButton, 0);
    railGroup->addButton(styleRailButton, 2);
    shapesRailButton->setChecked(true);
    railLayout->addWidget(templateRailButton, 0, Qt::AlignHCenter);
    railLayout->addWidget(shapesRailButton, 0, Qt::AlignHCenter);
    railLayout->addWidget(styleRailButton, 0, Qt::AlignHCenter);
    railLayout->addStretch(1);
    outerLayout->addWidget(rail);

    auto *railSep = new QFrame(card);
    railSep->setFixedWidth(1);
    railSep->setStyleSheet(QStringLiteral("background: #E5E6EB; border: none;"));
    m_sidebarRailSep = railSep;
    outerLayout->addWidget(railSep);

    // ---------------- 右侧内容区（带最小内宽裁剪宿主，拖动收起无卡顿） ----------------
    auto *contentHost = new SidebarContentHost(kSidebarMinWidth - kSidebarRailWidth - 1, card);
    m_sidebarContent = contentHost;
    auto *content = new QWidget(contentHost);
    m_sidebarInner = content;
    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(0);
    contentHost->setInnerWidget(content);
    outerLayout->addWidget(contentHost, 1);

    m_sidebarStack = new QStackedWidget(content);
    contentLayout->addWidget(m_sidebarStack, 1);

    connect(railGroup, &QButtonGroup::idClicked, this, [this](int id) {
        if (m_sidebarStack)
            m_sidebarStack->setCurrentIndex(id);
        if (m_sidebarCollapsed)
            setSidebarWidth(m_sidebarExpandedWidth, true);
    });

    // ---------------- 图形库根页（顶部页签 + 子页） ----------------
    auto *libraryRoot = new QWidget(m_sidebarStack);
    auto *rootLayout = new QVBoxLayout(libraryRoot);
    rootLayout->setContentsMargins(6, 4, 0, 0);
    rootLayout->setSpacing(0);

    m_sideTabs = new NavTabBar(libraryRoot);
    m_sideTabs->setObjectName(QStringLiteral("SidebarTabs"));
    m_sideTabs->setAlignment(Qt::AlignLeft);
    m_sideTabs->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    m_sideTabs->addTab(QStringLiteral("图形库"));
    m_sideTabs->addTab(QStringLiteral("我的组件"));
    rootLayout->addWidget(m_sideTabs);

    auto *librarySubStack = new QStackedWidget(libraryRoot);
    rootLayout->addWidget(librarySubStack, 1);

    // --- 图形库子页 ---
    auto *libraryPage = new QWidget(librarySubStack);
    auto *libraryLayout = new QVBoxLayout(libraryPage);
    libraryLayout->setContentsMargins(10, 4, 10, 10);
    libraryLayout->setSpacing(8);

    // 筛选行：单色 ○ ⌄ + 搜索图标
    auto *filterRow = new QWidget(libraryPage);
    auto *filterLayout = new QHBoxLayout(filterRow);
    filterLayout->setContentsMargins(0, 0, 0, 0);
    filterLayout->setSpacing(4);

    auto *colorModeDropdown = new DropdownButton(filterRow);
    colorModeDropdown->setObjectName(QStringLiteral("ShapeColorModeDropdown"));
    colorModeDropdown->setToolTip(QStringLiteral("图形配色"));
    colorModeDropdown->setLabel(QStringLiteral("单色 ○"));
    auto *colorModeMenu = new ContextMenu(colorModeDropdown);
    colorModeMenu->addAction(QStringLiteral("单色 ○"));
    colorModeMenu->addAction(QStringLiteral("彩色 ●"));
    colorModeDropdown->setMenu(colorModeMenu, true);
    colorModeDropdown->setCurrentIndex(0);
    connect(colorModeDropdown, &DropdownButton::currentIndexChanged, this, [this](int index) {
        const bool colored = index == 1;
        if (m_recentPalette)
            m_recentPalette->setColored(colored);
        for (ShapeGroup &group : m_shapeGroups) {
            if (group.palette)
                group.palette->setColored(colored);
        }
    });
    filterLayout->addWidget(colorModeDropdown, 0, Qt::AlignVCenter);
    filterLayout->addStretch(1);

    IconButton *searchToggle = new IconButton(filterRow);
    searchToggle->setObjectName(QStringLiteral("ShapeSearchButton"));
    searchToggle->setIconName(QStringLiteral("search"), 16);
    searchToggle->setToolTip(QStringLiteral("搜索图形"));
    searchToggle->setCheckable(true);
    searchToggle->setFixedSize(28, 28);
    filterLayout->addWidget(searchToggle, 0, Qt::AlignVCenter);
    libraryLayout->addWidget(filterRow);

    // 可折叠搜索框（默认隐藏，点击放大镜展开）
    auto *searchRow = new QWidget(libraryPage);
    auto *searchRowLayout = new QHBoxLayout(searchRow);
    searchRowLayout->setContentsMargins(0, 0, 0, 0);
    searchRowLayout->setSpacing(0);
    m_search = new SearchBox(searchRow);
    m_search->setObjectName(QStringLiteral("SearchBox"));
    m_search->setPlaceholderText(QStringLiteral("搜索图形名称"));
    searchRowLayout->addWidget(m_search);
    searchRow->hide();
    libraryLayout->addWidget(searchRow);
    connect(searchToggle, &IconButton::toggled, this, [this, searchRow](bool on) {
        searchRow->setVisible(on);
        if (!m_search)
            return;
        if (on) {
            m_search->setFocus();
        } else {
            m_search->clear();
        }
    });
    connect(m_search, &QLineEdit::textChanged, this, &MainWindow::filterShapes);

    auto *scroll = new QScrollArea(libraryPage);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *scrollContent = new QWidget(scroll);
    scrollContent->setObjectName(QStringLiteral("ScrollContent"));
    auto *scrollLayout = new QVBoxLayout(scrollContent);
    scrollLayout->setContentsMargins(0, 0, 4, 0);
    scrollLayout->setSpacing(4);

    // 最近使用分组
    m_recentHeader = new QLabel(QStringLiteral("最近使用"), scrollContent);
    m_recentHeader->setObjectName(QStringLiteral("SectionHeader"));
    scrollLayout->addWidget(m_recentHeader);
    m_recentPalette = new ShapePalette({}, 5, scrollContent);
    connect(m_recentPalette, &ShapePalette::shapeActivated, this, [this](shapes::Kind kind) {
        recordRecentShape(kind);
        m_canvas->beginShapeTool(kind);
    });
    scrollLayout->addWidget(m_recentPalette);
    m_recentHeader->hide();
    m_recentPalette->hide();

    addShapeGroup(scrollLayout, QStringLiteral("基础图形"), shapes::basicGroup());
    addShapeGroup(scrollLayout, QStringLiteral("Flowchart 流程图"), shapes::flowchartGroup());

    // 更多图形分组（默认收起，由底部按钮展开）
    const QVector<shapes::Kind> moreKinds = {
        shapes::Kind::Document, shapes::Kind::Cylinder, shapes::Kind::Parallelogram,
        shapes::Kind::Arrow, shapes::Kind::Line, shapes::Kind::Polyline,
        shapes::Kind::ConnectorPoint, shapes::Kind::Text, shapes::Kind::Pentagon,
        shapes::Kind::Hexagon, shapes::Kind::Star, shapes::Kind::Triangle,
    };
    addShapeGroup(scrollLayout, QStringLiteral("更多图形"), moreKinds);
    m_moreGroupIndex = m_shapeGroups.size() - 1;
    m_shapeGroups[m_moreGroupIndex].enabled = false;
    m_shapeGroups[m_moreGroupIndex].header->hide();
    m_shapeGroups[m_moreGroupIndex].palette->hide();
    refreshRecentShapes();

    scrollLayout->addStretch(1);

    scroll->setWidget(scrollContent);
    libraryLayout->addWidget(scroll, 1);

    auto *more = new QPushButton(QStringLiteral("更多图形"), libraryPage);
    more->setObjectName(QStringLiteral("MoreShapes"));
    more->setFixedHeight(36);
    more->setCursor(Qt::PointingHandCursor);
    connect(more, &QPushButton::clicked, this, [this, more] {
        if (m_moreGroupIndex < 0 || m_moreGroupIndex >= m_shapeGroups.size())
            return;
        ShapeGroup &group = m_shapeGroups[m_moreGroupIndex];
        group.enabled = !group.enabled;
        group.userCollapsed = false;
        more->setText(group.enabled ? QStringLiteral("收起更多图形")
                                    : QStringLiteral("更多图形"));
        filterShapes(m_search ? m_search->text() : QString());
    });
    libraryLayout->addWidget(more);

    librarySubStack->addWidget(libraryPage);

    // --- 我的组件子页（占位） ---
    auto *myComponentsPage = new QWidget(librarySubStack);
    auto *myLayout = new QVBoxLayout(myComponentsPage);
    myLayout->setContentsMargins(18, 24, 18, 24);
    myLayout->setSpacing(8);
    myLayout->addStretch(1);
    auto *myTitle = new QLabel(QStringLiteral("暂无自定义组件"), myComponentsPage);
    myTitle->setObjectName(QStringLiteral("PanelHint"));
    myTitle->setAlignment(Qt::AlignCenter);
    myLayout->addWidget(myTitle);
    auto *myHint = new QLabel(QStringLiteral("「我的组件」功能正在规划中，敬请期待"), myComponentsPage);
    myHint->setObjectName(QStringLiteral("PanelHint"));
    myHint->setAlignment(Qt::AlignCenter);
    myHint->setWordWrap(true);
    myLayout->addWidget(myHint);
    myLayout->addStretch(1);
    librarySubStack->addWidget(myComponentsPage);

    connect(m_sideTabs, &NavTabBar::currentChanged,
            librarySubStack, &QStackedWidget::setCurrentIndex);

    // --- 模板页（左侧顶部图标） ---
    auto *templatePage = new QWidget(m_sidebarStack);
    auto *templateLayout = new QVBoxLayout(templatePage);
    templateLayout->setContentsMargins(16, 16, 16, 16);
    templateLayout->setSpacing(8);
    auto *templateTitle = new QLabel(QStringLiteral("模板"), templatePage);
    templateTitle->setObjectName(QStringLiteral("DialogTitle"));
    templateLayout->addWidget(templateTitle);
    auto *templateHint = new QLabel(QStringLiteral("选择一个内置模板，在新标签页中快速开始"), templatePage);
    templateHint->setObjectName(QStringLiteral("PanelHint"));
    templateHint->setWordWrap(true);
    templateLayout->addWidget(templateHint);
    templateLayout->addSpacing(4);

    struct BuiltinTemplateItem
    {
        const char *icon;
        const char *title;
        int index;
    };
    const BuiltinTemplateItem builtinTemplates[] = {
        {"document", "基本业务流程图", 0},
        {"template", "审批流", 1},
        {"group", "系统架构图", 2},
    };
    for (const BuiltinTemplateItem &item : builtinTemplates) {
        auto *button = new IconButton(templatePage);
        button->setIconName(QString::fromLatin1(item.icon), 16);
        button->setHorizontalPadding(8);
        button->setLabel(QString::fromUtf8(item.title));
        button->setToolTip(QString::fromUtf8(item.title));
        button->setFixedHeight(36);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        const int templateIndex = item.index;
        connect(button, &IconButton::clicked, this,
                [this, templateIndex] { applyBuiltinTemplate(templateIndex); });
        templateLayout->addWidget(button);
    }
    templateLayout->addStretch(1);

    // --- 风格页（左侧底部图标） ---
    auto *stylePage = new QWidget(m_sidebarStack);
    auto *styleLayout = new QVBoxLayout(stylePage);
    styleLayout->setContentsMargins(16, 16, 16, 16);
    styleLayout->setSpacing(8);
    auto *styleTitle = new QLabel(QStringLiteral("风格"), stylePage);
    styleTitle->setObjectName(QStringLiteral("DialogTitle"));
    styleLayout->addWidget(styleTitle);
    auto *styleHint = new QLabel(QStringLiteral("风格与主题设置将在美化功能中接入"), stylePage);
    styleHint->setObjectName(QStringLiteral("PanelHint"));
    styleHint->setWordWrap(true);
    styleLayout->addWidget(styleHint);
    styleLayout->addStretch(1);

    m_sidebarStack->addWidget(libraryRoot);
    m_sidebarStack->addWidget(templatePage);
    m_sidebarStack->addWidget(stylePage);
    m_sidebarStack->setCurrentIndex(0);

    return card;
}

void MainWindow::addShapeGroup(QVBoxLayout *layout, const QString &title,
                               const QVector<shapes::Kind> &kinds)
{
    auto *header = new QPushButton(QStringLiteral("▾  %1").arg(title), layout->parentWidget());
    header->setObjectName(QStringLiteral("ShapeSectionHeader"));
    header->setFlat(true);
    header->setCursor(Qt::PointingHandCursor);
    header->setMinimumWidth(0);
    header->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    header->setStyleSheet(QStringLiteral(
        "QPushButton{border:none;background:transparent;color:#1F2329;"
        "font-size:13px;font-weight:500;text-align:left;padding:6px 0;}"));
    layout->addWidget(header);

    auto *palette = new ShapePalette(kinds, 5, layout->parentWidget());
    connect(palette, &ShapePalette::shapeActivated, this, [this](shapes::Kind kind) {
        recordRecentShape(kind);
        m_canvas->beginShapeTool(kind);
    });
    layout->addWidget(palette);

    ShapeGroup group;
    group.header = header;
    group.palette = palette;
    m_shapeGroups.append(group);
    const int index = m_shapeGroups.size() - 1;
    const QString baseTitle = title;
    connect(header, &QPushButton::clicked, this, [this, index, baseTitle] {
        if (index < 0 || index >= m_shapeGroups.size())
            return;
        ShapeGroup &g = m_shapeGroups[index];
        g.userCollapsed = !g.userCollapsed;
        if (auto *button = qobject_cast<QPushButton *>(g.header)) {
            button->setText((g.userCollapsed ? QStringLiteral("▸  %1")
                                             : QStringLiteral("▾  %1")).arg(baseTitle));
        }
        filterShapes(m_search ? m_search->text() : QString());
    });
}

void MainWindow::recordRecentShape(shapes::Kind kind)
{
    QStringList names = m_settingsController->recentShapes();
    const QString type = shapes::typeName(kind);
    names.removeAll(type);
    names.prepend(type);
    while (names.size() > 8)
        names.removeLast();
    m_settingsController->setRecentShapes(names);
    QTimer::singleShot(0, this, &MainWindow::refreshRecentShapes);
}

void MainWindow::refreshRecentShapes()
{
    if (!m_recentPalette)
        return;
    const QStringList names = m_settingsController->recentShapes();
    QVector<shapes::Kind> kinds;
    for (const QString &name : names) {
        if (const shapes::Def *def = shapes::findByTypeName(name)) {
            if (!kinds.contains(def->kind))
                kinds.append(def->kind);
        }
    }
    m_recentPalette->setKinds(kinds);
    const bool has = !kinds.isEmpty();
    if (m_recentPalette)
        m_recentPalette->setVisible(has);
    if (m_recentHeader)
        m_recentHeader->setVisible(has);
}

void MainWindow::filterShapes(const QString &text)
{
    for (ShapeGroup &group : m_shapeGroups) {
        group.palette->setFilter(text);
        const bool has = group.palette->hasVisibleItems();
        const bool showHeader = group.enabled && (text.isEmpty() || has);
        group.header->setVisible(showHeader);
        const bool showPalette = showHeader && (text.isEmpty() ? !group.userCollapsed : has);
        group.palette->setVisible(showPalette);
    }
    if (m_recentPalette && m_recentHeader) {
        m_recentPalette->setFilter(text);
        const bool has = m_recentPalette->hasVisibleItems();
        m_recentHeader->setVisible(has);
        m_recentPalette->setVisible(has);
    }
}

// ---------------------------------------------------------------- 画布区域

QWidget *MainWindow::buildCanvasArea()
{
    auto *board = new CanvasBoard(this);
    auto *column = board;
    auto *layout = board->contentLayout();
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_canvasStack = new QStackedWidget(board);
    layout->addWidget(m_canvasStack, 1);

    // 画布右上角竖向悬浮工具条（属性 / 网格 / 适应窗口），固定在画板右上角
    m_canvasColumn = column;
    m_floatingTools = buildRail(column);
    column->installEventFilter(this);
    QTimer::singleShot(0, this, &MainWindow::positionFloatingTools);

    return board;
}

QWidget *MainWindow::buildRail(QWidget *parent)
{
    auto *card = new Card(parent);
    card->setFillColor(QColor(0xFF, 0xFF, 0xFF));
    card->setRadius(6);
    // 宽度刚好包住一列按钮，高度刚好包住 4 个按钮（属性 / 网格 / 适应窗口 / 循环动画），不再垂直拉伸
    card->setFixedSize(36, 126);

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(2);

    m_propertyButton = iconButton(QStringLiteral("property"), QStringLiteral("属性面板"));
    m_propertyButton->setCheckable(true);
    connect(m_propertyButton, &IconButton::clicked, this, &MainWindow::togglePropertyDock);

    m_railGridButton = iconButton(QStringLiteral("grid"), QStringLiteral("显示网格"));
    m_railGridButton->setCheckable(true);
    m_railGridButton->setChecked(true);
    connect(m_railGridButton, &IconButton::clicked, this,
            [this](bool checked) { setGridVisible(checked); });

    IconButton *fit = iconButton(QStringLiteral("fit"), QStringLiteral("适应窗口"));
    connect(fit, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->fitToWindow();
    });

    m_railAnimButton = iconButton(QStringLiteral("anim"), QStringLiteral("流程图循环动画"));
    m_railAnimButton->setObjectName(QStringLiteral("CanvasAnimButton"));
    m_railAnimButton->setCheckable(true);
    connect(m_railAnimButton, &IconButton::clicked, this, [this](bool checked) {
        if (m_canvas)
            m_canvas->setFlowAnimationEnabled(checked);
        if (m_railAnimButton) {
            m_railAnimButton->setToolTip(checked ? QStringLiteral("停止循环动画")
                                                 : QStringLiteral("流程图循环动画"));
        }
    });

    layout->addWidget(m_propertyButton, 0, Qt::AlignHCenter);
    layout->addWidget(m_railGridButton, 0, Qt::AlignHCenter);
    layout->addWidget(fit, 0, Qt::AlignHCenter);
    layout->addWidget(m_railAnimButton, 0, Qt::AlignHCenter);
    card->raise();

    return card;
}

void MainWindow::positionFloatingTools()
{
    if (!m_floatingTools || !m_canvasColumn)
        return;
    const int margin = 12;
    const int x = std::max(0, m_canvasColumn->width() - m_floatingTools->width() - margin);
    m_floatingTools->move(x, margin);
    m_floatingTools->raise();
    m_floatingTools->setVisible(m_canvas != nullptr);
}

void MainWindow::positionSidebarSplitter()
{
    if (!m_sidebarSplitter || !m_sidebar || !m_canvasColumn)
        return;
    if (!m_sidebar->isVisible() || m_sidebar->width() <= 0) {
        m_sidebarSplitter->hide();
        return;
    }
    const QRect sideRect = m_sidebar->geometry();
    const int handleW = m_sidebarSplitter->width();
    // 浮于图形面板与画布接缝正中：视觉 0 间隙，同时保留 6px 拖动调宽热区
    const int x = sideRect.right() + 1 - handleW / 2;
    m_sidebarSplitter->setGeometry(x, sideRect.top(), handleW, sideRect.height());
    m_sidebarSplitter->show();
    m_sidebarSplitter->raise();
}
