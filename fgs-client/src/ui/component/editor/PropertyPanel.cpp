#include "PropertyPanel.h"

#include "Canvas.h"
#include "app/controllers/SettingsController.h"
#include "ui/component/popup/ColorPickerDialog.h"
#include "core/Connector.h"
#include "core/Page.h"
#include "core/ShapeItem.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace {

QFrame *separator(QWidget *parent)
{
    auto *line = new QFrame(parent);
    line->setFrameShape(QFrame::HLine);
    line->setStyleSheet(QStringLiteral("color:#E5E6EB;"));
    return line;
}

QLabel *sectionLabel(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setStyleSheet(QStringLiteral("color:#4E5969;font-size:12px;font-weight:600;"));
    return label;
}

QDoubleSpinBox *makeSpin(QWidget *parent, double min, double max, int decimals = 1,
                         double step = 1.0)
{
    auto *spin = new QDoubleSpinBox(parent);
    spin->setRange(min, max);
    spin->setDecimals(decimals);
    spin->setSingleStep(step);
    spin->setKeyboardTracking(false);
    spin->setMinimumWidth(72);
    return spin;
}

void styleButton(QPushButton *button)
{
    button->setCursor(Qt::PointingHandCursor);
    button->setMinimumHeight(26);
}

const char *kPropertyPanelStyle = R"(
QWidget#PropertyPanel { background: transparent; }
QDoubleSpinBox, QLineEdit, QComboBox {
    background: #FFFFFF; color: #1F2329; border: 1px solid #E2E4E9; border-radius: 6px;
    padding: 3px 7px; min-height: 22px;
    selection-background-color: #3668D8; selection-color: #FFFFFF;
}
QDoubleSpinBox:hover, QLineEdit:hover, QComboBox:hover { border-color: #C9CDD4; }
QDoubleSpinBox:focus, QLineEdit:focus, QComboBox:focus { border-color: #3668D8; }
QDoubleSpinBox:disabled, QLineEdit:disabled, QComboBox:disabled {
    background: #EFEFF2; color: #A9AFB8; border-color: #E5E6EB;
}
QDoubleSpinBox::up-button, QDoubleSpinBox::down-button { width: 0; border: none; }
QComboBox { padding-right: 22px; }
QComboBox::drop-down { border: none; width: 20px; background: transparent; }
QComboBox::down-arrow { image: url(:/icons/ui/chevron-down.svg); width: 10px; height: 10px; }
QComboBox QAbstractItemView {
    background: #FFFFFF; border: 1px solid #E5E6EB; border-radius: 6px; padding: 3px;
    selection-background-color: #EEF3FF; selection-color: #3668D8; outline: none;
}
QCheckBox { color: #4E5969; spacing: 6px; }
QCheckBox::indicator { width: 14px; height: 14px; border: 1px solid #C9CDD4;
                       border-radius: 4px; background: #FFFFFF; }
QCheckBox::indicator:hover { border-color: #3668D8; }
QCheckBox::indicator:checked { background: #3668D8; border-color: #3668D8;
                               image: url(:/icons/ui/check-white.svg); }
QCheckBox:disabled { color: #A9AFB8; }
QPushButton { background: #FFFFFF; color: #1F2329; border: 1px solid #E2E4E9;
              border-radius: 6px; padding: 4px 8px; text-align: left; }
QPushButton:hover { border-color: #3668D8; color: #3668D8; }
QPushButton:pressed { background: #EEF3FF; }
QPushButton:checked { background: #EAF0FF; border-color: #3668D8; color: #3668D8; font-weight: 600; }
QPushButton:disabled { background: #EFEFF2; color: #A9AFB8; border-color: #E5E6EB; }
)";

} // namespace

PropertyPanel::PropertyPanel(Canvas *canvas, QWidget *parent, SettingsController *settingsController)
    : QWidget(parent)
    , m_canvas(canvas)
    , m_settingsController(settingsController)
{
    setObjectName(QStringLiteral("PropertyPanel"));
    setStyleSheet(QString::fromUtf8(kPropertyPanelStyle));
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_title = new QLabel(QStringLiteral("页面属性"), this);
    m_title->setStyleSheet(QStringLiteral(
        "color:#1F2329;font-size:13px;font-weight:600;padding:10px 14px 6px 14px;"));
    layout->addWidget(m_title);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    m_stack = new QStackedWidget(scroll);
    m_stack->addWidget(buildPagePage());
    m_stack->addWidget(buildShapePage());
    m_stack->addWidget(buildConnectorPage());
    scroll->setWidget(m_stack);
    layout->addWidget(scroll, 1);

    if (m_canvas) {
        connect(m_canvas, &Canvas::inspectorChanged, this, &PropertyPanel::refresh);
        connect(m_canvas, &Canvas::selectionChanged, this, &PropertyPanel::refresh);
        connect(m_canvas, &Canvas::currentPageChanged, this, &PropertyPanel::refresh);
        connect(m_canvas, &Canvas::pagesChanged, this, &PropertyPanel::refresh);
    }
    refresh();
}

void PropertyPanel::setCanvas(Canvas *canvas)
{
    if (m_canvas == canvas)
        return;
    if (m_canvas)
        disconnect(m_canvas, nullptr, this, nullptr);
    m_canvas = canvas;
    if (m_canvas) {
        connect(m_canvas, &Canvas::inspectorChanged, this, &PropertyPanel::refresh);
        connect(m_canvas, &Canvas::selectionChanged, this, &PropertyPanel::refresh);
        connect(m_canvas, &Canvas::currentPageChanged, this, &PropertyPanel::refresh);
        connect(m_canvas, &Canvas::pagesChanged, this, &PropertyPanel::refresh);
    }
    refresh();
}

QWidget *PropertyPanel::buildPagePage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 4, 12, 12);
    layout->setSpacing(8);

    layout->addWidget(sectionLabel(QStringLiteral("背景"), page));
    m_pageBgButton = new QPushButton(page);
    styleButton(m_pageBgButton);
    connect(m_pageBgButton, &QPushButton::clicked, this, &PropertyPanel::applyPageBackground);
    layout->addWidget(m_pageBgButton);

    layout->addWidget(separator(page));
    layout->addWidget(sectionLabel(QStringLiteral("页面大小（px，100 ~ 10000）"), page));

    auto *sizeForm = new QFormLayout;
    sizeForm->setContentsMargins(0, 0, 0, 0);
    sizeForm->setSpacing(6);
    m_pageWidth = makeSpin(page, 100, 10000, 0, 10);
    m_pageHeight = makeSpin(page, 100, 10000, 0, 10);
    sizeForm->addRow(QStringLiteral("宽"), m_pageWidth);
    sizeForm->addRow(QStringLiteral("高"), m_pageHeight);
    layout->addLayout(sizeForm);

    auto *orientationRow = new QHBoxLayout;
    m_landscapeButton = new QPushButton(QStringLiteral("横向"), page);
    m_portraitButton = new QPushButton(QStringLiteral("纵向"), page);
    for (QPushButton *b : {m_landscapeButton, m_portraitButton}) {
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        orientationRow->addWidget(b);
    }
    layout->addLayout(orientationRow);

    connect(m_pageWidth, &QDoubleSpinBox::editingFinished, this, [this] {
        if (m_updating || !m_canvas)
            return;
        m_canvas->setPageSize(QSizeF(m_pageWidth->value(), m_pageHeight->value()));
    });
    connect(m_pageHeight, &QDoubleSpinBox::editingFinished, this, [this] {
        if (m_updating || !m_canvas)
            return;
        m_canvas->setPageSize(QSizeF(m_pageWidth->value(), m_pageHeight->value()));
    });
    connect(m_landscapeButton, &QPushButton::clicked, this, [this] {
        if (!m_canvas)
            return;
        QSizeF s = m_canvas->pageSize();
        if (s.width() < s.height())
            std::swap(s.rwidth(), s.rheight());
        m_canvas->setPageSize(s);
    });
    connect(m_portraitButton, &QPushButton::clicked, this, [this] {
        if (!m_canvas)
            return;
        QSizeF s = m_canvas->pageSize();
        if (s.width() > s.height())
            std::swap(s.rwidth(), s.rheight());
        m_canvas->setPageSize(s);
    });

    layout->addWidget(separator(page));
    layout->addWidget(sectionLabel(QStringLiteral("网格与吸附"), page));
    m_gridVisible = new QCheckBox(QStringLiteral("显示网格"), page);
    m_snapGrid = new QCheckBox(QStringLiteral("吸附到网格"), page);
    layout->addWidget(m_gridVisible);
    layout->addWidget(m_snapGrid);
    auto *gridRow = new QHBoxLayout;
    gridRow->addWidget(new QLabel(QStringLiteral("网格间距"), page));
    m_gridSize = makeSpin(page, 2, 500, 0, 5);
    gridRow->addWidget(m_gridSize, 1);
    layout->addLayout(gridRow);

    connect(m_gridVisible, &QCheckBox::toggled, this, [this](bool on) {
        if (m_updating || !m_canvas)
            return;
        m_canvas->setGridVisible(on);
    });
    connect(m_snapGrid, &QCheckBox::toggled, this, [this](bool on) {
        if (m_updating || !m_canvas)
            return;
        m_canvas->setSnapToGrid(on);
    });
    connect(m_gridSize, &QDoubleSpinBox::editingFinished, this, [this] {
        if (m_updating || !m_canvas)
            return;
        m_canvas->setGridSize(m_gridSize->value());
    });

    layout->addWidget(separator(page));
    auto *showHidden = new QPushButton(QStringLiteral("显示全部隐藏图元"), page);
    showHidden->setCursor(Qt::PointingHandCursor);
    connect(showHidden, &QPushButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->showAllHidden();
    });
    layout->addWidget(showHidden);

    layout->addStretch(1);
    return page;
}

QWidget *PropertyPanel::buildShapePage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 4, 12, 12);
    layout->setSpacing(7);

    m_shapeSummary = new QLabel(QStringLiteral("图形"), page);
    m_shapeSummary->setStyleSheet(QStringLiteral("color:#86909C;font-size:12px;"));
    layout->addWidget(m_shapeSummary);

    auto *geoForm = new QFormLayout;
    geoForm->setContentsMargins(0, 0, 0, 0);
    geoForm->setSpacing(5);
    m_shapeX = makeSpin(page, -100000, 100000, 1, 1);
    m_shapeY = makeSpin(page, -100000, 100000, 1, 1);
    m_shapeW = makeSpin(page, 12, 100000, 1, 1);
    m_shapeH = makeSpin(page, 12, 100000, 1, 1);
    m_shapeRotation = makeSpin(page, 0, 360, 1, 1);
    geoForm->addRow(QStringLiteral("X"), m_shapeX);
    geoForm->addRow(QStringLiteral("Y"), m_shapeY);
    geoForm->addRow(QStringLiteral("宽"), m_shapeW);
    geoForm->addRow(QStringLiteral("高"), m_shapeH);
    geoForm->addRow(QStringLiteral("旋转"), m_shapeRotation);
    layout->addLayout(geoForm);

    connect(m_shapeX, &QDoubleSpinBox::editingFinished, this, [this] {
        if (m_updating || !m_canvas)
            return;
        ShapeItem *item = m_canvas->singleSelectedShape();
        if (!item)
            return;
        QRectF r = item->rect;
        r.moveLeft(m_shapeX->value());
        m_canvas->setSelectedGeometry(r);
    });
    connect(m_shapeY, &QDoubleSpinBox::editingFinished, this, [this] {
        if (m_updating || !m_canvas)
            return;
        ShapeItem *item = m_canvas->singleSelectedShape();
        if (!item)
            return;
        QRectF r = item->rect;
        r.moveTop(m_shapeY->value());
        m_canvas->setSelectedGeometry(r);
    });
    connect(m_shapeW, &QDoubleSpinBox::editingFinished, this, [this] {
        if (m_updating || !m_canvas)
            return;
        ShapeItem *item = m_canvas->singleSelectedShape();
        if (!item)
            return;
        QRectF r = item->rect;
        r.setWidth(m_shapeW->value());
        m_canvas->setSelectedGeometry(r);
    });
    connect(m_shapeH, &QDoubleSpinBox::editingFinished, this, [this] {
        if (m_updating || !m_canvas)
            return;
        ShapeItem *item = m_canvas->singleSelectedShape();
        if (!item)
            return;
        QRectF r = item->rect;
        r.setHeight(m_shapeH->value());
        m_canvas->setSelectedGeometry(r);
    });
    connect(m_shapeRotation, &QDoubleSpinBox::editingFinished, this, [this] {
        if (m_updating || !m_canvas)
            return;
        m_canvas->setSelectedRotation(m_shapeRotation->value());
    });

    layout->addWidget(separator(page));
    layout->addWidget(sectionLabel(QStringLiteral("填充与描边"), page));

    m_shapeFillButton = new QPushButton(page);
    styleButton(m_shapeFillButton);
    layout->addWidget(m_shapeFillButton);
    connect(m_shapeFillButton, &QPushButton::clicked, this, &PropertyPanel::applyShapeFill);

    m_shapeFilled = new QCheckBox(QStringLiteral("显示填充"), page);
    layout->addWidget(m_shapeFilled);
    connect(m_shapeFilled, &QCheckBox::toggled, this, [this](bool on) {
        if (m_updating || !m_canvas)
            return;
        m_canvas->setSelectedFilled(on);
    });

    m_shapeStrokeButton = new QPushButton(page);
    styleButton(m_shapeStrokeButton);
    layout->addWidget(m_shapeStrokeButton);
    connect(m_shapeStrokeButton, &QPushButton::clicked, this, &PropertyPanel::applyShapeStroke);

    auto *strokeForm = new QFormLayout;
    strokeForm->setContentsMargins(0, 0, 0, 0);
    strokeForm->setSpacing(5);
    m_shapeLineWidth = makeSpin(page, 0.2, 40, 1, 0.5);
    m_shapeLineStyle = new QComboBox(page);
    m_shapeLineStyle->addItem(QStringLiteral("实线"), int(Qt::SolidLine));
    m_shapeLineStyle->addItem(QStringLiteral("虚线"), int(Qt::DashLine));
    m_shapeLineStyle->addItem(QStringLiteral("点线"), int(Qt::DotLine));
    strokeForm->addRow(QStringLiteral("线宽"), m_shapeLineWidth);
    strokeForm->addRow(QStringLiteral("线型"), m_shapeLineStyle);
    layout->addLayout(strokeForm);

    connect(m_shapeLineWidth, &QDoubleSpinBox::editingFinished, this, [this] {
        if (m_updating || !m_canvas)
            return;
        m_canvas->setSelectedShapeLineWidth(m_shapeLineWidth->value());
    });
    connect(m_shapeLineStyle, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (m_updating || !m_canvas)
            return;
        m_canvas->setSelectedShapeLineStyle(
            static_cast<Qt::PenStyle>(m_shapeLineStyle->itemData(index).toInt()));
    });

    auto *radiusRow = new QHBoxLayout;
    radiusRow->addWidget(new QLabel(QStringLiteral("圆角"), page));
    m_shapeRadius = makeSpin(page, 0, 200, 1, 1);
    radiusRow->addWidget(m_shapeRadius, 1);
    layout->addLayout(radiusRow);
    connect(m_shapeRadius, &QDoubleSpinBox::editingFinished, this, [this] {
        if (m_updating || !m_canvas)
            return;
        m_canvas->setSelectedRadius(m_shapeRadius->value());
    });

    m_shapeShadow = new QCheckBox(QStringLiteral("阴影"), page);
    layout->addWidget(m_shapeShadow);
    connect(m_shapeShadow, &QCheckBox::toggled, this, [this](bool on) {
        if (m_updating || !m_canvas)
            return;
        m_canvas->setSelectedShadow(on);
    });

    layout->addWidget(separator(page));
    layout->addWidget(sectionLabel(QStringLiteral("文字与层级"), page));
    m_shapeText = new QLineEdit(page);
    m_shapeText->setPlaceholderText(QStringLiteral("输入文字，回车应用"));
    layout->addWidget(m_shapeText);
    connect(m_shapeText, &QLineEdit::editingFinished, this, [this] {
        if (m_updating || !m_canvas)
            return;
        ShapeItem *item = m_canvas->singleSelectedShape();
        if (item && m_shapeText->text() != item->text)
            m_canvas->setSelectedTextContent(m_shapeText->text());
    });

    auto *layerRow = new QHBoxLayout;
    const QList<QPair<QString, void (Canvas::*)()>> layerActions = {
        {QStringLiteral("上移"), &Canvas::raiseSelection},
        {QStringLiteral("下移"), &Canvas::lowerSelection},
        {QStringLiteral("置顶"), &Canvas::bringSelectionToFront},
        {QStringLiteral("置底"), &Canvas::sendSelectionToBack},
    };
    for (const auto &action : layerActions) {
        auto *button = new QPushButton(action.first, page);
        button->setCursor(Qt::PointingHandCursor);
        const auto slot = action.second;
        connect(button, &QPushButton::clicked, this, [this, slot] {
            if (m_canvas)
                (m_canvas->*slot)();
        });
        layerRow->addWidget(button);
    }
    layout->addLayout(layerRow);

    auto *groupRow = new QHBoxLayout;
    m_groupButton = new QPushButton(QStringLiteral("组合"), page);
    m_ungroupButton = new QPushButton(QStringLiteral("取消组合"), page);
    groupRow->addWidget(m_groupButton);
    groupRow->addWidget(m_ungroupButton);
    layout->addLayout(groupRow);
    connect(m_groupButton, &QPushButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->groupSelection();
    });
    connect(m_ungroupButton, &QPushButton::clicked, this, [this] {
        if (m_canvas)
            m_canvas->ungroupSelection();
    });

    auto *flagRow = new QHBoxLayout;
    m_shapeLocked = new QCheckBox(QStringLiteral("锁定"), page);
    m_shapeHidden = new QCheckBox(QStringLiteral("隐藏"), page);
    flagRow->addWidget(m_shapeLocked);
    flagRow->addWidget(m_shapeHidden);
    flagRow->addStretch(1);
    layout->addLayout(flagRow);
    connect(m_shapeLocked, &QCheckBox::toggled, this, [this](bool on) {
        if (m_updating || !m_canvas)
            return;
        m_canvas->setSelectedLocked(on);
    });
    connect(m_shapeHidden, &QCheckBox::toggled, this, [this](bool on) {
        if (m_updating || !m_canvas)
            return;
        m_canvas->setSelectedHidden(on);
    });

    layout->addStretch(1);
    return page;
}

QWidget *PropertyPanel::buildConnectorPage()
{
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 4, 12, 12);
    layout->setSpacing(7);

    layout->addWidget(sectionLabel(QStringLiteral("线条"), page));
    m_connStrokeButton = new QPushButton(page);
    styleButton(m_connStrokeButton);
    layout->addWidget(m_connStrokeButton);
    connect(m_connStrokeButton, &QPushButton::clicked, this, &PropertyPanel::applyConnectorStroke);

    auto *form = new QFormLayout;
    form->setContentsMargins(0, 0, 0, 0);
    form->setSpacing(5);
    m_connLineWidth = makeSpin(page, 0.2, 40, 1, 0.5);
    m_connLineStyle = new QComboBox(page);
    m_connLineStyle->addItem(QStringLiteral("实线"), int(Qt::SolidLine));
    m_connLineStyle->addItem(QStringLiteral("虚线"), int(Qt::DashLine));
    m_connLineStyle->addItem(QStringLiteral("点线"), int(Qt::DotLine));
    m_connRoute = new QComboBox(page);
    m_connRoute->addItem(QStringLiteral("直线"), int(RouteStyle::Straight));
    m_connRoute->addItem(QStringLiteral("折线（正交）"), int(RouteStyle::Orthogonal));
    m_connRoute->addItem(QStringLiteral("曲线"), int(RouteStyle::Curve));
    m_connStartArrow = new QComboBox(page);
    m_connEndArrow = new QComboBox(page);
    const QStringList arrowNames = {QStringLiteral("无"), QStringLiteral("实心箭头"),
                                    QStringLiteral("空心箭头"), QStringLiteral("圆点")};
    for (int i = 0; i < arrowNames.size(); ++i) {
        m_connStartArrow->addItem(arrowNames.at(i), i);
        m_connEndArrow->addItem(arrowNames.at(i), i);
    }
    form->addRow(QStringLiteral("线宽"), m_connLineWidth);
    form->addRow(QStringLiteral("线型"), m_connLineStyle);
    form->addRow(QStringLiteral("路径"), m_connRoute);
    form->addRow(QStringLiteral("起点"), m_connStartArrow);
    form->addRow(QStringLiteral("终点"), m_connEndArrow);
    layout->addLayout(form);

    connect(m_connLineWidth, &QDoubleSpinBox::editingFinished, this, [this] {
        if (m_updating || !m_canvas)
            return;
        m_canvas->setConnectorLineWidth(m_connLineWidth->value());
    });
    connect(m_connLineStyle, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (m_updating || !m_canvas)
            return;
        m_canvas->setConnectorLineStyle(
            static_cast<Qt::PenStyle>(m_connLineStyle->itemData(index).toInt()));
    });
    connect(m_connRoute, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (m_updating || !m_canvas)
            return;
        m_canvas->setConnectorRoute(m_connRoute->itemData(index).toInt());
    });
    connect(m_connStartArrow, &QComboBox::currentIndexChanged, this, [this](int) {
        if (m_updating || !m_canvas)
            return;
        m_canvas->setConnectorArrows(m_connStartArrow->currentIndex(),
                                     m_connEndArrow->currentIndex());
    });
    connect(m_connEndArrow, &QComboBox::currentIndexChanged, this, [this](int) {
        if (m_updating || !m_canvas)
            return;
        m_canvas->setConnectorArrows(m_connStartArrow->currentIndex(),
                                     m_connEndArrow->currentIndex());
    });

    layout->addWidget(separator(page));
    layout->addWidget(sectionLabel(QStringLiteral("标签"), page));
    m_connLabel = new QLineEdit(page);
    m_connLabel->setPlaceholderText(QStringLiteral("连接线标签，回车应用"));
    layout->addWidget(m_connLabel);
    connect(m_connLabel, &QLineEdit::editingFinished, this, [this] {
        if (m_updating || !m_canvas || !m_canvas->selectedConnector())
            return;
        if (m_connLabel->text() != m_canvas->selectedConnector()->label)
            m_canvas->setConnectorLabel(m_connLabel->text());
    });

    m_connLabelBgButton = new QPushButton(page);
    styleButton(m_connLabelBgButton);
    layout->addWidget(m_connLabelBgButton);
    connect(m_connLabelBgButton, &QPushButton::clicked, this,
            &PropertyPanel::applyConnectorLabelBg);

    layout->addStretch(1);
    return page;
}

void PropertyPanel::updateSwatch(QPushButton *button, const QColor &color)
{
    if (!button)
        return;
    if (color.alpha() == 0) {
        button->setText(QStringLiteral("无填充（透明）"));
        button->setStyleSheet(QStringLiteral(
            "QPushButton{border:1px solid #E2E4E9;border-radius:6px;padding:4px 8px;"
            "background:#FFFFFF;text-align:left;color:#86909C;}"
            "QPushButton:hover{border-color:#3668D8;color:#3668D8;}"));
    } else {
        button->setText(color.name(QColor::HexRgb).toUpper());
        button->setStyleSheet(QStringLiteral(
            "QPushButton{border:1px solid #E2E4E9;border-radius:6px;padding:4px 8px;"
            "background:%1;text-align:left;color:%2;}"
            "QPushButton:hover{border-color:#3668D8;}")
                                  .arg(color.name(QColor::HexRgb),
                                       color.lightness() > 140 ? QStringLiteral("#1F2329")
                                                               : QStringLiteral("#FFFFFF")));
    }
}

void PropertyPanel::applyPageBackground()
{
    if (!m_canvas)
        return;
    bool transparent = false;
    const QColor color = ColorPickerDialog::getColor(
        this, QStringLiteral("页面背景颜色"), m_canvas->pageBackground(), true, &transparent,
        m_settingsController);
    if (transparent)
        m_canvas->setPageBackground(QColor(0, 0, 0, 0));
    else if (color.isValid())
        m_canvas->setPageBackground(color);
    refresh();
}

void PropertyPanel::applyShapeFill()
{
    if (!m_canvas)
        return;
    bool transparent = false;
    const QColor initial = m_shapeFillColor.alpha() == 0 ? QColor("#FFFFFF") : m_shapeFillColor;
    const QColor color = ColorPickerDialog::getColor(
        this, QStringLiteral("填充颜色"), initial, true, &transparent, m_settingsController);
    if (transparent) {
        m_canvas->setSelectedFill(QColor(0, 0, 0, 0));
    } else if (color.isValid()) {
        m_canvas->setSelectedFill(color);
        if (m_canvas->selectedShapes().size() > 0 && !m_shapeFilled->isChecked())
            m_canvas->setSelectedFilled(true);
    }
    refresh();
}

void PropertyPanel::applyShapeStroke()
{
    if (!m_canvas)
        return;
    const QColor color = ColorPickerDialog::getColor(
        this, QStringLiteral("描边颜色"), m_shapeStrokeColor, false, nullptr,
        m_settingsController);
    if (color.isValid())
        m_canvas->setSelectedStroke(color);
    refresh();
}

void PropertyPanel::applyConnectorStroke()
{
    if (!m_canvas)
        return;
    const QColor color = ColorPickerDialog::getColor(
        this, QStringLiteral("连接线颜色"), m_connStrokeColor, false, nullptr,
        m_settingsController);
    if (color.isValid())
        m_canvas->setConnectorStroke(color);
    refresh();
}

void PropertyPanel::applyConnectorLabelBg()
{
    if (!m_canvas)
        return;
    const QColor color = ColorPickerDialog::getColor(
        this, QStringLiteral("标签背景色"), m_connLabelBgColor, false, nullptr,
        m_settingsController);
    if (color.isValid()) {
        QColor opaque = color;
        opaque.setAlpha(220);
        m_canvas->setConnectorLabelBg(opaque);
    }
    refresh();
}

void PropertyPanel::updateSwatches()
{
    updateSwatch(m_pageBgButton, m_pageBgColor);
    updateSwatch(m_shapeFillButton, m_shapeFillColor);
    updateSwatch(m_shapeStrokeButton, m_shapeStrokeColor);
    updateSwatch(m_connStrokeButton, m_connStrokeColor);
    updateSwatch(m_connLabelBgButton, m_connLabelBgColor);
}

void PropertyPanel::refresh()
{
    if (!m_canvas)
        return;
    m_updating = true;

    const bool hasConnector = m_canvas->selectedConnector() != nullptr;
    const QVector<ShapeItem *> shapes = m_canvas->selectedShapes();

    if (hasConnector) {
        const Connector *connector = m_canvas->selectedConnector();
        m_title->setText(QStringLiteral("连接线属性"));
        m_stack->setCurrentIndex(2);

        m_connStrokeColor = connector->style.stroke;
        m_connLineWidth->setValue(connector->style.lineWidth);
        const int styleIndex = m_connLineStyle->findData(int(connector->style.lineStyle));
        if (styleIndex >= 0)
            m_connLineStyle->setCurrentIndex(styleIndex);
        const int routeIndex = m_connRoute->findData(connector->route);
        if (routeIndex >= 0)
            m_connRoute->setCurrentIndex(routeIndex);
        m_connStartArrow->setCurrentIndex(std::clamp(connector->startArrow, 0, 3));
        m_connEndArrow->setCurrentIndex(std::clamp(connector->endArrow, 0, 3));
        m_connLabel->setText(connector->label);
        m_connLabelBgColor = connector->labelBg;
    } else if (!shapes.isEmpty()) {
        ShapeItem *primary = m_canvas->singleSelectedShape();
        if (!primary)
            primary = shapes.first();
        const bool multiple = shapes.size() > 1;
        const bool locked = primary->locked;

        m_title->setText(multiple ? QStringLiteral("图形属性（多选）")
                                  : QStringLiteral("图形属性"));
        m_stack->setCurrentIndex(1);
        m_shapeSummary->setText(
            multiple ? QStringLiteral("已选中 %1 个图形，可批量修改样式").arg(shapes.size())
                     : QStringLiteral("%1 · %2").arg(shapes::label(primary->kind),
                                                       primary->groupId.isEmpty()
                                                           ? QStringLiteral("未组合")
                                                           : QStringLiteral("已组合")));

        m_shapeX->setValue(primary->rect.left());
        m_shapeY->setValue(primary->rect.top());
        m_shapeW->setValue(primary->rect.width());
        m_shapeH->setValue(primary->rect.height());
        m_shapeRotation->setValue(primary->rotation);
        const bool geometryEnabled = !multiple && !locked;
        m_shapeX->setEnabled(geometryEnabled);
        m_shapeY->setEnabled(geometryEnabled);
        m_shapeW->setEnabled(geometryEnabled);
        m_shapeH->setEnabled(geometryEnabled);
        m_shapeRotation->setEnabled(geometryEnabled);
        m_shapeText->setEnabled(!multiple && !locked);
        m_shapeText->setText(multiple ? QString() : primary->text);
        m_shapeText->setPlaceholderText(
            multiple ? QStringLiteral("多选时请逐个编辑文字")
                     : (locked ? QStringLiteral("已锁定") : QStringLiteral("输入文字，回车应用")));

        m_shapeFillColor = primary->style.fill;
        m_shapeStrokeColor = primary->style.stroke;
        m_shapeFilled->setChecked(primary->style.filled);
        m_shapeLineWidth->setValue(primary->style.lineWidth);
        const int styleIndex = m_shapeLineStyle->findData(int(primary->style.lineStyle));
        if (styleIndex >= 0)
            m_shapeLineStyle->setCurrentIndex(styleIndex);
        m_shapeRadius->setValue(primary->style.radius);
        m_shapeShadow->setChecked(primary->style.shadow);
        m_shapeLocked->setChecked(primary->locked);
        m_shapeHidden->setChecked(primary->hidden);

        const bool styleEnabled = !locked;
        m_shapeFillButton->setEnabled(styleEnabled);
        m_shapeFilled->setEnabled(styleEnabled);
        m_shapeStrokeButton->setEnabled(styleEnabled);
        m_shapeLineWidth->setEnabled(styleEnabled);
        m_shapeLineStyle->setEnabled(styleEnabled);
        m_shapeRadius->setEnabled(styleEnabled);
        m_shapeShadow->setEnabled(styleEnabled);
        m_shapeLocked->setEnabled(true);
        m_shapeHidden->setEnabled(true);
        m_groupButton->setEnabled(multiple);
        bool anyGrouped = false;
        for (ShapeItem *item : shapes) {
            if (!item->groupId.isEmpty()) {
                anyGrouped = true;
                break;
            }
        }
        m_ungroupButton->setEnabled(anyGrouped);
    } else {
        m_title->setText(QStringLiteral("页面属性"));
        m_stack->setCurrentIndex(0);
        m_pageBgColor = m_canvas->pageBackground();
        const QSizeF size = m_canvas->pageSize();
        m_pageWidth->setValue(size.width());
        m_pageHeight->setValue(size.height());
        m_landscapeButton->setChecked(size.width() >= size.height());
        m_portraitButton->setChecked(size.width() < size.height());
        m_gridVisible->setChecked(m_canvas->isGridVisible());
        m_snapGrid->setChecked(m_canvas->snapToGrid());
        m_gridSize->setValue(m_canvas->gridSize());
    }

    updateSwatches();
    m_updating = false;
}
