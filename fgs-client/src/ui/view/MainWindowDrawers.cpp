#include "MainWindowCommon.h"

void MainWindow::ensureRightDrawerAnimation()
{
    if (m_rightDrawerAnim)
        return;
    m_rightDrawerAnim = new QVariantAnimation(this);
    m_rightDrawerAnim->setStartValue(0.0);
    m_rightDrawerAnim->setEndValue(1.0);
    connect(m_rightDrawerAnim, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &value) {
                const qreal t = value.toReal();
                const int startTotal = m_drawerStartPropW + m_drawerStartAiW;
                const int targetTotal = m_drawerTargetPropW + m_drawerTargetAiW;
                const int totalW = int(std::lround(startTotal + (targetTotal - startTotal) * t));

                int propW = 0;
                int aiW = 0;
                const bool switching = (m_drawerStartPropW > 0 && m_drawerTargetAiW > 0)
                                       || (m_drawerStartAiW > 0 && m_drawerTargetPropW > 0);
                if (switching) {
                    // 属性面板 ↔ AI 对话框同帧联动切换：保持右侧总宽度单调平滑过渡（240 ↔ 320），
                    // 画布边界零回弹、零 1px 抖动，同时完成双抽屉滑入/滑出
                    aiW = std::clamp(
                        int(std::lround(m_drawerStartAiW
                                        + (m_drawerTargetAiW - m_drawerStartAiW) * t)),
                        0, totalW);
                    propW = std::clamp(totalW - aiW, 0, kPropertyCardWidth);
                    aiW = std::clamp(totalW - propW, 0, kAiCardWidth);
                } else {
                    propW = std::clamp(
                        int(std::lround(m_drawerStartPropW
                                        + (m_drawerTargetPropW - m_drawerStartPropW) * t)),
                        0, kPropertyCardWidth);
                    aiW = std::clamp(
                        int(std::lround(m_drawerStartAiW
                                        + (m_drawerTargetAiW - m_drawerStartAiW) * t)),
                        0, kAiCardWidth);
                }
                applyRightDrawerWidths(propW, aiW, false);
            });
    connect(m_rightDrawerAnim, &QVariantAnimation::finished, this, [this] {
        applyRightDrawerWidths(m_drawerTargetPropW, m_drawerTargetAiW, true);
        positionFloatingTools();
        if (m_aiDrawerOpen && m_aiDrawerPanel)
            m_aiDrawerPanel->focusInput();
    });
}

void MainWindow::applyRightDrawerWidths(int propW, int aiW, bool finished)
{
    if (m_propertyDrawer) {
        m_drawerWidth = propW;
        if (propW > 0) {
            if (m_propertyDrawer->isHidden())
                m_propertyDrawer->show();
            if (m_propertyDrawer->width() != propW || m_propertyDrawer->maximumWidth() != propW)
                m_propertyDrawer->setFixedWidth(propW);
            positionDrawerCard();
        } else {
            if (m_propertyDrawer->width() != 0 || m_propertyDrawer->maximumWidth() != 0)
                m_propertyDrawer->setFixedWidth(0);
            if (finished)
                m_propertyDrawer->hide();
        }
    }
    if (m_aiDrawer) {
        m_aiDrawerWidth = aiW;
        if (aiW > 0) {
            if (m_aiDrawer->isHidden()) {
                m_aiDrawer->show();
                m_aiDrawer->raise();
            }
            if (m_aiDrawer->width() != aiW || m_aiDrawer->maximumWidth() != aiW)
                m_aiDrawer->setFixedWidth(aiW);
            positionAiDrawerCard();
        } else {
            if (m_aiDrawer->width() != 0 || m_aiDrawer->maximumWidth() != 0)
                m_aiDrawer->setFixedWidth(0);
            if (finished)
                m_aiDrawer->hide();
        }
    }
}

void MainWindow::transitionRightDrawers(bool propertyOpen, bool aiOpen, bool animate)
{
    if (propertyOpen && aiOpen)
        propertyOpen = false;

    m_propertyDrawerOpen = propertyOpen;
    m_aiDrawerOpen = aiOpen;

    if (m_propertyButton && m_propertyButton->isChecked() != propertyOpen) {
        const QSignalBlocker blocker(m_propertyButton);
        m_propertyButton->setChecked(propertyOpen);
    }

    const int targetPropW = (propertyOpen && m_propertyDrawer) ? kPropertyCardWidth : 0;
    const int targetAiW = (aiOpen && m_aiDrawer) ? kAiCardWidth : 0;

    if (m_rightDrawerAnim)
        m_rightDrawerAnim->stop();

    if (aiOpen && m_aiDrawerPanel)
        m_aiDrawerPanel->reloadHistory();

    if (!animate) {
        m_drawerStartPropW = targetPropW;
        m_drawerTargetPropW = targetPropW;
        m_drawerStartAiW = targetAiW;
        m_drawerTargetAiW = targetAiW;
        applyRightDrawerWidths(targetPropW, targetAiW, true);
        if (aiOpen && m_aiDrawerPanel)
            m_aiDrawerPanel->focusInput();
        positionFloatingTools();
        return;
    }

    if (m_drawerWidth == targetPropW && m_aiDrawerWidth == targetAiW) {
        applyRightDrawerWidths(targetPropW, targetAiW, true);
        if (aiOpen && m_aiDrawerPanel)
            m_aiDrawerPanel->focusInput();
        return;
    }

    ensureRightDrawerAnimation();
    m_drawerStartPropW = m_drawerWidth;
    m_drawerTargetPropW = targetPropW;
    m_drawerStartAiW = m_aiDrawerWidth;
    m_drawerTargetAiW = targetAiW;

    if (m_propertyDrawer && (m_drawerStartPropW > 0 || m_drawerTargetPropW > 0)) {
        m_propertyDrawer->setFixedWidth(m_drawerStartPropW);
        m_propertyDrawer->show();
        positionDrawerCard();
    }
    if (m_aiDrawer && (m_drawerStartAiW > 0 || m_drawerTargetAiW > 0)) {
        m_aiDrawer->setFixedWidth(m_drawerStartAiW);
        m_aiDrawer->show();
        m_aiDrawer->raise();
        positionAiDrawerCard();
    }

    const bool switching = (m_drawerStartPropW > 0 && m_drawerTargetAiW > 0)
                           || (m_drawerStartAiW > 0 && m_drawerTargetPropW > 0);
    QEasingCurve curve(QEasingCurve::BezierSpline);
    if (switching)
        curve.addCubicBezierSegment(QPointF(0.25, 0.90), QPointF(0.30, 1.0), QPointF(1.0, 1.0));
    else
        curve.addCubicBezierSegment(QPointF(0.22, 1.0), QPointF(0.36, 1.0), QPointF(1.0, 1.0));

    m_rightDrawerAnim->setDuration(switching ? 260 : 240);
    m_rightDrawerAnim->setEasingCurve(curve);
    m_rightDrawerAnim->setStartValue(0.0);
    m_rightDrawerAnim->setEndValue(1.0);
    m_rightDrawerAnim->start();
}

void MainWindow::buildPropertyDock()
{
    // 属性面板作为右侧抽屉内容的固定宽卡片，由 m_propertyDrawer 裁剪滑出
    auto *card = new Card(m_propertyDrawer ? m_propertyDrawer : this);
    card->setFillColor(QColor(0xF5, 0xF5, 0xF5));
    card->setRadius(6);
    card->setFixedWidth(kPropertyCardWidth);
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(0, 4, 0, 4);
    layout->setSpacing(0);

    auto *titleRow = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("属性"), card);
    title->setStyleSheet(QStringLiteral(
        "color:#1F2329;font-size:12px;font-weight:600;padding:4px 14px;"));
    titleRow->addWidget(title);
    titleRow->addStretch(1);
    layout->addLayout(titleRow);

    m_propertyPanel = new PropertyPanel(m_canvas, card, m_settingsController);
    layout->addWidget(m_propertyPanel, 1);
    m_propertyPanelCard = card;

    ensureRightDrawerAnimation();

    if (m_propertyDrawer) {
        m_propertyDrawer->show();
        positionDrawerCard();
    }
    // 默认收起，画布右缘保持固定 12px 边距；点击属性按钮从右边框滑出
    if (m_propertyButton) {
        const QSignalBlocker blocker(m_propertyButton);
        m_propertyButton->setChecked(false);
    }
    setPropertyDrawerOpen(false, false);
}

void MainWindow::positionDrawerCard()
{
    if (!m_propertyPanelCard || !m_propertyDrawer)
        return;
    const int cardH = std::max(0, m_propertyDrawer->height());
    // 卡片左缘对齐抽屉左缘（x = 0）：展开/收起时整张卡片从窗口右缘丝滑滑入/滑出，不裁剪标题区
    m_propertyPanelCard->setGeometry(0, 0, kPropertyCardWidth, cardH);
    m_propertyPanelCard->show();
}

void MainWindow::buildAiDock()
{
    // AI 对话框作为右侧抽屉内容卡片，由 m_aiDrawer 裁剪动画滑出，交互方式与属性面板一致
    auto *card = new Card(m_aiDrawer ? m_aiDrawer : this);
    card->setFillColor(QColor(0xF5, 0xF5, 0xF5));
    card->setRadius(6);
    card->setFixedWidth(kAiCardWidth);
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(1, 1, 1, 1);
    layout->setSpacing(0);

    m_aiDrawerPanel = new AiAssistantPage(m_aiDrawerController, card, true);
    m_aiDrawerPanel->setObjectName(QStringLiteral("AiDrawerPanel"));
    m_aiDrawerPanel->setCanvasContextProvider(
        [this]() { return m_canvas ? m_canvas->aiCanvasContextJson() : QString(); });
    connect(m_aiDrawerPanel, &AiAssistantPage::closeRequested, this,
            [this] { setAiDrawerOpen(false, true); });
    connect(m_aiDrawerPanel, &AiAssistantPage::flowchartInsertRequested, this,
            &MainWindow::insertAiFlowchart);
    connect(m_aiDrawerPanel, &AiAssistantPage::aiDrawingRequested, this,
            &MainWindow::applyAiDrawingToCurrentCanvas);
    layout->addWidget(m_aiDrawerPanel, 1);
    m_aiDrawerCard = card;

    ensureRightDrawerAnimation();

    if (m_aiDrawer) {
        m_aiDrawer->show();
        m_aiDrawer->raise();
        positionAiDrawerCard();
    }
    setAiDrawerOpen(false, false);
}

void MainWindow::positionAiDrawerCard()
{
    if (!m_aiDrawerCard || !m_aiDrawer)
        return;
    const int cardH = std::max(0, m_aiDrawer->height());
    // 卡片左缘对齐抽屉左缘（x = 0），与属性面板一致实现从右缘整卡滑入/滑出
    m_aiDrawerCard->setGeometry(0, 0, kAiCardWidth, cardH);
    m_aiDrawerCard->show();
}

void MainWindow::setAiDrawerOpen(bool open, bool animate)
{
    if (!m_aiDrawer)
        return;
    if (open)
        transitionRightDrawers(false, true, animate);
    else
        transitionRightDrawers(m_propertyDrawerOpen, false, animate);
}

void MainWindow::setPropertyDrawerOpen(bool open, bool animate)
{
    if (!m_propertyDrawer)
        return;
    if (open)
        transitionRightDrawers(true, false, animate);
    else
        transitionRightDrawers(false, m_aiDrawerOpen, animate);
}

// ---------------------------------------------------------------- 状态栏
