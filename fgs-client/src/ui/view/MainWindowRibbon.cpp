#include "MainWindowCommon.h"

QWidget *MainWindow::buildRibbonHolder(QWidget *parent)
{
    auto *holder = new QWidget(parent);
    holder->setObjectName(QStringLiteral("RibbonHolder"));
    holder->setFixedHeight(42);
    auto *holderLayout = new QHBoxLayout(holder);
    holderLayout->setContentsMargins(0, 0, 0, 0);
    holderLayout->setSpacing(0);

    // 每个页签独立成页：按当前页宽度自适应，窗口过窄时才出现横向滚动条
    m_ribbonPages.clear();
    QWidget *startPage = buildRibbonStart();
    QWidget *arrangePage = buildRibbonArrange();
    QWidget *pagePage = buildRibbonPage();
    QWidget *exportPage = buildRibbonExport();
    QWidget *aiPage = buildRibbonAi();
    m_ribbonPages << startPage << arrangePage << pagePage << exportPage << aiPage;
    for (QWidget *page : m_ribbonPages) {
        page->setMinimumWidth(page->sizeHint().width());
        page->setFixedHeight(42);
        page->hide();
    }

    m_ribbonScroll = new QScrollArea(holder);
    m_ribbonScroll->setFrameShape(QFrame::NoFrame);
    m_ribbonScroll->setWidgetResizable(true);
    // UX-07：隐藏横向滚动条，溢出时改用左右箭头翻页
    m_ribbonScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_ribbonScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_ribbonScroll->setStyleSheet(
        QStringLiteral("QScrollArea{background:transparent;border:none;}"));
    holderLayout->addWidget(m_ribbonScroll);

    auto makeArrow = [this, holder](const QString &text, bool left) {
        auto *arrow = new QToolButton(holder);
        arrow->setText(text);
        arrow->setFixedSize(18, 26);
        arrow->setCursor(Qt::PointingHandCursor);
        arrow->setFocusPolicy(Qt::NoFocus);
        arrow->setStyleSheet(QStringLiteral(
            "QToolButton{border:1px solid #E5E6EB;border-radius:6px;"
            "background:rgba(247,248,250,235);color:#4E5969;font-size:18px;"
            "font-weight:600;padding:0;}"
            "QToolButton:hover{background:#F2F3F5;color:#3668D8;}"
            "QToolButton:disabled{color:#C9CDD4;background:rgba(247,248,250,180);}"));
        arrow->hide();
        connect(arrow, &QToolButton::clicked, this,
                [this, left] { scrollRibbonBy(left ? -1 : 1); });
        return arrow;
    };
    m_ribbonLeftArrow = makeArrow(QStringLiteral("‹"), true);
    m_ribbonRightArrow = makeArrow(QStringLiteral("›"), false);

    m_ribbonScrollAnim = new QPropertyAnimation(m_ribbonScroll->horizontalScrollBar(),
                                                "value", this);
    m_ribbonScrollAnim->setDuration(150);
    m_ribbonScrollAnim->setEasingCurve(QEasingCurve::OutCubic);

    connect(m_ribbonScroll->horizontalScrollBar(), &QScrollBar::rangeChanged, this,
            [this](int, int) { updateRibbonArrows(); });
    connect(m_ribbonScroll->horizontalScrollBar(), &QScrollBar::valueChanged, this,
            [this](int) { updateRibbonArrows(); });
    holder->installEventFilter(this);

    m_ribbonTabs->setCurrentIndex(0);
    if (!m_ribbonPages.isEmpty()) {
        m_ribbonScroll->setWidget(m_ribbonPages.first());
        m_ribbonPages.first()->show();
    }
    connect(m_ribbonTabs, &NavTabBar::currentChanged, this, [this, holder](int index) {
        if (index < 0 || index >= m_ribbonPages.size() || !m_ribbonScroll)
            return;
        QWidget *page = m_ribbonPages.at(index);
        QWidget *old = m_ribbonScroll->takeWidget();
        if (old && old != page) {
            old->hide();
            old->setParent(holder);
        }
        if (m_ribbonScroll->widget() != page)
            m_ribbonScroll->setWidget(page);
        page->show();
        QTimer::singleShot(0, this, &MainWindow::updateRibbonArrows);
    });
    QTimer::singleShot(0, this, &MainWindow::updateRibbonArrows);
    return holder;
}

QWidget *MainWindow::buildRibbonStart()
{
    auto *panel = new RibbonPanel;
    panel->setFixedHeight(42);
    panel->addStretch(); // 工具栏内容整体居中：从中间向两侧展开

    // ---------------- 撤销 / 重做 ----------------
    m_undoButton = iconButton(QStringLiteral("undo"), QStringLiteral("撤销 (Ctrl+Z)"));
    m_redoButton = iconButton(QStringLiteral("redo"), QStringLiteral("重做 (Ctrl+Y)"));
    m_undoButton->setEnabled(false);
    m_redoButton->setEnabled(false);
    connect(m_undoButton, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->undo();
    });
    connect(m_redoButton, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->redo();
    });
    panel->addWidget(m_undoButton);
    panel->addWidget(m_redoButton);
    panel->addSeparator();

    // ---------------- 文本格式 ----------------
    // 字体 / 字号改用与工具栏其余下拉一致的 DropdownButton + 菜单（弹出层出现在按钮下方）
    m_fontCombo = new DropdownButton(panel);
    m_fontCombo->setObjectName(QStringLiteral("FontDropdown"));
    m_fontCombo->setToolTip(QStringLiteral("字体"));
    auto *fontCombo = m_fontCombo;
    const QStringList families = {
#ifdef Q_OS_WIN
        QStringLiteral("微软雅黑"), QStringLiteral("Segoe UI"),
        QStringLiteral("Arial"), QStringLiteral("宋体"), QStringLiteral("黑体")
#else
        QStringLiteral("PingFang SC"), QStringLiteral("微软雅黑"),
        QStringLiteral("Helvetica Neue"), QStringLiteral("Arial"),
        QStringLiteral("Songti SC")
#endif
    };
    auto *fontMenu = new ContextMenu(fontCombo);
    for (const QString &family : families)
        fontMenu->addAction(family);
    fontCombo->setMenu(fontMenu, true);
    fontCombo->setCurrentIndex(0);
    panel->addWidget(fontCombo);

    m_sizeCombo = new DropdownButton(panel);
    m_sizeCombo->setObjectName(QStringLiteral("SizeDropdown"));
    m_sizeCombo->setToolTip(QStringLiteral("字号"));
    auto *sizeCombo = m_sizeCombo;
    const QStringList sizes = {QStringLiteral("10px"),  QStringLiteral("11px"),
                               QStringLiteral("12px"),  QStringLiteral("13px"),
                               QStringLiteral("14px"),  QStringLiteral("16px"),
                               QStringLiteral("18px"),  QStringLiteral("20px"),
                               QStringLiteral("24px"),  QStringLiteral("32px"),
                               QStringLiteral("48px")};
    auto *sizeMenu = new ContextMenu(sizeCombo);
    for (const QString &size : sizes)
        sizeMenu->addAction(size);
    sizeCombo->setMenu(sizeMenu, true);
    sizeCombo->setCurrentIndex(3);
    panel->addWidget(sizeCombo);

    m_boldButton = iconButton(QStringLiteral("bold"), QStringLiteral("加粗"));
    m_boldButton->setCheckable(true);
    m_italicButton = iconButton(QStringLiteral("italic"), QStringLiteral("斜体"));
    m_italicButton->setCheckable(true);
    m_underlineButton = iconButton(QStringLiteral("underline"), QStringLiteral("下划线"));
    m_underlineButton->setCheckable(true);
    panel->addWidget(m_boldButton);
    panel->addWidget(m_italicButton);
    panel->addWidget(m_underlineButton);

    // 文本对齐下拉按钮（仅图标 + 指示器）
    m_alignDropdown = new DropdownButton(panel);
    m_alignDropdown->setObjectName(QStringLiteral("AlignDropdown"));
    m_alignDropdown->setToolTip(QStringLiteral("文本对齐"));
    m_alignDropdown->setLabel(QStringLiteral("文本对齐"));
    m_alignDropdown->setSelectionUpdatesLabel(false);
    m_alignDropdown->setIconName(QStringLiteral("text-align-center"), 16);
    auto *alignMenu = new ContextMenu(m_alignDropdown);
    struct AlignOption
    {
        const char *icon;
        const char *text;
        Qt::Alignment align;
    };
    const AlignOption alignOptions[] = {
        {"text-align-left", "左对齐", Qt::AlignLeft | Qt::AlignVCenter},
        {"text-align-center", "居中", Qt::AlignHCenter | Qt::AlignVCenter},
        {"text-align-right", "右对齐", Qt::AlignRight | Qt::AlignVCenter},
    };
    for (const AlignOption &option : alignOptions) {
        QAction *action = alignMenu->addAction(
            QIcon(svgicons::pixmap(QString::fromLatin1(option.icon), 16,
                                   svgicons::normalColor())),
            QString::fromUtf8(option.text));
        action->setProperty("fgIcon", QString::fromLatin1(option.icon));
        action->setData(int(option.align));
    }
    m_alignDropdown->setMenu(alignMenu, true);
    m_alignDropdown->setCurrentIndex(1);
    panel->addWidget(m_alignDropdown);
    connect(m_alignDropdown, &DropdownButton::currentIndexChanged, this, [this](int index) {
        if (!m_canvas || !m_alignDropdown || !m_alignDropdown->menu())
            return;
        const QList<QAction *> actions = m_alignDropdown->menu()->actions();
        if (index < 0 || index >= actions.size())
            return;
        const QAction *chosen = actions.at(index);
        m_canvas->setSelectedTextAlign(Qt::Alignment(chosen->data().toInt()));
        m_alignDropdown->setToolTip(QStringLiteral("文本对齐：%1").arg(chosen->text()));
    });

    const auto addPresetColors = [this](QMenu *menu, bool textColor) {
        struct Preset
        {
            QColor color;
            const char *name;
        };
        const Preset presets[] = {
            {QColor(0x1F, 0x23, 0x29), "黑色"},
            {QColor(0x4E, 0x59, 0x69), "深灰"},
            {QColor(0x86, 0x90, 0x9C), "浅灰"},
            {QColor(0xF5, 0x3F, 0x3F), "红色"},
            {QColor(0xFF, 0x7D, 0x00), "橙色"},
            {QColor(0xF7, 0xBA, 0x1E), "黄色"},
            {QColor(0x00, 0xB4, 0x2A), "绿色"},
            {QColor(0x14, 0xC9, 0xC9), "青色"},
            {QColor(0x36, 0x68, 0xD8), "蓝色"},
            {QColor(0x72, 0x2E, 0xD1), "紫色"},
        };
        for (const Preset &preset : presets) {
            const QColor color = preset.color;
            QAction *action = menu->addAction(colorSwatchIcon(color),
                                              QString::fromUtf8(preset.name));
            connect(action, &QAction::triggered, this, [this, textColor, color] {
                if (!m_canvas)
                    return;
                if (textColor) {
                    m_canvas->setSelectedTextColor(color);
                } else if (m_canvas->selectedConnector()) {
                    m_canvas->setConnectorStroke(color);
                } else {
                    m_canvas->setSelectedStroke(color);
                }
            });
        }
        menu->addSeparator();
    };

    // 字体颜色下拉按钮
    m_textColorDropdown = new DropdownButton(panel);
    m_textColorDropdown->setObjectName(QStringLiteral("TextColorDropdown"));
    m_textColorDropdown->setToolTip(QStringLiteral("字体颜色"));
    m_textColorDropdown->setLabel(QStringLiteral("字体颜色"));
    m_textColorDropdown->setIconName(QStringLiteral("text-color"), 16);
    auto *textColorMenu = new ContextMenu(m_textColorDropdown);
    addPresetColors(textColorMenu, true);
    QAction *moreTextColors = textColorMenu->addAction(QStringLiteral("更多颜色…"));
    connect(moreTextColors, &QAction::triggered, this, [this] {
        if (!m_canvas)
            return;
        ShapeItem *shape = m_canvas->singleSelectedShape();
        const QColor initial = shape ? shape->style.textColor : QColor(0x1F, 0x23, 0x29);
        const QColor color = ColorPickerDialog::getColor(this, QStringLiteral("字体颜色"),
                                                         initial, false, nullptr,
                                                         m_settingsController);
        if (color.isValid())
            m_canvas->setSelectedTextColor(color);
    });
    m_textColorDropdown->setMenu(textColorMenu, false);
    panel->addWidget(m_textColorDropdown);
    panel->addSeparator();

    // ---------------- 线条 / 连接线样式 ----------------
    auto *lineColorDropdown = new DropdownButton(panel);
    lineColorDropdown->setObjectName(QStringLiteral("LineColorDropdown"));
    lineColorDropdown->setToolTip(QStringLiteral("线条颜色"));
    lineColorDropdown->setIconName(QStringLiteral("line-color"), 16);
    lineColorDropdown->setLabel(QStringLiteral("线条颜色"));
    auto *lineColorMenu = new ContextMenu(lineColorDropdown);
    addPresetColors(lineColorMenu, false);
    QAction *moreLineColors = lineColorMenu->addAction(QStringLiteral("更多颜色…"));
    connect(moreLineColors, &QAction::triggered, this, [this] {
        if (!m_canvas)
            return;
        QColor initial(0x4E, 0x59, 0x69);
        if (m_canvas->selectedConnector())
            initial = m_canvas->selectedConnector()->style.stroke;
        else if (!m_canvas->selectedShapes().isEmpty())
            initial = m_canvas->selectedShapes().first()->style.stroke;
        const QColor color = ColorPickerDialog::getColor(this, QStringLiteral("线条颜色"),
                                                         initial, false, nullptr,
                                                         m_settingsController);
        if (!color.isValid())
            return;
        if (m_canvas->selectedConnector())
            m_canvas->setConnectorStroke(color);
        else
            m_canvas->setSelectedStroke(color);
    });
    lineColorDropdown->setMenu(lineColorMenu, false);
    panel->addWidget(lineColorDropdown);

    auto *widthDropdown = new DropdownButton(panel);
    widthDropdown->setObjectName(QStringLiteral("LineWidthDropdown"));
    widthDropdown->setToolTip(QStringLiteral("线条宽度：1px"));
    widthDropdown->setLabel(QStringLiteral("线条宽度"));
    widthDropdown->setSelectionUpdatesLabel(false);
    auto *widthMenu = new ContextMenu(widthDropdown);
    for (int w = 1; w <= 6; ++w) {
        QAction *action = widthMenu->addAction(QIcon(icons::lineWidth(w, 16)),
                                               QStringLiteral("%1px").arg(w));
        action->setData(w);
        action->setProperty("fgActiveIcon",
                            QVariant::fromValue(QIcon(icons::lineWidth(w, 16,
                                                                       svgicons::hoverColor()))));
    }
    widthDropdown->setMenu(widthMenu, true);
    widthDropdown->setCurrentIndex(0);
    panel->addWidget(widthDropdown);
    connect(widthDropdown, &DropdownButton::currentIndexChanged, this,
            [this, widthDropdown](int index) {
                const int width = index + 1;
                widthDropdown->setToolTip(QStringLiteral("线条宽度：%1px").arg(width));
                if (!m_canvas)
                    return;
                if (m_canvas->selectedConnector())
                    m_canvas->setConnectorLineWidth(width);
                else if (!m_canvas->selectedShapes().isEmpty())
                    m_canvas->setSelectedShapeLineWidth(width);
            });

    auto *styleDropdown = new DropdownButton(panel);
    styleDropdown->setObjectName(QStringLiteral("LineStyleDropdown"));
    styleDropdown->setToolTip(QStringLiteral("线条样式：实线"));
    styleDropdown->setLabel(QStringLiteral("线条样式"));
    styleDropdown->setSelectionUpdatesLabel(false);
    auto *styleMenu = new ContextMenu(styleDropdown);
    struct LineStyleOption
    {
        const char *text;
        Qt::PenStyle style;
    };
    const LineStyleOption lineStyleOptions[] = {
        {"实线", Qt::SolidLine},
        {"虚线", Qt::DashLine},
        {"点线", Qt::DotLine},
    };
    for (const LineStyleOption &option : lineStyleOptions) {
        QAction *action = styleMenu->addAction(QIcon(icons::lineStyle(option.style, 16)),
                                               QString::fromUtf8(option.text));
        action->setData(int(option.style));
        action->setProperty("fgActiveIcon",
                            QVariant::fromValue(QIcon(icons::lineStyle(option.style, 16,
                                                                       svgicons::hoverColor()))));
    }
    styleDropdown->setMenu(styleMenu, true);
    styleDropdown->setCurrentIndex(0);
    panel->addWidget(styleDropdown);
    connect(styleDropdown, &DropdownButton::currentIndexChanged, this,
            [this, styleDropdown](int index) {
                const QString name = index == 1 ? QStringLiteral("虚线")
                                                 : index == 2 ? QStringLiteral("点线")
                                                              : QStringLiteral("实线");
                styleDropdown->setToolTip(QStringLiteral("线条样式：%1").arg(name));
                if (!m_canvas)
                    return;
                const Qt::PenStyle style = index == 1 ? Qt::DashLine
                                           : index == 2 ? Qt::DotLine
                                                        : Qt::SolidLine;
                if (m_canvas->selectedConnector())
                    m_canvas->setConnectorLineStyle(style);
                else if (!m_canvas->selectedShapes().isEmpty())
                    m_canvas->setSelectedShapeLineStyle(style);
            });
    panel->addSeparator();

    // 连接线类型 / 起点箭头 / 终点箭头
    m_connectorRouteDropdown = new DropdownButton(panel);
    m_connectorRouteDropdown->setObjectName(QStringLiteral("ConnectorRouteDropdown"));
    m_connectorRouteDropdown->setToolTip(QStringLiteral("连线类型：折线"));
    m_connectorRouteDropdown->setLabel(QStringLiteral("连线类型"));
    m_connectorRouteDropdown->setSelectionUpdatesLabel(false);
    auto *routeMenu = new ContextMenu(m_connectorRouteDropdown);
    struct RouteOption
    {
        const char *icon;
        const char *text;
    };
    const RouteOption routeOptions[] = {
        {"route-straight", "直线"},
        {"route-elbow", "折线"},
        {"route-curve", "曲线"},
    };
    for (const RouteOption &option : routeOptions) {
        QAction *action = routeMenu->addAction(
            QIcon(svgicons::pixmap(QString::fromLatin1(option.icon), 16,
                                   svgicons::normalColor())),
            QString::fromUtf8(option.text));
        action->setProperty("fgIcon", QString::fromLatin1(option.icon));
    }
    m_connectorRouteDropdown->setMenu(routeMenu, true);
    m_connectorRouteDropdown->setCurrentIndex(1); // 新建连接线默认正交折线
    panel->addWidget(m_connectorRouteDropdown);
    connect(m_connectorRouteDropdown, &DropdownButton::currentIndexChanged, this,
            [this](int index) {
                const QString name = index == 0 ? QStringLiteral("直线")
                                                 : index == 2 ? QStringLiteral("曲线")
                                                              : QStringLiteral("折线");
                m_connectorRouteDropdown->setToolTip(QStringLiteral("连线类型：%1").arg(name));
                if (m_canvas)
                    m_canvas->setConnectorRoute(index);
            });

    const auto makeArrowDropdown = [panel](const QString &label, const QString &tooltip,
                                            int defaultIndex) {
        auto *dropdown = new DropdownButton(panel);
        dropdown->setLabel(label);
        dropdown->setSelectionUpdatesLabel(false);
        dropdown->setToolTip(tooltip);
        auto *menu = new ContextMenu(dropdown);
        struct ArrowOption
        {
            const char *icon;
            const char *text;
        };
        const ArrowOption options[] = {
            {"arrow-none", "无"},
            {"arrow-solid", "实心箭头"},
            {"arrow-hollow", "空心箭头"},
            {"arrow-dot", "圆点"},
        };
        for (const ArrowOption &option : options) {
            QAction *action = menu->addAction(
                QIcon(svgicons::pixmap(QString::fromLatin1(option.icon), 16,
                                       svgicons::normalColor())),
                QString::fromUtf8(option.text));
            action->setProperty("fgIcon", QString::fromLatin1(option.icon));
        }
        dropdown->setMenu(menu, true);
        dropdown->setCurrentIndex(defaultIndex);
        return dropdown;
    };
    auto *startArrowDropdown = makeArrowDropdown(QStringLiteral("起点"),
                                                 QStringLiteral("起点：无"), 0);
    auto *endArrowDropdown = makeArrowDropdown(QStringLiteral("终点"),
                                               QStringLiteral("终点：实心箭头"), 1);
    startArrowDropdown->setObjectName(QStringLiteral("StartArrowDropdown"));
    endArrowDropdown->setObjectName(QStringLiteral("EndArrowDropdown"));
    panel->addWidget(startArrowDropdown);
    panel->addWidget(endArrowDropdown);

    const auto arrowText = [](int index) {
        switch (index) {
        case 1:
            return QStringLiteral("实心箭头");
        case 2:
            return QStringLiteral("空心箭头");
        case 3:
            return QStringLiteral("圆点");
        default:
            return QStringLiteral("无");
        }
    };
    const auto applyArrows = [this, startArrowDropdown, endArrowDropdown, arrowText] {
        startArrowDropdown->setToolTip(
            QStringLiteral("起点：%1").arg(arrowText(startArrowDropdown->currentIndex())));
        endArrowDropdown->setToolTip(
            QStringLiteral("终点：%1").arg(arrowText(endArrowDropdown->currentIndex())));
        if (m_canvas && m_canvas->selectedConnector())
            m_canvas->setConnectorArrows(startArrowDropdown->currentIndex(),
                                         endArrowDropdown->currentIndex());
    };
    connect(startArrowDropdown, &DropdownButton::currentIndexChanged, this, applyArrows);
    connect(endArrowDropdown, &DropdownButton::currentIndexChanged, this, applyArrows);

    connect(fontCombo, &DropdownButton::currentIndexChanged, this, [this](int) {
        if (m_canvas)
            m_canvas->setSelectedTextFamily(m_fontCombo->currentText());
    });
    connect(sizeCombo, &DropdownButton::currentIndexChanged, this, [this](int) {
        if (!m_canvas)
            return;
        const QString text = m_sizeCombo->currentText().remove(QStringLiteral("px"));
        m_canvas->setSelectedTextSize(text.toInt());
    });
    connect(m_boldButton, &IconButton::toggled, this, [this](bool on) {
        if (m_canvas)
            m_canvas->setSelectedTextBold(on);
    });
    connect(m_italicButton, &IconButton::toggled, this, [this](bool on) {
        if (m_canvas)
            m_canvas->setSelectedTextItalic(on);
    });
    connect(m_underlineButton, &IconButton::toggled, this, [this](bool on) {
        if (m_canvas)
            m_canvas->setSelectedTextUnderline(on);
    });

    m_propertyControls << fontCombo << sizeCombo << m_boldButton << m_italicButton
                       << m_underlineButton << m_alignDropdown << m_textColorDropdown
                       << lineColorDropdown << widthDropdown << styleDropdown
                       << m_connectorRouteDropdown << startArrowDropdown << endArrowDropdown;

    // 一键美化：图标 + 文字 + 指示器
    auto *beautify = new DropdownButton(panel);
    beautify->setObjectName(QStringLiteral("BeautifyDropdown"));
    beautify->setToolTip(QStringLiteral("一键美化"));
    beautify->setIconName(QStringLiteral("beautify"), 16);
    beautify->setLabel(QStringLiteral("一键美化"));
    auto *beautifyMenu = new ContextMenu(beautify);
    QAction *simple = beautifyMenu->addAction(QStringLiteral("简约"));
    QAction *business = beautifyMenu->addAction(QStringLiteral("商务"));
    QAction *handmade = beautifyMenu->addAction(QStringLiteral("手绘"));
    connect(simple, &QAction::triggered, this, [this] {
        if (m_canvas)
            m_canvas->applyTheme(0);
    });
    connect(business, &QAction::triggered, this, [this] {
        if (m_canvas)
            m_canvas->applyTheme(1);
    });
    connect(handmade, &QAction::triggered, this, [this] {
        if (m_canvas)
            m_canvas->applyTheme(2);
    });
    beautify->setMenu(beautifyMenu, false);
    panel->addWidget(beautify);
    panel->addStretch();

    return panel;
}

QWidget *MainWindow::buildRibbonArrange()
{
    auto *panel = new RibbonPanel;
    panel->setFixedHeight(42);
    panel->addStretch(); // 工具栏内容整体居中：从中间向两侧展开

    const auto addDropdown = [panel](const QString &objectName, const QString &label,
                                     const QString &iconName, const QString &tooltip) {
        auto *dropdown = new DropdownButton(panel);
        dropdown->setObjectName(objectName);
        dropdown->setLabel(label);
        dropdown->setIconName(iconName, 16);
        dropdown->setToolTip(tooltip);
        auto *menu = new ContextMenu(dropdown);
        dropdown->setMenu(menu, false);
        panel->addWidget(dropdown);
        return dropdown;
    };
    const auto addMenuAction = [](QMenu *menu, const QString &iconName, const QString &text) {
        QAction *action = menu->addAction(
            QIcon(svgicons::pixmap(iconName, 16, svgicons::normalColor())), text);
        action->setProperty("fgIcon", iconName);
        return action;
    };

    // 层级：上移 / 下移 / 置顶 / 置底
    auto *layerDropdown = addDropdown(QStringLiteral("ArrangeLayerDropdown"),
                                      QStringLiteral("层级"), QStringLiteral("layer-top"),
                                      QStringLiteral("层级：上移 / 下移 / 置顶 / 置底"));
    QMenu *layerMenu = layerDropdown->menu();
    connect(addMenuAction(layerMenu, QStringLiteral("layer-up"), QStringLiteral("上移")),
            &QAction::triggered, this, [this] {
                if (m_canvas)
                    m_canvas->raiseSelection();
            });
    connect(addMenuAction(layerMenu, QStringLiteral("layer-down"), QStringLiteral("下移")),
            &QAction::triggered, this, [this] {
                if (m_canvas)
                    m_canvas->lowerSelection();
            });
    connect(addMenuAction(layerMenu, QStringLiteral("layer-top"), QStringLiteral("置顶")),
            &QAction::triggered, this, [this] {
                if (m_canvas)
                    m_canvas->bringSelectionToFront();
            });
    connect(addMenuAction(layerMenu, QStringLiteral("layer-bottom"), QStringLiteral("置底")),
            &QAction::triggered, this, [this] {
                if (m_canvas)
                    m_canvas->sendSelectionToBack();
            });

    // 对齐：左对齐 / 水平居中 / 右对齐 / 顶端对齐 / 垂直居中 / 底端对齐
    auto *alignDropdown = addDropdown(QStringLiteral("ArrangeAlignDropdown"),
                                      QStringLiteral("对齐"), QStringLiteral("align-left"),
                                      QStringLiteral("对齐所选图形"));
    QMenu *alignMenu = alignDropdown->menu();
    struct AlignItem
    {
        const char *icon;
        const char *text;
        Qt::Alignment alignment;
    };
    const AlignItem alignItems[] = {
        {"align-left", "左对齐", Qt::AlignLeft},
        {"align-center-h", "水平居中", Qt::AlignHCenter},
        {"align-right", "右对齐", Qt::AlignRight},
        {"align-top", "顶端对齐", Qt::AlignTop},
        {"align-middle-v", "垂直居中", Qt::AlignVCenter},
        {"align-bottom", "底端对齐", Qt::AlignBottom},
    };
    for (int i = 0; i < int(sizeof(alignItems) / sizeof(alignItems[0])); ++i) {
        if (i == 3)
            alignMenu->addSeparator();
        const AlignItem &item = alignItems[i];
        const Qt::Alignment edge = item.alignment;
        connect(addMenuAction(alignMenu, QString::fromLatin1(item.icon),
                              QString::fromUtf8(item.text)),
                &QAction::triggered, this, [this, edge] {
                    if (m_canvas)
                        m_canvas->alignSelection(edge);
                });
    }

    // 分布：水平等间距 / 垂直等间距
    auto *distributeDropdown = addDropdown(QStringLiteral("ArrangeDistributeDropdown"),
                                           QStringLiteral("分布"), QStringLiteral("distribute-h"),
                                           QStringLiteral("等间距分布所选图形"));
    QMenu *distributeMenu = distributeDropdown->menu();
    connect(addMenuAction(distributeMenu, QStringLiteral("distribute-h"),
                          QStringLiteral("水平等间距")),
            &QAction::triggered, this, [this] {
                if (m_canvas)
                    m_canvas->distributeSelection(true);
            });
    connect(addMenuAction(distributeMenu, QStringLiteral("distribute-v"),
                          QStringLiteral("垂直等间距")),
            &QAction::triggered, this, [this] {
                if (m_canvas)
                    m_canvas->distributeSelection(false);
            });

    // 等大：等宽 / 等高
    auto *equalizeDropdown = addDropdown(QStringLiteral("ArrangeEqualizeDropdown"),
                                         QStringLiteral("等大"), QStringLiteral("equal-width"),
                                         QStringLiteral("统一所选图形的宽度或高度"));
    QMenu *equalizeMenu = equalizeDropdown->menu();
    connect(addMenuAction(equalizeMenu, QStringLiteral("equal-width"), QStringLiteral("等宽")),
            &QAction::triggered, this, [this] {
                if (m_canvas)
                    m_canvas->equalizeSelection(true);
            });
    connect(addMenuAction(equalizeMenu, QStringLiteral("equal-height"), QStringLiteral("等高")),
            &QAction::triggered, this, [this] {
                if (m_canvas)
                    m_canvas->equalizeSelection(false);
            });

    // 组合：组合 / 取消组合
    auto *groupDropdown = addDropdown(QStringLiteral("ArrangeGroupDropdown"),
                                      QStringLiteral("组合"), QStringLiteral("group"),
                                      QStringLiteral("组合 / 取消组合所选图形"));
    QMenu *groupMenu = groupDropdown->menu();
    connect(addMenuAction(groupMenu, QStringLiteral("group"), QStringLiteral("组合")),
            &QAction::triggered, this, [this] {
                if (m_canvas)
                    m_canvas->groupSelection();
            });
    connect(addMenuAction(groupMenu, QStringLiteral("ungroup"), QStringLiteral("取消组合")),
            &QAction::triggered, this, [this] {
                if (m_canvas)
                    m_canvas->ungroupSelection();
            });

    panel->addStretch();
    return panel;
}

QWidget *MainWindow::buildRibbonPage()
{
    auto *panel = new RibbonPanel;
    panel->setFixedHeight(42);
    panel->addStretch(); // 工具栏内容整体居中：从中间向两侧展开

    // 页面大小：语义化标签 + 下拉菜单（自定义 / A3 / A4 / A5）
    m_pageSizeCombo = new DropdownButton(panel);
    m_pageSizeCombo->setObjectName(QStringLiteral("PageSizeDropdown"));
    m_pageSizeCombo->setIconName(QStringLiteral("document"), 16);
    m_pageSizeCombo->setLabel(QStringLiteral("页面大小"));
    m_pageSizeCombo->setSelectionUpdatesLabel(false);
    m_pageSizeCombo->setToolTip(QStringLiteral("页面大小：A4 尺寸"));
    auto *pageSizeMenu = new ContextMenu(m_pageSizeCombo);
    QAction *customSizeAction = pageSizeMenu->addAction(QStringLiteral("自定义…"));
    customSizeAction->setData(QVariant());
    QAction *a3SizeAction = pageSizeMenu->addAction(QStringLiteral("A3 尺寸"));
    a3SizeAction->setData(QVariant::fromValue(QSizeF(1500, 2100)));
    QAction *a4SizeAction = pageSizeMenu->addAction(QStringLiteral("A4 尺寸"));
    a4SizeAction->setData(QVariant::fromValue(QSizeF(1050, 1500)));
    QAction *a5SizeAction = pageSizeMenu->addAction(QStringLiteral("A5 尺寸"));
    a5SizeAction->setData(QVariant::fromValue(QSizeF(750, 1050)));
    m_pageSizeCombo->setMenu(pageSizeMenu, true);
    m_pageSizeCombo->setCurrentIndex(2);
    connect(m_pageSizeCombo, &DropdownButton::currentIndexChanged, this, [this](int) {
        const QString name = m_pageSizeCombo->currentText();
        m_pageSizeCombo->setToolTip(QStringLiteral("页面大小：%1").arg(name));
        const QSizeF size = m_pageSizeCombo->currentData().toSizeF();
        if (!size.isEmpty())
            applyPagePreset(size);
        else
            promptCustomPageSize();
    });
    panel->addWidget(m_pageSizeCombo);

    // 页面方向：横向 / 纵向
    auto *orientation = new DropdownButton(panel);
    orientation->setObjectName(QStringLiteral("PageOrientationDropdown"));
    orientation->setIconName(QStringLiteral("refresh"), 16);
    orientation->setLabel(QStringLiteral("页面方向"));
    orientation->setToolTip(QStringLiteral("切换横向 / 纵向"));
    auto *orientationMenu = new ContextMenu(orientation);
    QAction *landscapeAction = orientationMenu->addAction(QStringLiteral("横向"));
    QAction *portraitAction = orientationMenu->addAction(QStringLiteral("纵向"));
    orientation->setMenu(orientationMenu, false);
    connect(landscapeAction, &QAction::triggered, this, [this] {
        if (!m_canvas)
            return;
        const QSizeF size = m_canvas->pageSize();
        if (size.width() < size.height())
            swapPageOrientation();
    });
    connect(portraitAction, &QAction::triggered, this, [this] {
        if (!m_canvas)
            return;
        const QSizeF size = m_canvas->pageSize();
        if (size.width() > size.height())
            swapPageOrientation();
    });
    panel->addWidget(orientation);

    // 新建页面：图标 + 文字
    IconButton *newPage = iconButton(QStringLiteral("new"), QStringLiteral("新建页面"),
                                     true, QStringLiteral("新建页面"));
    connect(newPage, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->addPage();
    });
    panel->addWidget(newPage);

    // 页面管理：重命名 / 复制 / 移动 / 删除
    auto *pageOps = new DropdownButton(panel);
    pageOps->setObjectName(QStringLiteral("PageOpsDropdown"));
    pageOps->setIconName(QStringLiteral("template"), 16);
    pageOps->setLabel(QStringLiteral("页面管理"));
    pageOps->setToolTip(QStringLiteral("重命名 / 复制 / 移动 / 删除页面"));
    auto *pageMenu = new ContextMenu(pageOps);
    QAction *rename = pageMenu->addAction(QStringLiteral("重命名页面…"));
    QAction *duplicate = pageMenu->addAction(QStringLiteral("复制页面"));
    QAction *moveLeft = pageMenu->addAction(QStringLiteral("左移"));
    QAction *moveRight = pageMenu->addAction(QStringLiteral("右移"));
    pageMenu->addSeparator();
    QAction *remove = pageMenu->addAction(QStringLiteral("删除页面"));
    connect(pageMenu, &QMenu::aboutToShow, this, [this, moveLeft, moveRight, remove] {
        if (!m_canvas)
            return;
        const int current = m_canvas->currentPage();
        moveLeft->setEnabled(current > 0);
        moveRight->setEnabled(current < m_canvas->pageCount() - 1);
        remove->setEnabled(m_canvas->pageCount() > 1);
    });
    connect(rename, &QAction::triggered, this, [this] {
        if (m_canvas)
            renamePageAt(m_canvas->currentPage());
    });
    connect(duplicate, &QAction::triggered, this, [this] {
        if (m_canvas)
            m_canvas->duplicateCurrentPage();
    });
    connect(moveLeft, &QAction::triggered, this, [this] {
        if (m_canvas)
            m_canvas->movePage(m_canvas->currentPage(), m_canvas->currentPage() - 1);
    });
    connect(moveRight, &QAction::triggered, this, [this] {
        if (m_canvas)
            m_canvas->movePage(m_canvas->currentPage(), m_canvas->currentPage() + 1);
    });
    connect(remove, &QAction::triggered, this, [this] {
        if (m_canvas)
            m_canvas->removePage(m_canvas->currentPage());
    });
    pageOps->setMenu(pageMenu, false);
    panel->addWidget(pageOps);
    panel->addSeparator();

    // 背景颜色：预设色板 + 透明背景 + 更多颜色
    auto *background = new DropdownButton(panel);
    background->setObjectName(QStringLiteral("PageBackgroundDropdown"));
    background->setIconName(QStringLiteral("brush"), 16);
    background->setLabel(QStringLiteral("背景颜色"));
    background->setToolTip(QStringLiteral("页面背景颜色"));
    auto *backgroundMenu = new ContextMenu(background);
    struct BackgroundPreset
    {
        QColor color;
        const char *name;
    };
    const BackgroundPreset backgroundPresets[] = {
        {QColor(0xFF, 0xFF, 0xFF), "白色"},
        {QColor(0xF7, 0xF8, 0xFA), "浅灰"},
        {QColor(0xF5, 0xF6, 0xF8), "灰白"},
        {QColor(0xEE, 0xF3, 0xFF), "浅蓝"},
        {QColor(0xE8, 0xF5, 0xEE), "浅绿"},
        {QColor(0xFF, 0xF4, 0xE5), "浅橙"},
        {QColor(0xFF, 0xEC, 0xF0), "浅粉"},
        {QColor(0xF3, 0xEC, 0xFF), "浅紫"},
    };
    for (const BackgroundPreset &preset : backgroundPresets) {
        const QColor color = preset.color;
        QAction *action = backgroundMenu->addAction(colorSwatchIcon(color),
                                                    QString::fromUtf8(preset.name));
        connect(action, &QAction::triggered, this, [this, color] {
            if (m_canvas)
                m_canvas->setPageBackground(color);
        });
    }
    backgroundMenu->addSeparator();
    QAction *transparentAction = backgroundMenu->addAction(QStringLiteral("透明背景"));
    connect(transparentAction, &QAction::triggered, this, [this] {
        if (m_canvas)
            m_canvas->setPageBackground(QColor(0, 0, 0, 0));
    });
    QAction *moreBackground = backgroundMenu->addAction(QStringLiteral("更多颜色…"));
    connect(moreBackground, &QAction::triggered, this, &MainWindow::choosePageBackground);
    background->setMenu(backgroundMenu, false);
    panel->addWidget(background);
    panel->addSeparator();

    // 网格大小：10 / 20 / 40 / 50 px
    auto *gridSizeDropdown = new DropdownButton(panel);
    gridSizeDropdown->setObjectName(QStringLiteral("GridSizeDropdown"));
    gridSizeDropdown->setIconName(QStringLiteral("grid"), 16);
    gridSizeDropdown->setLabel(QStringLiteral("网格大小"));
    gridSizeDropdown->setSelectionUpdatesLabel(false);
    gridSizeDropdown->setToolTip(QStringLiteral("网格大小：20px"));
    auto *gridSizeMenu = new ContextMenu(gridSizeDropdown);
    const QList<int> gridSizes = {10, 20, 40, 50};
    for (int gridSize : gridSizes) {
        QAction *gridSizeAction = gridSizeMenu->addAction(QStringLiteral("%1px").arg(gridSize));
        gridSizeAction->setData(gridSize);
    }
    gridSizeDropdown->setMenu(gridSizeMenu, true);
    gridSizeDropdown->setCurrentIndex(1); // 默认 20px
    connect(gridSizeMenu, &QMenu::triggered, this, [this, gridSizeDropdown](QAction *action) {
        const int gridSize = action->data().toInt();
        if (gridSize <= 0)
            return;
        gridSizeDropdown->setToolTip(QStringLiteral("网格大小：%1px").arg(gridSize));
        if (m_canvas)
            m_canvas->setGridSize(gridSize);
    });
    panel->addWidget(gridSizeDropdown);

    // 显示网格 / 吸附网格：图标 + 文字
    m_ribbonGridButton = iconButton(QStringLiteral("grid"), QStringLiteral("显示/隐藏网格"),
                                    true, QStringLiteral("显示网格"));
    m_ribbonGridButton->setCheckable(true);
    m_ribbonGridButton->setChecked(true);
    connect(m_ribbonGridButton, &IconButton::clicked, this,
            [this](bool checked) { setGridVisible(checked); });
    panel->addWidget(m_ribbonGridButton);

    IconButton *snap = iconButton(QStringLiteral("grid"), QStringLiteral("吸附到网格"),
                                  true, QStringLiteral("吸附网格"));
    snap->setCheckable(true);
    snap->setChecked(true);
    connect(snap, &IconButton::clicked, this, [this](bool checked) {
        if (m_canvas)
            m_canvas->setSnapToGrid(checked);
    });
    panel->addWidget(snap);
    panel->addSeparator();

    // 缩放：适应窗口 / 1:1 / 预设比例
    m_zoomCombo = new DropdownButton(panel);
    m_zoomCombo->setObjectName(QStringLiteral("ZoomDropdown"));
    m_zoomCombo->setIconName(QStringLiteral("fit"), 16);
    m_zoomCombo->setLabel(QStringLiteral("缩放"));
    m_zoomCombo->setToolTip(QStringLiteral("缩放：100%"));
    auto *zoomMenu = new ContextMenu(m_zoomCombo);
    QAction *fitAction = zoomMenu->addAction(QStringLiteral("适应窗口"));
    QAction *actualAction = zoomMenu->addAction(QStringLiteral("1:1"));
    zoomMenu->addSeparator();
    const QList<int> zooms = {25, 50, 75, 125, 150, 200};
    for (int z : zooms) {
        QAction *zoomAction = zoomMenu->addAction(QStringLiteral("%1%").arg(z));
        zoomAction->setData(z);
    }
    m_zoomCombo->setMenu(zoomMenu, false);
    connect(fitAction, &QAction::triggered, this, [this] {
        if (m_canvas)
            m_canvas->fitToWindow();
    });
    connect(actualAction, &QAction::triggered, this, [this] {
        if (m_canvas)
            m_canvas->zoomReset();
    });
    for (QAction *action : zoomMenu->actions()) {
        if (!action || action->isSeparator() || action == fitAction || action == actualAction)
            continue;
        connect(action, &QAction::triggered, this, [this, action] {
            if (!m_canvas)
                return;
            const int percent = action->data().toInt();
            m_canvas->setZoom(percent / 100.0,
                              QPointF(m_canvas->viewport()->rect().center()));
        });
    }
    panel->addWidget(m_zoomCombo);

    panel->addStretch();
    return panel;
}

QWidget *MainWindow::buildRibbonExport()
{
    auto *panel = new RibbonPanel;
    panel->setFixedHeight(42);
    panel->addStretch(); // 工具栏内容整体居中：从中间向两侧展开

    IconButton *exportPngButton = iconButton(QStringLiteral("image"),
                                             QStringLiteral("导出 PNG（可选倍率、当前页/全部页/长图）"),
                                             true, QStringLiteral("导出 PNG"));
    exportPngButton->setObjectName(QStringLiteral("ExportPngButton"));
    connect(exportPngButton, &IconButton::clicked, this, &MainWindow::exportPng);
    panel->addWidget(exportPngButton);

    IconButton *exportPdfButton = iconButton(QStringLiteral("export-pdf"),
                                             QStringLiteral("导出 PDF（多页按页导出）"),
                                             true, QStringLiteral("导出 PDF"));
    exportPdfButton->setObjectName(QStringLiteral("ExportPdfButton"));
    connect(exportPdfButton, &IconButton::clicked, this, &MainWindow::exportPdf);
    panel->addWidget(exportPdfButton);

    IconButton *exportSvgButton = iconButton(QStringLiteral("export-svg"),
                                             QStringLiteral("导出 SVG（当前页面矢量图）"),
                                             true, QStringLiteral("导出 SVG"));
    exportSvgButton->setObjectName(QStringLiteral("ExportSvgButton"));
    connect(exportSvgButton, &IconButton::clicked, this, &MainWindow::exportSvg);
    panel->addWidget(exportSvgButton);

    IconButton *exportGifButton = iconButton(QStringLiteral("anim"),
                                             QStringLiteral("导出 GIF 动图（当前页面循环动画）"),
                                             true, QStringLiteral("导出 GIF"));
    exportGifButton->setObjectName(QStringLiteral("ExportGifButton"));
    connect(exportGifButton, &IconButton::clicked, this, &MainWindow::exportGif);
    panel->addWidget(exportGifButton);

    panel->addSeparator();

    IconButton *copyImageButton = iconButton(QStringLiteral("copy"),
                                             QStringLiteral("将当前页面复制为图片到剪贴板"),
                                             true, QStringLiteral("复制为图片"));
    copyImageButton->setObjectName(QStringLiteral("CopyImageButton"));
    connect(copyImageButton, &IconButton::clicked, this, &MainWindow::copyAsImage);
    panel->addWidget(copyImageButton);

    panel->addStretch();
    return panel;
}

QWidget *MainWindow::buildRibbonAi()
{
    auto *panel = new RibbonPanel;
    panel->setFixedHeight(42);
    panel->addStretch();

    IconButton *aiButton = iconButton(QStringLiteral("beautify"),
                                      QStringLiteral("AI 生成流程图"),
                                      true, QStringLiteral("AI 生成流程图"));
    aiButton->setObjectName(QStringLiteral("AiGenerateButton"));
    connect(aiButton, &IconButton::clicked, this, &MainWindow::promptAiGenerateFlowchart);
    panel->addWidget(aiButton);

    panel->addStretch();
    return panel;
}

// ---------------------------------------------------------------- 左侧
