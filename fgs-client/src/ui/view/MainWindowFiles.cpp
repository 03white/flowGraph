#include "MainWindowCommon.h"

void MainWindow::newDocument()
{
    createDocumentTab(true);
}

void MainWindow::newBlankDocument()
{
    newDocument();
}

void MainWindow::openDocument()
{
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("打开流程图"), QString(),
        QStringLiteral("流程图文件 (*.fg);;SVG 文件 (*.svg);;所有文件 (*)"));
    if (path.isEmpty())
        return;
    loadFileInternal(path);
}

bool MainWindow::openFile(const QString &path)
{
    if (path.isEmpty())
        return false;
    return loadFileInternal(path);
}

bool MainWindow::loadFileInternal(const QString &path)
{
    return openFileInNewTab(path);
}

bool MainWindow::openFileInNewTab(const QString &path)
{
    if (path.isEmpty() || !m_canvasStack || !m_docTabs)
        return false;
    const QString absolute = QFileInfo(path).absoluteFilePath();
    for (int i = 0; i < m_tabEntries.size(); ++i) {
        const TabEntry &entry = m_tabEntries.at(i);
        if (entry.type != TabEntry::Type::Document || !entry.canvas
            || entry.canvas->filePath().isEmpty()) {
            continue;
        }
        if (QFileInfo(entry.canvas->filePath()).absoluteFilePath().compare(
                absolute, Qt::CaseInsensitive) == 0) {
            activateTab(i);
            return true;
        }
    }

    const bool svg = path.endsWith(QStringLiteral(".svg"), Qt::CaseInsensitive);
    Canvas *canvas = createDocumentTab(false);
    if (!canvas)
        return false;
    QString error;
    const bool ok = svg ? canvas->loadFromSvg(path, &error) : canvas->loadFromFile(path, &error);
    if (!ok) {
        Dialog::error(this, QStringLiteral("打开失败"), error);
        const int idx = indexOfCanvas(canvas);
        if (idx >= 0)
            closeTabAt(idx);
        return false;
    }
    if (!svg)
        addRecentFile(path);
    updateTabLabel(canvas);
    const int idx = indexOfCanvas(canvas);
    if (idx >= 0)
        activateTab(idx);
    return true;
}

bool MainWindow::saveDocument()
{
    if (!m_canvas)
        return false;
    if (m_canvas->filePath().isEmpty())
        return saveDocumentAs();

    QString error;
    const QString path = m_canvas->filePath();
    if (!m_documentController->saveDocument(m_canvas->document(), path, &error)) {
        Dialog::error(this, QStringLiteral("保存失败"), error);
        return false;
    }
    m_canvas->setModified(false);
    showTodo(QStringLiteral("已保存到 %1").arg(QFileInfo(path).fileName()));
    updateTabLabel(m_canvas);
    updateWindowTitle();
    return true;
}

bool MainWindow::saveDocumentAs()
{
    if (!m_canvas)
        return false;

    QString path = m_canvas->filePath();
    if (path.isEmpty())
        path = QStringLiteral("未命名.fg");

    path = QFileDialog::getSaveFileName(this, QStringLiteral("保存流程图"), path,
                                        QStringLiteral("流程图文件 (*.fg)"));
    if (path.isEmpty())
        return false;

    QString error;
    if (!m_documentController->saveDocument(m_canvas->document(), path, &error)) {
        Dialog::error(this, QStringLiteral("保存失败"), error);
        return false;
    }
    if (m_canvas->filePath() != path)
        m_canvas->setFilePath(path);
    m_canvas->setModified(false);
    showTodo(QStringLiteral("已保存到 %1").arg(QFileInfo(path).fileName()));
    addRecentFile(path);
    clearAutosave();
    updateTabLabel(m_canvas);
    updateWindowTitle();
    return true;
}

QString MainWindow::suggestedExportPath(const QString &extension) const
{
    const QString path = m_canvas ? m_canvas->filePath() : QString();
    return m_documentController->suggestedExportPath(path, extension);
}

void MainWindow::exportPng()
{
    if (!m_canvas)
        return;

    Dialog dialog(this);
    dialog.setTitle(QStringLiteral("导出 PNG"));
    dialog.setMinimumWidth(380);
    auto *form = new QFormLayout;
    form->setContentsMargins(0, 0, 0, 0);
    form->setSpacing(10);

    auto *scaleCombo = new QComboBox(&dialog);
    scaleCombo->addItem(QStringLiteral("1x"), 1);
    scaleCombo->addItem(QStringLiteral("2x"), 2);
    scaleCombo->addItem(QStringLiteral("3x"), 3);
    scaleCombo->setCurrentIndex(1);

    auto *scopeCombo = new QComboBox(&dialog);
    scopeCombo->addItem(QStringLiteral("当前页面"), 0);
    scopeCombo->addItem(QStringLiteral("全部页面（每页一个文件）"), 1);
    scopeCombo->addItem(QStringLiteral("全部页面合并为长图"), 2);
    if (m_canvas->pageCount() <= 1)
        scopeCombo->setEnabled(false);

    auto *backgroundCheck = new QCheckBox(QStringLiteral("包含背景色"), &dialog);
    backgroundCheck->setChecked(true);

    form->addRow(QStringLiteral("倍率"), scaleCombo);
    form->addRow(QStringLiteral("范围"), scopeCombo);
    form->addRow(backgroundCheck);
    dialog.contentLayout()->addLayout(form);
    dialog.addButton(QStringLiteral("取消"), Dialog::ButtonRole::Secondary);
    dialog.addButton(QStringLiteral("确定"), Dialog::ButtonRole::Primary);
    if (dialog.exec() != QDialog::Accepted)
        return;

    const int scope = scopeCombo->currentData().toInt();
    const int scale = scaleCombo->currentData().toInt();
    const bool withBackground = backgroundCheck->isChecked();

    QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出 PNG"), suggestedExportPath(QStringLiteral("png")),
        QStringLiteral("PNG 图片 (*.png)"));
    if (path.isEmpty())
        return;
    if (!path.endsWith(QStringLiteral(".png"), Qt::CaseInsensitive))
        path += QStringLiteral(".png");

    QString error;
    const Document &doc = m_canvas->document();
    if (scope == 0) {
        if (!m_documentController->exportPng(m_canvas->page(), path, scale, withBackground,
                                              &error)) {
            Dialog::error(this, QStringLiteral("导出失败"), error);
            return;
        }
        showTodo(QStringLiteral("已导出 %1").arg(QFileInfo(path).fileName()));
    } else if (scope == 1) {
        int okCount = 0;
        if (!m_documentController->exportPngAllPages(doc, path, scale, withBackground,
                                                      &okCount, &error)) {
            Dialog::error(this, QStringLiteral("导出失败"), error);
            return;
        }
        showTodo(QStringLiteral("已导出 %1 个页面 PNG").arg(okCount));
    } else {
        if (!m_documentController->exportPngLong(doc, path, scale, withBackground, &error)) {
            Dialog::error(this, QStringLiteral("导出失败"), error);
            return;
        }
        showTodo(QStringLiteral("已导出长图 %1").arg(QFileInfo(path).fileName()));
    }
}

void MainWindow::exportPdf()
{
    if (!m_canvas)
        return;

    bool allPages = true;
    if (m_canvas->pageCount() > 1) {
        Dialog dialog(this);
        dialog.setTitle(QStringLiteral("导出 PDF"));
        dialog.setMinimumWidth(380);
        auto *form = new QFormLayout;
        form->setContentsMargins(0, 0, 0, 0);
        form->setSpacing(10);
        auto *scopeCombo = new QComboBox(&dialog);
        scopeCombo->addItem(QStringLiteral("全部页面（每页对应 PDF 一页）"), -1);
        scopeCombo->addItem(QStringLiteral("仅当前页面"), m_canvas->currentPage());
        form->addRow(QStringLiteral("范围"), scopeCombo);
        dialog.contentLayout()->addLayout(form);
        dialog.addButton(QStringLiteral("取消"), Dialog::ButtonRole::Secondary);
        dialog.addButton(QStringLiteral("确定"), Dialog::ButtonRole::Primary);
        if (dialog.exec() != QDialog::Accepted)
            return;
        const int pageIndex = scopeCombo->currentData().toInt();
        allPages = pageIndex < 0;
        if (!allPages) {
            const QString path = QFileDialog::getSaveFileName(
                this, QStringLiteral("导出 PDF"), suggestedExportPath(QStringLiteral("pdf")),
                QStringLiteral("PDF 文件 (*.pdf)"));
            if (path.isEmpty())
                return;
            QString error;
            if (!m_documentController->exportPdf(m_canvas->document(), path,
                                                  m_canvas->currentPage(), &error)) {
                Dialog::error(this, QStringLiteral("导出失败"), error);
                return;
            }
            showTodo(QStringLiteral("已导出 %1").arg(QFileInfo(path).fileName()));
            return;
        }
    }

    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出 PDF"), suggestedExportPath(QStringLiteral("pdf")),
        QStringLiteral("PDF 文件 (*.pdf)"));
    if (path.isEmpty())
        return;

    QString error;
    if (!m_documentController->exportPdf(m_canvas->document(), path, -1, &error)) {
        Dialog::error(this, QStringLiteral("导出失败"), error);
        return;
    }
    showTodo(QStringLiteral("已导出 %1").arg(QFileInfo(path).fileName()));
}

void MainWindow::copyAsImage()
{
    if (!m_canvas)
        return;
    const QImage image = m_documentController->renderPageImage(m_canvas->page(), 2, true);
    if (image.isNull()) {
        Dialog::warning(this, QStringLiteral("复制失败"), QStringLiteral("无法生成图片"));
        return;
    }
    QApplication::clipboard()->setImage(image);
    showTodo(QStringLiteral("已复制当前页面为图片"));
}

void MainWindow::exportSvg()
{
    if (!m_canvas)
        return;

    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出 SVG"), suggestedExportPath(QStringLiteral("svg")),
        QStringLiteral("SVG 矢量图 (*.svg)"));
    if (path.isEmpty())
        return;

    QString error;
    if (!m_documentController->exportSvg(m_canvas->page(), path, &error)) {
        Dialog::error(this, QStringLiteral("导出失败"), error);
        return;
    }
    showTodo(QStringLiteral("已导出 %1").arg(QFileInfo(path).fileName()));
}

void MainWindow::exportGif()
{
    if (!m_canvas)
        return;

    Dialog dialog(this);
    dialog.setTitle(QStringLiteral("导出 GIF"));
    dialog.setMinimumWidth(380);
    auto *form = new QFormLayout;
    form->setContentsMargins(0, 0, 0, 0);
    form->setSpacing(10);

    auto *scaleCombo = new QComboBox(&dialog);
    scaleCombo->addItem(QStringLiteral("1x"), 1);
    scaleCombo->addItem(QStringLiteral("2x"), 2);
    scaleCombo->addItem(QStringLiteral("3x"), 3);
    scaleCombo->setCurrentIndex(0);
    form->addRow(QStringLiteral("倍率"), scaleCombo);

    auto *hint = new QLabel(QStringLiteral("导出当前页面 1.8 秒循环动画（30 帧，绿色粒子沿连接线流动）"),
                            &dialog);
    hint->setWordWrap(true);
    form->addRow(hint);
    dialog.contentLayout()->addLayout(form);
    dialog.addButton(QStringLiteral("取消"), Dialog::ButtonRole::Secondary);
    dialog.addButton(QStringLiteral("确定"), Dialog::ButtonRole::Primary);
    if (dialog.exec() != QDialog::Accepted)
        return;

    const int scale = scaleCombo->currentData().toInt();
    QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出 GIF"), suggestedExportPath(QStringLiteral("gif")),
        QStringLiteral("GIF 动图 (*.gif)"));
    if (path.isEmpty())
        return;
    if (!path.endsWith(QStringLiteral(".gif"), Qt::CaseInsensitive))
        path += QStringLiteral(".gif");

    QApplication::setOverrideCursor(Qt::WaitCursor);
    QString error;
    const bool ok = m_documentController->exportGif(m_canvas->page(), path, scale, &error);
    QApplication::restoreOverrideCursor();
    if (!ok) {
        Dialog::error(this, QStringLiteral("导出失败"), error);
        return;
    }
    showTodo(QStringLiteral("已导出 %1").arg(QFileInfo(path).fileName()));
}

bool MainWindow::maybeSave()
{
    return maybeSaveCanvas(m_canvas);
}
