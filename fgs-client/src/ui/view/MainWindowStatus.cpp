#include "MainWindowCommon.h"

void MainWindow::buildStatusBar()
{
    // 状态栏左侧：页面列表图标 + 页面页签 + 新建页面
    m_statusPageTabs = new QWidget(this);
    auto *pageTabsLayout = new QHBoxLayout(m_statusPageTabs);
    pageTabsLayout->setContentsMargins(10, 0, 8, 0);
    pageTabsLayout->setSpacing(2);

    const auto makeStatusSeparator = [](QWidget *parent) {
        auto *line = new QFrame(parent);
        line->setFixedSize(1, 14);
        line->setStyleSheet(QStringLiteral("background: #E5E6EB; border: none;"));
        return line;
    };

    IconButton *pageListButton = new IconButton(m_statusPageTabs);
    pageListButton->setObjectName(QStringLiteral("StatusPageListButton"));
    pageListButton->setIconName(QStringLiteral("layers"), 16);
    pageListButton->setToolTip(QStringLiteral("画布列表"));
    connect(pageListButton, &IconButton::clicked, this, [this, pageListButton] {
        if (!m_canvas)
            return;
        ContextMenu menu(this);
        const int current = m_canvas->currentPage();
        for (int i = 0; i < m_canvas->pageCount(); ++i) {
            QAction *action = menu.addAction(
                QIcon(svgicons::pixmap(QStringLiteral("document"), 14,
                                       i == current ? svgicons::activeColor()
                                                    : svgicons::normalColor())),
                QStringLiteral("画布%1").arg(i + 1));
            if (i == current) {
                QFont f = action->font();
                f.setBold(true);
                action->setFont(f);
            }
            connect(action, &QAction::triggered, this, [this, i] {
                if (m_canvas)
                    m_canvas->setCurrentPage(i);
            });
        }
        menu.addSeparator();
        QAction *add = menu.addAction(QStringLiteral("新建画布"));
        connect(add, &QAction::triggered, this, [this] {
            if (m_canvas)
                m_canvas->addPage();
        });
        menu.exec(pageListButton->mapToGlobal(QPoint(0, 0)));
    });
    pageTabsLayout->addWidget(pageListButton, 0, Qt::AlignVCenter);
    pageTabsLayout->addWidget(makeStatusSeparator(m_statusPageTabs), 0, Qt::AlignVCenter);

    m_pageTabs = new QTabBar(m_statusPageTabs);
    m_pageTabs->setObjectName(QStringLiteral("PageTabs"));
    m_pageTabs->setDrawBase(false);
    m_pageTabs->setExpanding(false);
    m_pageTabs->setUsesScrollButtons(true);
    m_pageTabs->setFocusPolicy(Qt::NoFocus);
    m_pageTabs->setFixedHeight(26);
    pageTabsLayout->addWidget(m_pageTabs, 0, Qt::AlignVCenter);
    pageTabsLayout->addWidget(makeStatusSeparator(m_statusPageTabs), 0, Qt::AlignVCenter);

    IconButton *addPageButton = new IconButton(m_statusPageTabs);
    addPageButton->setObjectName(QStringLiteral("StatusAddPageButton"));
    addPageButton->setIconName(QStringLiteral("plus"), 15);
    addPageButton->setToolTip(QStringLiteral("新建画布"));
    pageTabsLayout->addWidget(addPageButton, 0, Qt::AlignVCenter);
    statusBar()->addWidget(m_statusPageTabs);

    connect(addPageButton, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->addPage();
    });
    connect(m_pageTabs, &QTabBar::currentChanged, this, [this](int index) {
        if (m_canvas && index >= 0 && index != m_canvas->currentPage())
            m_canvas->setCurrentPage(index);
    });
    m_pageTabs->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_pageTabs, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        if (!m_canvas)
            return;
        const int tab = m_pageTabs->tabAt(pos);
        ContextMenu menu(this);
        QAction *add = menu.addAction(QStringLiteral("新建画布"));
        QAction *duplicate = nullptr;
        QAction *moveLeft = nullptr;
        QAction *moveRight = nullptr;
        QAction *remove = nullptr;
        if (tab >= 0) {
            menu.addSeparator();
            duplicate = menu.addAction(QStringLiteral("复制画布"));
            moveLeft = menu.addAction(QStringLiteral("左移"));
            moveLeft->setEnabled(tab > 0);
            moveRight = menu.addAction(QStringLiteral("右移"));
            moveRight->setEnabled(tab < m_canvas->pageCount() - 1);
            remove = menu.addAction(QStringLiteral("删除画布"));
            remove->setEnabled(m_canvas->pageCount() > 1);
        }
        QAction *chosen = menu.exec(m_pageTabs->mapToGlobal(pos));
        if (!chosen)
            return;
        if (chosen == add)
            m_canvas->addPage();
        else if (chosen == duplicate) {
            m_canvas->setCurrentPage(tab);
            m_canvas->duplicateCurrentPage();
        } else if (chosen == moveLeft)
            m_canvas->movePage(tab, tab - 1);
        else if (chosen == moveRight)
            m_canvas->movePage(tab, tab + 1);
        else if (chosen == remove)
            m_canvas->removePage(tab);
    });

    m_hintLabel = new QLabel(this);
    m_hintLabel->setObjectName(QStringLiteral("Hint"));
    m_hintLabel->setStyleSheet(QStringLiteral("color: #3668D8; font-size: 12px;"));
    m_hintLabel->hide();
    statusBar()->addWidget(m_hintLabel, 1);

    m_hintTimer = new QTimer(this);
    m_hintTimer->setSingleShot(true);
    m_hintTimer->setInterval(2600);
    connect(m_hintTimer, &QTimer::timeout, m_hintLabel, &QWidget::hide);

    // 状态栏右侧：字数/图形数 + 适应窗口 + 缩放控件
    auto *rightBox = new QWidget(this);
    auto *rightLayout = new QHBoxLayout(rightBox);
    rightLayout->setContentsMargins(0, 0, 14, 0);
    rightLayout->setSpacing(8);

    m_statChars = new QLabel(QStringLiteral("字数: 0"), rightBox);
    m_statChars->setObjectName(QStringLiteral("Stat"));
    m_statShapes = new QLabel(QStringLiteral("图形数: 0"), rightBox);
    m_statShapes->setObjectName(QStringLiteral("Stat"));
    rightLayout->addWidget(m_statChars, 0, Qt::AlignVCenter);
    rightLayout->addSpacing(8);
    rightLayout->addWidget(m_statShapes, 0, Qt::AlignVCenter);
    rightLayout->addSpacing(8);

    IconButton *fitButton = new IconButton(rightBox);
    fitButton->setObjectName(QStringLiteral("StatusFitButton"));
    fitButton->setIconName(QStringLiteral("fit"), 16);
    fitButton->setToolTip(QStringLiteral("适应窗口"));
    connect(fitButton, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->fitToWindow();
    });
    rightLayout->addWidget(fitButton, 0, Qt::AlignVCenter);
    rightLayout->addWidget(makeStatusSeparator(rightBox), 0, Qt::AlignVCenter);

    auto *zoomBox = new QWidget(rightBox);
    auto *zoomLayout = new QHBoxLayout(zoomBox);
    zoomLayout->setContentsMargins(0, 0, 0, 0);
    zoomLayout->setSpacing(4);

    auto *minus = new IconButton(zoomBox);
    minus->setObjectName(QStringLiteral("StatusZoomOutButton"));
    minus->setIconName(QStringLiteral("minus"), 14);
    minus->setToolTip(QStringLiteral("缩小"));
    minus->setFixedSize(26, 26);

    auto *plus = new IconButton(zoomBox);
    plus->setObjectName(QStringLiteral("StatusZoomInButton"));
    plus->setIconName(QStringLiteral("plus"), 14);
    plus->setToolTip(QStringLiteral("放大"));
    plus->setFixedSize(26, 26);

    m_zoomSlider = new QSlider(Qt::Horizontal, zoomBox);
    m_zoomSlider->setRange(10, 400);
    m_zoomSlider->setFixedWidth(140);
    m_zoomSlider->setValue(100);

    m_zoomLabel = new QLabel(QStringLiteral("100%"), zoomBox);
    m_zoomLabel->setObjectName(QStringLiteral("ZoomValue"));
    m_zoomLabel->setFixedWidth(44);
    m_zoomLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    zoomLayout->addWidget(minus, 0, Qt::AlignVCenter);
    zoomLayout->addWidget(m_zoomSlider, 0, Qt::AlignVCenter);
    zoomLayout->addWidget(plus, 0, Qt::AlignVCenter);
    zoomLayout->addWidget(m_zoomLabel, 0, Qt::AlignVCenter);
    rightLayout->addWidget(zoomBox, 0, Qt::AlignVCenter);

    statusBar()->addPermanentWidget(rightBox);
    m_statusZoomBox = rightBox;

    connect(minus, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->zoomOut();
    });
    connect(plus, &IconButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->zoomIn();
    });
    connect(m_zoomSlider, &QSlider::valueChanged, this, [this](int value) {
        if (m_canvas)
            m_canvas->setZoom(value / 100.0, QPointF(m_canvas->viewport()->rect().center()));
    });
}

// ---------------------------------------------------------------- 通用

void MainWindow::choosePageBackground()
{
    bool transparent = false;
    const QColor c = ColorPickerDialog::getColor(
        this, QStringLiteral("页面背景颜色"), m_canvas->pageBackground(), true, &transparent,
        m_settingsController);
    if (transparent)
        m_canvas->setPageBackground(QColor(0, 0, 0, 0));
    else if (c.isValid())
        m_canvas->setPageBackground(c);
}

void MainWindow::applyPagePreset(const QSizeF &size)
{
    m_canvas->setPageSize(size);
    m_canvas->fitToWindow();
    showTodo(QStringLiteral("页面大小：%1 × %2 px")
                 .arg(int(size.width()))
                 .arg(int(size.height())));
}

void MainWindow::promptCustomPageSize()
{
    if (!m_canvas)
        return;
    const QSizeF current = m_canvas->pageSize();
    Dialog dialog(this);
    dialog.setTitle(QStringLiteral("自定义页面大小"));
    dialog.setMinimumWidth(360);
    auto *form = new QFormLayout;
    form->setContentsMargins(0, 0, 0, 0);
    form->setSpacing(10);
    auto *widthSpin = new QDoubleSpinBox(&dialog);
    widthSpin->setRange(100, 10000);
    widthSpin->setDecimals(0);
    widthSpin->setValue(current.width());
    auto *heightSpin = new QDoubleSpinBox(&dialog);
    heightSpin->setRange(100, 10000);
    heightSpin->setDecimals(0);
    heightSpin->setValue(current.height());
    form->addRow(QStringLiteral("宽（px）"), widthSpin);
    form->addRow(QStringLiteral("高（px）"), heightSpin);
    dialog.contentLayout()->addLayout(form);
    dialog.addButton(QStringLiteral("取消"), Dialog::ButtonRole::Secondary);
    dialog.addButton(QStringLiteral("确定"), Dialog::ButtonRole::Primary);
    if (dialog.exec() != QDialog::Accepted)
        return;
    m_canvas->setPageSize(QSizeF(widthSpin->value(), heightSpin->value()));
    m_canvas->fitToWindow();
    // 同步下拉框：自定义时如果恰好等于预设则切到预设，否则保持自定义
    if (m_pageSizeCombo) {
        const QSignalBlocker blocker(m_pageSizeCombo);
        int presetIndex = 0;
        for (int i = 1; i < m_pageSizeCombo->count(); ++i) {
            if (m_pageSizeCombo->itemData(i).toSizeF() == QSizeF(widthSpin->value(), heightSpin->value())) {
                presetIndex = i;
                break;
            }
        }
        m_pageSizeCombo->setCurrentIndex(presetIndex);
    }
}

void MainWindow::swapPageOrientation()
{
    if (!m_canvas)
        return;
    QSizeF size = m_canvas->pageSize();
    std::swap(size.rwidth(), size.rheight());
    m_canvas->setPageSize(size);
    m_canvas->fitToWindow();
    showTodo(QStringLiteral("已切换为%1").arg(size.width() >= size.height()
                                                 ? QStringLiteral("横向")
                                                 : QStringLiteral("纵向")));
}

void MainWindow::updatePropertyControlStates(int selectionCount)
{
    const bool hasSelection = selectionCount > 0;
    for (QWidget *widget : m_propertyControls) {
        if (widget)
            widget->setEnabled(hasSelection);
    }
    // 连接线专属控件仅在选中连接线时可用；同步路径类型下拉框
    if (m_canvas && m_canvas->selectedConnector() && m_connectorRouteDropdown) {
        const int route = std::clamp(m_canvas->selectedConnector()->route, 0, 2);
        if (m_connectorRouteDropdown->currentIndex() != route) {
            const QSignalBlocker blocker(m_connectorRouteDropdown);
            m_connectorRouteDropdown->setCurrentIndex(route);
        }
    }
}

void MainWindow::setRibbonVisible(bool visible, bool persist)
{
    if (m_ribbonHolder)
        m_ribbonHolder->setVisible(visible);
    if (persist) {
        m_settingsController->setRibbonVisible(visible);
    }
    QTimer::singleShot(0, this, &MainWindow::updateRibbonArrows);
}

void MainWindow::setGridVisible(bool on)
{
    if (m_canvas)
        m_canvas->setGridVisible(on);
    if (m_ribbonGridButton && m_ribbonGridButton->isChecked() != on) {
        const QSignalBlocker blocker(m_ribbonGridButton);
        m_ribbonGridButton->setChecked(on);
    }
    if (m_railGridButton && m_railGridButton->isChecked() != on) {
        const QSignalBlocker blocker(m_railGridButton);
        m_railGridButton->setChecked(on);
    }
}

void MainWindow::togglePropertyDock()
{
    const bool show = m_propertyButton && m_propertyButton->isChecked();
    setPropertyDrawerOpen(show, true);
}

void MainWindow::syncZoomUi(double zoom)
{
    const int percent = int(std::lround(zoom * 100.0));
    if (m_zoomLabel)
        m_zoomLabel->setText(QStringLiteral("%1%").arg(percent));

    if (m_zoomSlider && m_zoomSlider->value() != percent) {
        const QSignalBlocker blocker(m_zoomSlider);
        m_zoomSlider->setValue(percent);
    }

    if (m_zoomCombo)
        m_zoomCombo->setToolTip(QStringLiteral("缩放：%1%").arg(percent));
}

void MainWindow::updateWindowTitle()
{
    if (m_activeTab >= 0 && m_activeTab < m_tabEntries.size()
        && m_tabEntries.at(m_activeTab).type == TabEntry::Type::Home) {
        setWindowTitle(QStringLiteral("首页 - 流程图"));
        return;
    }
    const QString path = m_canvas ? m_canvas->filePath() : QString();
    const QString name = path.isEmpty() ? QStringLiteral("未命名") : QFileInfo(path).fileName();
    const QString dirty = (m_canvas && m_canvas->isModified()) ? QStringLiteral(" *") : QString();
    setWindowTitle(QStringLiteral("%1%2 - 流程图").arg(name, dirty));
}

void MainWindow::syncTextUi()
{
    ShapeItem *shape = m_canvas ? m_canvas->singleSelectedShape() : nullptr;
    if (!shape)
        return;

    const ShapeStyle &style = shape->style;

    if (m_fontCombo) {
        QString fam = style.textFont.family();
        int idx = m_fontCombo->findText(fam);
        if (idx < 0 && (fam == QStringLiteral("Microsoft YaHei UI")
                        || fam == QStringLiteral("Microsoft YaHei"))) {
            idx = m_fontCombo->findText(QStringLiteral("微软雅黑"));
        }
        if (idx >= 0) {
            const QSignalBlocker blocker(m_fontCombo);
            m_fontCombo->setCurrentIndex(idx);
        }
    }
    if (m_sizeCombo) {
        const int px = style.textFont.pixelSize() > 0 ? style.textFont.pixelSize()
                                                      : style.textSize;
        const int idx = m_sizeCombo->findText(QStringLiteral("%1px").arg(px));
        if (idx >= 0) {
            const QSignalBlocker blocker(m_sizeCombo);
            m_sizeCombo->setCurrentIndex(idx);
        }
    }
    if (m_boldButton) {
        const QSignalBlocker blocker(m_boldButton);
        m_boldButton->setChecked(style.textFont.bold());
    }
    if (m_italicButton) {
        const QSignalBlocker blocker(m_italicButton);
        m_italicButton->setChecked(style.textFont.italic());
    }
    if (m_underlineButton) {
        const QSignalBlocker blocker(m_underlineButton);
        m_underlineButton->setChecked(style.textFont.underline());
    }
    if (m_alignDropdown) {
        const int align = style.textAlign & Qt::AlignHorizontal_Mask;
        int idx = 1;
        if (align == Qt::AlignLeft)
            idx = 0;
        else if (align == Qt::AlignRight)
            idx = 2;
        const QSignalBlocker blocker(m_alignDropdown);
        m_alignDropdown->setCurrentIndex(idx);
    }
}
