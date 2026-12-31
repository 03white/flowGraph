#include "MainWindowCommon.h"

void MainWindow::promptAiGenerateFlowchart()
{
    // 文档视图下点击顶部 AI 页签按钮：从画布右侧弹出 AI 对话框抽屉
    if (!m_canvas) {
        newBlankDocument();
        if (!m_canvas)
            return;
    }
    setAiDrawerOpen(true, true);
}

void MainWindow::insertAiFlowchart(const QString &sourceText)
{
    flowchart::Spec spec;
    QString error;
    if (!flowchart::parseSpec(sourceText, &spec, &error)) {
        Dialog::warning(this, QStringLiteral("无法插入流程图"),
                        error.isEmpty() ? QStringLiteral("未找到可用的流程图数据") : error);
        return;
    }
    // 若当前处于文档画布（从右侧 AI 抽屉插入）则直接插入当前页，否则（首页 AI 面板）新建文档标签
    Canvas *canvas = m_canvas;
    bool createdNewTab = false;
    if (!canvas) {
        canvas = createDocumentTab(true);
        createdNewTab = true;
    }
    if (!canvas)
        return;
    if (!canvas->insertFlowchart(spec, &error)) {
        if (createdNewTab) {
            const int index = indexOfCanvas(canvas);
            if (index >= 0) {
                activateTab(index);
                closeTabAt(index);
            }
        }
        Dialog::warning(this, QStringLiteral("无法插入流程图"),
                        error.isEmpty() ? QStringLiteral("插入流程图失败") : error);
        return;
    }
    canvas->fitToWindow();
    updateTabLabel(canvas);
    updateWindowTitle();
    showTodo(QStringLiteral("AI 流程图已生成：%1 个节点").arg(spec.nodes.size()));
}

void MainWindow::applyAiDrawingToCurrentCanvas(const QString &sourceText)
{
    if (!m_canvas) {
        showTodo(QStringLiteral("当前没有打开的文档画布"));
        return;
    }
    aiactions::Plan plan;
    QString error;
    if (aiactions::parsePlan(sourceText, &plan, &error)) {
        // 破坏性操作（清空画布 / 删除已有图元）执行前二次确认，避免模型输出误删已有内容
        const aiactions::Destruction risk = m_canvas->assessAiDestruction(plan);
        if (risk.destructive()) {
            QStringList parts;
            if (risk.clearsCanvas)
                parts << QStringLiteral("清空当前画布的全部内容");
            if (risk.deletedShapes > 0)
                parts << QStringLiteral("删除 %1 个已有图形（其关联连线一并删除）").arg(risk.deletedShapes);
            if (risk.deletedConnectors > 0)
                parts << QStringLiteral("删除 %1 条已有连线").arg(risk.deletedConnectors);
            const QString message =
                QStringLiteral("AI 请求执行以下破坏性操作：\n\n• %1\n\n是否继续执行？（执行后仍可用 Ctrl+Z 撤销）")
                    .arg(parts.join(QStringLiteral("\n• ")));
            if (!Dialog::confirm(this, QStringLiteral("确认 AI 画布操作"), message,
                                 QStringLiteral("继续执行"), QStringLiteral("取消"))) {
                showTodo(QStringLiteral("已取消 AI 画布操作"));
                return;
            }
        }
        bool structural = false;
        for (const aiactions::Action &action : plan.actions) {
            if (action.op == aiactions::Op::AddShape || action.op == aiactions::Op::AddConnector
                || action.op == aiactions::Op::Clear) {
                structural = true;
                break;
            }
        }
        if (!m_canvas->applyAiActions(plan, &error, true)) {
            showTodo(QStringLiteral("AI 画布指令失败：%1")
                         .arg(error.isEmpty() ? QStringLiteral("无法执行") : error.left(48)));
            return;
        }
        if (structural) {
            m_canvas->fitToWindow();
            updateTabLabel(m_canvas);
            updateWindowTitle();
        }
        showTodo(QStringLiteral("AI 已更新当前画布：%1 项操作").arg(plan.actions.size()));
        return;
    }
    flowchart::Spec spec;
    if (flowchart::parseSpec(sourceText, &spec, &error)) {
        if (!m_canvas->insertFlowchart(spec, &error, true)) {
            showTodo(QStringLiteral("AI 流程图失败：%1")
                         .arg(error.isEmpty() ? QStringLiteral("无法插入") : error.left(48)));
            return;
        }
        m_canvas->fitToWindow();
        updateTabLabel(m_canvas);
        updateWindowTitle();
        showTodo(QStringLiteral("AI 流程图已生成：%1 个节点").arg(spec.nodes.size()));
    }
    // 模型只是回答问题、没有可执行 JSON 时不改动画布
}

void MainWindow::addRecentFile(const QString &path)
{
    if (path.isEmpty())
        return;
    m_settingsController->addRecentFile(path);
}

void MainWindow::showRecentMenu()
{
    const QStringList files = m_settingsController->recentFiles();
    ContextMenu menu(this);
    if (files.isEmpty()) {
        QAction *empty = menu.addAction(QStringLiteral("暂无最近打开的文件"));
        empty->setEnabled(false);
    }
    for (const QString &path : files) {
        QAction *action = menu.addAction(QFileInfo(path).fileName() + QStringLiteral("  —  ") + path);
        connect(action, &QAction::triggered, this, [this, path] {
            if (!QFile::exists(path)) {
                Dialog::warning(this, QStringLiteral("打开失败"),
                                QStringLiteral("文件不存在：%1").arg(path));
                return;
            }
            openFile(path);
        });
    }
    menu.exec(QCursor::pos());
}

void MainWindow::showTemplateMenu()
{
    ContextMenu menu(this);
    QAction *flow = menu.addAction(QStringLiteral("基本业务流程图"));
    QAction *approval = menu.addAction(QStringLiteral("审批流"));
    QAction *arch = menu.addAction(QStringLiteral("系统架构图"));
    menu.addSeparator();
    QAction *saveTemplate = menu.addAction(QStringLiteral("将当前页保存为模板…"));

    // 用户自定义模板
    const QString customDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                              + QStringLiteral("/templates");
    const QStringList customFiles = QDir(customDir).entryList(
        {QStringLiteral("*.fgpage.json")}, QDir::Files, QDir::Name);
    QHash<QAction *, QString> customActions;
    if (!customFiles.isEmpty()) {
        menu.addSeparator();
        for (const QString &fileName : customFiles) {
            const QString name = fileName.left(fileName.size() - QStringLiteral(".fgpage.json").size());
            QAction *action = menu.addAction(QStringLiteral("模板：") + name);
            customActions.insert(action, customDir + QLatin1Char('/') + fileName);
        }
    }

    QAction *chosen = menu.exec(QCursor::pos());
    if (chosen == flow)
        applyBuiltinTemplate(0);
    else if (chosen == approval)
        applyBuiltinTemplate(1);
    else if (chosen == arch)
        applyBuiltinTemplate(2);
    else if (customActions.contains(chosen)) {
        loadTemplateFileInNewTab(customActions.value(chosen));
    } else if (chosen == saveTemplate) {
        if (!m_canvas)
            return;
        bool nameOk = false;
        const QString name = Dialog::inputText(this, QStringLiteral("保存为模板"),
                                               QStringLiteral("模板名称："),
                                               QStringLiteral("我的模板"), &nameOk);
        if (!nameOk || name.trimmed().isEmpty())
            return;
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                            + QStringLiteral("/templates");
        QDir().mkpath(dir);
        const QString path = dir + QLatin1Char('/') + name.trimmed() + QStringLiteral(".fgpage.json");
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly)) {
            Dialog::warning(this, QStringLiteral("保存失败"), QStringLiteral("无法写入模板文件"));
            return;
        }
        file.write(QJsonDocument(DocumentIO::pageToJson(m_canvas->page())).toJson());
        file.close();
        showTodo(QStringLiteral("已保存模板「%1」").arg(name.trimmed()));
    }
}

void MainWindow::applyBuiltinTemplate(int index)
{
    if (!createDocumentTab(true))
        return;
    auto add = [this](shapes::Kind kind, const QRectF &rect, const QString &text) {
        ShapeItem *item = m_canvas->addShape(kind, rect, false);
        if (!text.isEmpty())
            item->setText(text);
        return item;
    };
    if (index == 0) {
        ShapeItem *start = add(shapes::Kind::RoundRect, QRectF(360, 100, 220, 70),
                               QStringLiteral("开始"));
        ShapeItem *step1 = add(shapes::Kind::Rect, QRectF(360, 240, 220, 80),
                               QStringLiteral("业务处理"));
        ShapeItem *decision = add(shapes::Kind::Diamond, QRectF(360, 390, 220, 130),
                                  QStringLiteral("是否通过？"));
        ShapeItem *step2 = add(shapes::Kind::Rect, QRectF(360, 590, 220, 80),
                               QStringLiteral("归档输出"));
        ShapeItem *end = add(shapes::Kind::RoundRect, QRectF(360, 740, 220, 70),
                             QStringLiteral("结束"));
        m_canvas->addConnectorBetween(start, 2, step1, 0, false);
        m_canvas->addConnectorBetween(step1, 2, decision, 0, false);
        m_canvas->addConnectorBetween(decision, 2, step2, 0, false);
        m_canvas->addConnectorBetween(step2, 2, end, 0, false);
    } else if (index == 1) {
        ShapeItem *start = add(shapes::Kind::RoundRect, QRectF(360, 100, 220, 70),
                               QStringLiteral("发起申请"));
        ShapeItem *review = add(shapes::Kind::Rect, QRectF(360, 240, 220, 80),
                                QStringLiteral("主管审批"));
        ShapeItem *decision = add(shapes::Kind::Diamond, QRectF(360, 390, 220, 130),
                                  QStringLiteral("审批通过？"));
        ShapeItem *reject = add(shapes::Kind::Rect, QRectF(660, 415, 200, 80),
                                QStringLiteral("退回修改"));
        ShapeItem *finish = add(shapes::Kind::RoundRect, QRectF(360, 620, 220, 70),
                                QStringLiteral("备案完成"));
        m_canvas->addConnectorBetween(start, 2, review, 0, false);
        m_canvas->addConnectorBetween(review, 2, decision, 0, false);
        Connector *yes = m_canvas->addConnectorBetween(decision, 2, finish, 0, false);
        yes->label = QStringLiteral("通过");
        Connector *no = m_canvas->addConnectorBetween(decision, 1, reject, 3, false);
        no->label = QStringLiteral("驳回");
        no->route = int(RouteStyle::Orthogonal);
        Connector *back = m_canvas->addConnectorBetween(reject, 0, review, 1, false);
        back->route = int(RouteStyle::Orthogonal);
    } else {
        ShapeItem *client = add(shapes::Kind::Rect, QRectF(120, 300, 180, 90),
                                QStringLiteral("客户端"));
        ShapeItem *gateway = add(shapes::Kind::Rect, QRectF(400, 300, 180, 90),
                                 QStringLiteral("API 网关"));
        ShapeItem *svc1 = add(shapes::Kind::Rect, QRectF(700, 200, 200, 90),
                              QStringLiteral("业务服务"));
        ShapeItem *svc2 = add(shapes::Kind::Rect, QRectF(700, 400, 200, 90),
                              QStringLiteral("用户服务"));
        ShapeItem *db = add(shapes::Kind::Cylinder, QRectF(760, 620, 160, 110),
                            QStringLiteral("数据库"));
        m_canvas->addConnectorBetween(client, 1, gateway, 3, false);
        Connector *c1 = m_canvas->addConnectorBetween(gateway, 1, svc1, 3, false);
        c1->route = int(RouteStyle::Orthogonal);
        Connector *c2 = m_canvas->addConnectorBetween(gateway, 1, svc2, 3, false);
        c2->route = int(RouteStyle::Orthogonal);
        Connector *c3 = m_canvas->addConnectorBetween(svc2, 2, db, 0, false);
        c3->route = int(RouteStyle::Curve);
    }
    m_canvas->refreshCounts();
    m_canvas->setModified(true);
    m_canvas->fitToWindow();
    updateTabLabel(m_canvas);
    updateWindowTitle();
}

void MainWindow::doAutosave()
{
    if (!m_canvas || !m_canvas->isModified() || m_autosavePath.isEmpty())
        return;
    const QString dir = QFileInfo(m_autosavePath).absolutePath();
    QDir().mkpath(dir);
    QString error;
    m_documentController->saveDocument(m_canvas->document(), m_autosavePath, &error);
}

void MainWindow::clearAutosave()
{
    if (!m_autosavePath.isEmpty())
        QFile::remove(m_autosavePath);
}

void MainWindow::checkAutosaveRecovery()
{
    if (m_autosavePath.isEmpty() || !QFile::exists(m_autosavePath))
        return;
    const bool restore = Dialog::confirm(
        this, QStringLiteral("恢复未保存的文档"),
        QStringLiteral("检测到上次异常退出时自动保存的文档，是否恢复？"),
        QStringLiteral("恢复"), QStringLiteral("不恢复"));
    if (!restore) {
        clearAutosave();
        return;
    }
    Canvas *canvas = createDocumentTab(true);
    QString error;
    if (canvas && canvas->loadFromFile(m_autosavePath, &error)) {
        canvas->clearFilePath();
        canvas->setModified(true);
        updateTabLabel(canvas);
        updateWindowTitle();
        showTodo(QStringLiteral("已恢复自动保存的文档"));
    }
    clearAutosave();
}
