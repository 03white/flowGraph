#pragma once

#include <QColor>
#include <QWidget>

class Canvas;
class SettingsController;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;

// 右侧属性面板：无选中显示页面属性，选中图形/连接线显示对应属性，支持多选批量修改。
class PropertyPanel : public QWidget
{
    Q_OBJECT

public:
    explicit PropertyPanel(Canvas *canvas, QWidget *parent = nullptr,
                           SettingsController *settingsController = nullptr);

    void setCanvas(Canvas *canvas);

    QSize sizeHint() const override { return QSize(240, 520); }

public slots:
    void refresh();

private:
    QWidget *buildPagePage();
    QWidget *buildShapePage();
    QWidget *buildConnectorPage();

    void applyPageBackground();
    void applyShapeFill();
    void applyShapeStroke();
    void applyConnectorStroke();
    void applyConnectorLabelBg();
    void updateSwatch(QPushButton *button, const QColor &color);
    void updateSwatches();

    Canvas *m_canvas = nullptr;
    SettingsController *m_settingsController = nullptr;
    QStackedWidget *m_stack = nullptr;
    QLabel *m_title = nullptr;
    bool m_updating = false;

    // 页面属性
    QPushButton *m_pageBgButton = nullptr;
    QDoubleSpinBox *m_pageWidth = nullptr;
    QDoubleSpinBox *m_pageHeight = nullptr;
    QPushButton *m_landscapeButton = nullptr;
    QPushButton *m_portraitButton = nullptr;
    QCheckBox *m_gridVisible = nullptr;
    QCheckBox *m_snapGrid = nullptr;
    QDoubleSpinBox *m_gridSize = nullptr;

    // 图形属性
    QLabel *m_shapeSummary = nullptr;
    QDoubleSpinBox *m_shapeX = nullptr;
    QDoubleSpinBox *m_shapeY = nullptr;
    QDoubleSpinBox *m_shapeW = nullptr;
    QDoubleSpinBox *m_shapeH = nullptr;
    QDoubleSpinBox *m_shapeRotation = nullptr;
    QPushButton *m_shapeFillButton = nullptr;
    QCheckBox *m_shapeFilled = nullptr;
    QPushButton *m_shapeStrokeButton = nullptr;
    QDoubleSpinBox *m_shapeLineWidth = nullptr;
    QComboBox *m_shapeLineStyle = nullptr;
    QDoubleSpinBox *m_shapeRadius = nullptr;
    QCheckBox *m_shapeShadow = nullptr;
    QLineEdit *m_shapeText = nullptr;
    QCheckBox *m_shapeLocked = nullptr;
    QCheckBox *m_shapeHidden = nullptr;
    QPushButton *m_groupButton = nullptr;
    QPushButton *m_ungroupButton = nullptr;

    // 连接线属性
    QPushButton *m_connStrokeButton = nullptr;
    QDoubleSpinBox *m_connLineWidth = nullptr;
    QComboBox *m_connLineStyle = nullptr;
    QComboBox *m_connRoute = nullptr;
    QComboBox *m_connStartArrow = nullptr;
    QComboBox *m_connEndArrow = nullptr;
    QLineEdit *m_connLabel = nullptr;
    QPushButton *m_connLabelBgButton = nullptr;

    QColor m_shapeFillColor{0xFF, 0xFF, 0xFF};
    QColor m_shapeStrokeColor{0x4E, 0x59, 0x69};
    QColor m_connStrokeColor{0x4E, 0x59, 0x69};
    QColor m_connLabelBgColor{0xFF, 0xFF, 0xFF};
    QColor m_pageBgColor{0xFF, 0xFF, 0xFF};
};
