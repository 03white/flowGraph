#include "MainWindowCommon.h"

void MainWindow::setupDocumentTabs()
{
    m_docTabs = new DocumentTabBar(this);
    setTitleBarContent(m_docTabs);

    connect(m_docTabs, &DocumentTabBar::currentChanged, this, [this](int index) {
        if (index >= 0 && index < m_tabEntries.size() && index != m_activeTab)
            activateTab(index);
    });
    connect(m_docTabs, &DocumentTabBar::addRequested, this, &MainWindow::newDocument);
    connect(m_docTabs, &DocumentTabBar::newBlankRequested, this,
            &MainWindow::applyNewBlankPreset);
    connect(m_docTabs, &DocumentTabBar::newTemplateRequested, this,
            [this](int index) { applyBuiltinTemplate(index); });
    connect(m_docTabs, &DocumentTabBar::closeRequested, this, [this](int index) {
        closeTabAt(index);
    });
    connect(m_docTabs, &DocumentTabBar::tabMoveRequested, this, [this](int from, int to) {
        if (from < 0 || to < 0 || from >= m_tabEntries.size() || to >= m_tabEntries.size())
            return;
        m_tabEntries.move(from, to);
        if (m_activeTab == from)
            m_activeTab = to;
        else if (from < m_activeTab && to >= m_activeTab)
            --m_activeTab;
        else if (from > m_activeTab && to <= m_activeTab)
            ++m_activeTab;
    });
    connect(m_docTabs, &DocumentTabBar::contextMenuRequested, this,
            [this](int index, const QPoint &globalPos) {
                showTabContextMenu(index, globalPos);
            });
}

int MainWindow::indexOfCanvas(Canvas *canvas) const
{
    if (!canvas)
        return -1;
    for (int i = 0; i < m_tabEntries.size(); ++i) {
        if (m_tabEntries.at(i).type == TabEntry::Type::Document
            && m_tabEntries.at(i).canvas == canvas) {
            return i;
        }
    }
    return -1;
}

void MainWindow::updateTabLabel(Canvas *canvas)
{
    if (!canvas || !m_docTabs)
        return;
    const int index = indexOfCanvas(canvas);
    if (index < 0)
        return;
    const QString path = canvas->filePath();
    const QString name = path.isEmpty() ? QStringLiteral("未命名") : QFileInfo(path).fileName();
    const QString dirty = canvas->isModified() ? QStringLiteral(" •") : QString();
    m_docTabs->setTabLabel(index, name + dirty, path.isEmpty() ? name : path);
    m_docTabs->setTabIcon(index, QIcon(svgicons::pixmap(QStringLiteral("tab-document"), 15,
                                                        Qt::white)));
}

void MainWindow::attachCanvas(Canvas *canvas)
{
    if (!canvas)
        return;
    connect(canvas, &Canvas::pagesChanged, this, [this, canvas] {
        updateTabLabel(canvas);
        if (canvas == m_canvas)
            refreshPageTabs();
    });
    connect(canvas, &Canvas::currentPageChanged, this, [this, canvas](int index) {
        if (canvas == m_canvas)
            syncCurrentPageTab(index);
    });
    connect(canvas, &Canvas::zoomChanged, this, [this, canvas](double zoom) {
        if (canvas == m_canvas)
            syncZoomUi(zoom);
    });
    connect(canvas, &Canvas::notification, this, [this, canvas](const QString &message) {
        if (canvas == m_canvas)
            showTodo(message);
    });
    connect(canvas, &Canvas::itemCountChanged, this, [this, canvas](int count) {
        if (canvas == m_canvas && m_statShapes)
            m_statShapes->setText(QStringLiteral("图形数: %1").arg(count));
    });
    connect(canvas, &Canvas::modifiedChanged, this, [this, canvas](bool) {
        updateTabLabel(canvas);
        if (canvas == m_canvas)
            updateWindowTitle();
    });
    connect(canvas, &Canvas::filePathChanged, this, [this, canvas](const QString &) {
        updateTabLabel(canvas);
        if (canvas == m_canvas)
            updateWindowTitle();
    });
    connect(canvas, &Canvas::undoAvailable, this, [this, canvas](bool available) {
        if (canvas == m_canvas && m_undoButton)
            m_undoButton->setEnabled(available);
    });
    connect(canvas, &Canvas::redoAvailable, this, [this, canvas](bool available) {
        if (canvas == m_canvas && m_redoButton)
            m_redoButton->setEnabled(available);
    });
    connect(canvas, &Canvas::textCountChanged, this, [this, canvas](int count) {
        if (canvas == m_canvas && m_statChars)
            m_statChars->setText(QStringLiteral("字数: %1").arg(count));
    });
    connect(canvas, &Canvas::selectionChanged, this, [this, canvas](int count) {
        if (canvas != m_canvas)
            return;
        updatePropertyControlStates(count);
        syncTextUi();
        if (count > 0)
            showTodo(QStringLiteral("已选中 %1 个图元").arg(count));
    });
}

Canvas *MainWindow::createDocumentTab(bool activate)
{
    if (!m_canvasStack || !m_docTabs)
        return nullptr;
    auto *canvas = new Canvas(m_canvasStack);
    m_canvasStack->addWidget(canvas);
    attachCanvas(canvas);

    TabEntry entry;
    entry.type = TabEntry::Type::Document;
    entry.canvas = canvas;
    entry.page = canvas;
    const int index = m_tabEntries.size();
    m_tabEntries.append(entry);
    {
        const QSignalBlocker blocker(m_docTabs);
        m_docTabs->addTab(QStringLiteral("未命名"));
    }
    updateTabLabel(canvas);
    if (activate)
        activateTab(index);
    return canvas;
}

void MainWindow::syncActiveTabUi()
{
    if (!m_canvas) {
        if (m_statChars)
            m_statChars->setText(QStringLiteral("字数: 0"));
        if (m_statShapes)
            m_statShapes->setText(QStringLiteral("图形数: 0"));
        if (m_undoButton)
            m_undoButton->setEnabled(false);
        if (m_redoButton)
            m_redoButton->setEnabled(false);
        refreshPageTabs();
        if (m_zoomSlider && m_zoomLabel) {
            const QSignalBlocker blocker(m_zoomSlider);
            m_zoomSlider->setValue(100);
            m_zoomLabel->setText(QStringLiteral("100%"));
        }
        updatePropertyControlStates(0);
        return;
    }
    if (m_statChars)
        m_statChars->setText(QStringLiteral("字数: %1").arg(m_canvas->textCharCount()));
    if (m_statShapes)
        m_statShapes->setText(QStringLiteral("图形数: %1").arg(m_canvas->itemCount()));
    if (m_undoButton)
        m_undoButton->setEnabled(m_canvas->canUndo());
    if (m_redoButton)
        m_redoButton->setEnabled(m_canvas->canRedo());
    refreshPageTabs();
    syncZoomUi(m_canvas->zoom());
    syncTextUi();
    updatePropertyControlStates(m_canvas->selectionCount());
}

void MainWindow::activateTab(int index)
{
    if (index < 0 || index >= m_tabEntries.size())
        return;
    m_activeTab = index;
    const TabEntry entry = m_tabEntries.at(index);
    if (m_docTabs) {
        const QSignalBlocker blocker(m_docTabs);
        m_docTabs->setCurrentIndex(index);
    }
    const bool isHome = entry.type == TabEntry::Type::Home;
    Canvas *previousCanvas = m_canvas;
    m_canvas = isHome ? nullptr : entry.canvas;
    // 循环动画仅作用于当前画布：切走时停止旧画布计时器，切回/新文档时按按钮状态同步
    if (previousCanvas && previousCanvas != m_canvas)
        previousCanvas->setFlowAnimationEnabled(false);
    if (m_canvas)
        m_canvas->setFlowAnimationEnabled(m_railAnimButton && m_railAnimButton->isChecked());
    if (!isHome && m_aiDrawerPanel && m_aiDrawerCanvas != m_canvas) {
        m_aiDrawerCanvas = m_canvas;
        m_aiDrawerPanel->resetCanvasSession();
    }
    if (m_canvasStack && entry.page)
        m_canvasStack->setCurrentWidget(entry.page);
    if (m_propertyPanel)
        m_propertyPanel->setCanvas(m_canvas);

    if (isHome) {
        if (m_propertyDrawer && !m_propertyDrawer->isHidden())
            setPropertyDrawerOpen(false, false);
        if (m_aiDrawerOpen || (m_aiDrawer && !m_aiDrawer->isHidden()))
            setAiDrawerOpen(false, false);
        if (m_homePage)
            m_homePage->refresh();
    }
    if (auto *board = qobject_cast<CanvasBoard *>(m_canvasColumn)) {
        board->setChromeVisible(!isHome);
        if (!isHome)
            positionFloatingTools();
    }

    if (m_topArea)
        m_topArea->setVisible(!isHome);
    if (m_ribbonHolder) {
        m_ribbonHolder->setEnabled(!isHome);
        if (isHome)
            m_ribbonHolder->hide();
        else
            setRibbonVisible(m_settingsController->ribbonVisible(), false);
    }
    if (m_sidebar) {
        m_sidebar->setVisible(!isHome);
        m_sidebar->setEnabled(!isHome);
    }
    if (m_sidebarSplitter) {
        m_sidebarSplitter->setVisible(!isHome);
        m_sidebarSplitter->setEnabled(!isHome);
        if (!isHome)
            QTimer::singleShot(0, this, &MainWindow::positionSidebarSplitter);
    }
    if (m_floatingTools)
        m_floatingTools->setVisible(!isHome);
    if (m_propertyButton)
        m_propertyButton->setEnabled(!isHome);
    if (m_statusPageTabs)
        m_statusPageTabs->setVisible(!isHome);
    if (m_statusZoomBox)
        m_statusZoomBox->setVisible(!isHome);
    if (m_statChars)
        m_statChars->setVisible(!isHome);
    if (m_statShapes)
        m_statShapes->setVisible(!isHome);
    if (statusBar())
        statusBar()->setVisible(!isHome);
    if (m_contentGrid) {
        m_contentGrid->setContentsMargins(isHome ? 0 : 8, 0, isHome ? 0 : 12, 0);
    }

    updateWindowTitle();
    syncActiveTabUi();
    if (m_canvas)
        m_canvas->setFocus();
    else if (m_homePage)
        m_homePage->setFocus();
}

void MainWindow::showHomeTab()
{
    for (int i = 0; i < m_tabEntries.size(); ++i) {
        if (m_tabEntries.at(i).type == TabEntry::Type::Home) {
            activateTab(i);
            return;
        }
    }
    if (!m_homePage && m_canvasStack) {
        m_homePage = new HomePage(m_canvasStack, m_homeAiController, m_settingsController);
        m_canvasStack->addWidget(m_homePage);
        connect(m_homePage, &HomePage::newBlankRequested, this,
                &MainWindow::applyNewBlankPreset);
        connect(m_homePage, &HomePage::openRequested, this, &MainWindow::openDocument);
        connect(m_homePage, &HomePage::recentRequested, this, [this](const QString &path) {
            openFile(path);
        });
        connect(m_homePage, &HomePage::templateRequested, this, [this](int index) {
            applyBuiltinTemplate(index);
        });
        connect(m_homePage, &HomePage::customTemplateRequested, this,
                [this](const QString &path) { loadTemplateFileInNewTab(path); });
        connect(m_homePage, &HomePage::aiFlowchartInsertRequested, this,
                &MainWindow::insertAiFlowchart);
    }
    TabEntry entry;
    entry.type = TabEntry::Type::Home;
    entry.page = m_homePage;
    m_tabEntries.prepend(entry);
    if (m_docTabs) {
        m_docTabs->insertTab(0, QStringLiteral("首页"));
        m_docTabs->setTabClosable(0, false);
        m_docTabs->setTabIcon(0, QIcon(svgicons::pixmap(QStringLiteral("tab-home"), 15,
                                                        Qt::white)));
    }
    if (m_homePage)
        m_homePage->refresh();
    activateTab(0);
}

bool MainWindow::maybeSaveCanvas(Canvas *canvas)
{
    if (!canvas || !canvas->isModified())
        return true;
    const QString path = canvas->filePath();
    const QString name = path.isEmpty() ? QStringLiteral("未命名") : QFileInfo(path).fileName();
    const auto choice = Dialog::askSave(
        this, QStringLiteral("未保存的修改"),
        QStringLiteral("文档「%1」有未保存的修改，是否保存？").arg(name));
    if (choice == Dialog::SaveChoice::Cancel)
        return false;
    if (choice == Dialog::SaveChoice::Discard)
        return true;
    const int index = indexOfCanvas(canvas);
    if (index >= 0 && index != m_activeTab)
        activateTab(index);
    return saveDocument();
}

void MainWindow::closeTabAt(int index)
{
    if (index < 0 || index >= m_tabEntries.size())
        return;
    const TabEntry entry = m_tabEntries.at(index);
    if (entry.type == TabEntry::Type::Document) {
        // 关闭前确认（保存时可能激活该标签，索引不变）
        if (!maybeSaveCanvas(entry.canvas))
            return;
    }
    {
        const QSignalBlocker blocker(m_docTabs);
        m_tabEntries.removeAt(index);
        if (m_docTabs)
            m_docTabs->removeTab(index);
    }
    if (entry.type == TabEntry::Type::Document && entry.canvas) {
        if (entry.canvas == m_canvas) {
            if (m_propertyPanel)
                m_propertyPanel->setCanvas(nullptr);
            m_canvas = nullptr;
        }
        if (m_canvasStack)
            m_canvasStack->removeWidget(entry.canvas);
        entry.canvas->deleteLater();
    }
    if (m_tabEntries.isEmpty()) {
        m_activeTab = -1;
        showHomeTab();
        return;
    }
    if (m_activeTab > index) {
        --m_activeTab;
    } else if (m_activeTab == index || m_activeTab < 0) {
        const int newIndex = std::min(index, int(m_tabEntries.size()) - 1);
        m_activeTab = -1;
        activateTab(newIndex);
        return;
    }
    if (m_docTabs) {
        const QSignalBlocker blocker(m_docTabs);
        m_docTabs->setCurrentIndex(m_activeTab);
    }
    updateWindowTitle();
}

void MainWindow::closeOtherTabs(int index)
{
    if (index < 0 || index >= m_tabEntries.size())
        return;
    QWidget *keepPage = m_tabEntries.at(index).page;
    for (int i = m_tabEntries.size() - 1; i >= 0; --i) {
        if (m_tabEntries.at(i).page == keepPage)
            continue;
        const int before = m_tabEntries.size();
        closeTabAt(i);
        if (m_tabEntries.size() == before)
            break;
    }
}

void MainWindow::closeTabsToRight(int index)
{
    for (int i = m_tabEntries.size() - 1; i > index; --i) {
        const int before = m_tabEntries.size();
        closeTabAt(i);
        if (m_tabEntries.size() == before)
            break;
    }
}

void MainWindow::closeSavedTabs()
{
    for (int i = m_tabEntries.size() - 1; i >= 0; --i) {
        const TabEntry &entry = m_tabEntries.at(i);
        if (entry.type == TabEntry::Type::Document && entry.canvas
            && !entry.canvas->isModified()) {
            closeTabAt(i);
        }
    }
}

void MainWindow::showTabContextMenu(int index, const QPoint &globalPos)
{
    ContextMenu menu(this);

    Canvas *target = nullptr;
    if (index >= 0 && index < m_tabEntries.size()
        && m_tabEntries.at(index).type == TabEntry::Type::Document) {
        target = m_tabEntries.at(index).canvas;
    }
    const bool isDoc = target != nullptr;
    const QString targetPath = isDoc ? target->filePath() : QString();
    const bool hasFile = isDoc && !targetPath.isEmpty();

    QAction *rename = menu.addAction(QStringLiteral("重命名…"));
    QAction *openLocation = menu.addAction(QStringLiteral("打开文件位置"));
    QAction *copyPath = menu.addAction(QStringLiteral("复制文件路径"));
    rename->setEnabled(isDoc);
    openLocation->setEnabled(hasFile);
    copyPath->setEnabled(hasFile);
    menu.addSeparator();

    QAction *save = menu.addAction(QStringLiteral("保存"));
    QAction *saveAs = menu.addAction(QStringLiteral("另存为…"));
    save->setEnabled(isDoc);
    saveAs->setEnabled(isDoc);
    menu.addSeparator();

    QAction *close = menu.addAction(QStringLiteral("关闭"));
    close->setEnabled(index >= 0);
    QAction *closeOthers = menu.addAction(QStringLiteral("关闭其他"));
    closeOthers->setEnabled(index >= 0 && m_tabEntries.size() > 1);
    QAction *closeRight = menu.addAction(QStringLiteral("关闭右侧"));
    closeRight->setEnabled(index >= 0 && index < m_tabEntries.size() - 1);
    QAction *closeSaved = menu.addAction(QStringLiteral("关闭已保存"));
    menu.addSeparator();
    QAction *newTab = menu.addAction(QStringLiteral("新建标签"));
    QAction *home = menu.addAction(QStringLiteral("首页"));

    QAction *chosen = menu.exec(globalPos);
    if (!chosen)
        return;

    if (chosen == rename) {
        if (!target)
            return;
        if (index >= 0 && index != m_activeTab)
            activateTab(index);
        if (!hasFile) {
            // 未保存文档先走另存为，保存后即可对文件重命名
            saveDocumentAs();
            return;
        }
        const QFileInfo info(targetPath);
        bool ok = false;
        QString newName = Dialog::inputText(this, QStringLiteral("重命名文件"),
                                            QStringLiteral("新文件名："),
                                            info.fileName(), &ok);
        if (!ok)
            return;
        newName = newName.trimmed();
        if (newName.isEmpty() || newName == QLatin1String(".")
            || newName == QLatin1String("..")) {
            return;
        }
        if (newName.contains(QLatin1Char('/')) || newName.contains(QLatin1Char('\\'))) {
            Dialog::warning(this, QStringLiteral("重命名失败"),
                            QStringLiteral("文件名不能包含路径分隔符。"));
            return;
        }
        // 保留原扩展名（用户只输入文件主名时自动补全）
        if (!info.suffix().isEmpty() && QFileInfo(newName).suffix().isEmpty())
            newName += QLatin1Char('.') + info.suffix();
        const QString oldPath = info.absoluteFilePath();
        const QString newPath = info.absolutePath() + QLatin1Char('/') + newName;
        if (newPath == oldPath)
            return;
        if (QFile::exists(newPath)) {
            Dialog::warning(this, QStringLiteral("重命名失败"),
                            QStringLiteral("同目录下已存在同名文件：%1").arg(newName));
            return;
        }
        if (!QFile::rename(oldPath, newPath)) {
            Dialog::error(this, QStringLiteral("重命名失败"),
                          QStringLiteral("无法重命名文件，请检查文件权限或是否被占用。"));
            return;
        }
        m_settingsController->renameRecentFile(oldPath, targetPath);
        target->setFilePath(newPath);
        addRecentFile(newPath);
        updateTabLabel(target);
        if (target == m_canvas)
            updateWindowTitle();
        showTodo(QStringLiteral("已重命名为 %1").arg(newName));
        return;
    }

    if (chosen == openLocation) {
        if (!hasFile)
            return;
        if (!QFile::exists(targetPath)) {
            Dialog::warning(this, QStringLiteral("文件不存在"),
                            QStringLiteral("文件已被移动或删除：\n%1").arg(targetPath));
            return;
        }
        revealFileInFileManager(targetPath);
        return;
    }

    if (chosen == copyPath) {
        if (!hasFile)
            return;
        QApplication::clipboard()->setText(targetPath);
        showTodo(QStringLiteral("已复制文件路径"));
        return;
    }

    if (chosen == save || chosen == saveAs) {
        if (index >= 0 && index != m_activeTab)
            activateTab(index);
        if (chosen == save)
            saveDocument();
        else
            saveDocumentAs();
        return;
    }

    if (chosen == close && index >= 0)
        closeTabAt(index);
    else if (chosen == closeOthers)
        closeOtherTabs(index);
    else if (chosen == closeRight)
        closeTabsToRight(index);
    else if (chosen == closeSaved)
        closeSavedTabs();
    else if (chosen == newTab)
        newDocument();
    else if (chosen == home)
        showHomeTab();
}

void MainWindow::applyNewBlankPreset(const QString &preset)
{
    Canvas *canvas = createDocumentTab(true);
    if (!canvas)
        return;
    QSizeF size(1123, 794);
    if (preset == QStringLiteral("A4-portrait"))
        size = QSizeF(794, 1123);
    else if (preset == QStringLiteral("A3-landscape"))
        size = QSizeF(1587, 1123);
    canvas->resetPageSize(size);
    canvas->fitToWindow();
    updateTabLabel(canvas);
}

bool MainWindow::loadTemplateFileInNewTab(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        Dialog::warning(this, QStringLiteral("打开失败"), QStringLiteral("无法读取模板文件"));
        return false;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    Canvas *canvas = createDocumentTab(false);
    if (!canvas)
        return false;
    QString error;
    if (!doc.isObject() || !canvas->loadPageJson(doc.object(), &error)) {
        Dialog::warning(this, QStringLiteral("打开失败"),
                        error.isEmpty() ? QStringLiteral("模板文件损坏") : error);
        const int idx = indexOfCanvas(canvas);
        if (idx >= 0)
            closeTabAt(idx);
        return false;
    }
    canvas->clearFilePath();
    updateTabLabel(canvas);
    const int idx = indexOfCanvas(canvas);
    if (idx >= 0)
        activateTab(idx);
    showTodo(QStringLiteral("已应用模板"));
    return true;
}

void MainWindow::refreshPageTabs()
{
    if (!m_pageTabs)
        return;
    const QSignalBlocker blocker(m_pageTabs);
    while (m_pageTabs->count() > 0)
        m_pageTabs->removeTab(0);
    if (!m_canvas)
        return;
    const int count = m_canvas->pageCount();
    for (int i = 0; i < count; ++i)
        m_pageTabs->addTab(QStringLiteral("画布%1").arg(i + 1));
    m_pageTabs->setCurrentIndex(m_canvas->currentPage());
}

void MainWindow::syncCurrentPageTab(int index)
{
    if (!m_pageTabs || index < 0 || index >= m_pageTabs->count())
        return;
    if (m_pageTabs->currentIndex() == index)
        return;
    const QSignalBlocker blocker(m_pageTabs);
    m_pageTabs->setCurrentIndex(index);
}

void MainWindow::renamePageAt(int index)
{
    if (!m_canvas || index < 0 || index >= m_canvas->pageCount())
        return;
    bool ok = false;
    const QString name = Dialog::inputText(this, QStringLiteral("重命名页面"),
                                           QStringLiteral("页面名称："),
                                           m_canvas->pageName(index), &ok);
    if (ok && !name.trimmed().isEmpty())
        m_canvas->renamePage(index, name);
}
