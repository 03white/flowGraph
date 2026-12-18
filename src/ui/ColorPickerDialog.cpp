#include "ColorPickerDialog.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <algorithm>

namespace {
const QVector<QColor> &paletteColors()
{
    static const QVector<QColor> colors = {
        QColor("#FFFFFF"), QColor("#1F2329"), QColor("#4E5969"), QColor("#86909C"),
        QColor("#C9CDD4"), QColor("#F53F3F"), QColor("#FF7D00"), QColor("#FFB400"),
        QColor("#F7E39B"), QColor("#00B42A"), QColor("#23C343"), QColor("#14C9C9"),
        QColor("#165DFF"), QColor("#3668D8"), QColor("#722ED1"), QColor("#D91AD9"),
        QColor("#E8EEFB"), QColor("#FFF7E8"), QColor("#E8FFEA"), QColor("#F2F3F5"),
    };
    return colors;
}

const int kRecentMax = 8;
}

ColorPickerDialog::ColorPickerDialog(const QString &title, const QColor &initial,
                                     bool allowTransparent, QWidget *parent)
    : QDialog(parent)
    , m_color(initial)
    , m_allowTransparent(allowTransparent)
{
    setWindowTitle(title);
    setMinimumWidth(330);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(10);

    auto *paletteLabel = new QLabel(QStringLiteral("系统色板"), this);
    paletteLabel->setStyleSheet(QStringLiteral("color:#4E5969;font-size:12px;"));
    layout->addWidget(paletteLabel);

    auto *grid = new QGridLayout;
    grid->setSpacing(5);
    const QVector<QColor> &colors = paletteColors();
    for (int i = 0; i < colors.size(); ++i) {
        auto *button = new QPushButton(this);
        button->setFixedSize(26, 26);
        button->setCursor(Qt::PointingHandCursor);
        button->setStyleSheet(QStringLiteral(
            "QPushButton{background:%1;border:1px solid #C9CDD4;border-radius:4px;}"
            "QPushButton:hover{border:2px solid #3668D8;}")
                                  .arg(colors.at(i).name()));
        button->setToolTip(colors.at(i).name().toUpper());
        const QColor c = colors.at(i);
        connect(button, &QPushButton::clicked, this, [this, c] { setCurrent(c); });
        grid->addWidget(button, i / 10, i % 10);
    }
    layout->addLayout(grid);

    const QStringList recent = recentColors();
    if (!recent.isEmpty()) {
        auto *recentLabel = new QLabel(QStringLiteral("最近使用"), this);
        recentLabel->setStyleSheet(QStringLiteral("color:#4E5969;font-size:12px;"));
        layout->addWidget(recentLabel);

        auto *recentRow = new QHBoxLayout;
        recentRow->setSpacing(5);
        for (const QString &name : recent) {
            const QColor c(name);
            if (!c.isValid())
                continue;
            auto *button = new QPushButton(this);
            button->setFixedSize(26, 26);
            button->setCursor(Qt::PointingHandCursor);
            button->setStyleSheet(QStringLiteral(
                "QPushButton{background:%1;border:1px solid #C9CDD4;border-radius:4px;}"
                "QPushButton:hover{border:2px solid #3668D8;}")
                                      .arg(c.name(c.alpha() < 255 ? QColor::HexArgb
                                                                  : QColor::HexRgb)));
            button->setToolTip(name);
            connect(button, &QPushButton::clicked, this, [this, c] { setCurrent(c); });
            recentRow->addWidget(button);
        }
        recentRow->addStretch(1);
        layout->addLayout(recentRow);
    }

    auto *hexRow = new QHBoxLayout;
    auto *hexLabel = new QLabel(QStringLiteral("Hex"), this);
    hexLabel->setStyleSheet(QStringLiteral("color:#4E5969;font-size:12px;"));
    m_hexEdit = new QLineEdit(this);
    m_hexEdit->setPlaceholderText(QStringLiteral("#RRGGBB 或 #AARRGGBB"));
    hexRow->addWidget(hexLabel);
    hexRow->addWidget(m_hexEdit, 1);
    layout->addLayout(hexRow);

    m_transparentCheck = new QCheckBox(QStringLiteral("无填充（透明）"), this);
    m_transparentCheck->setVisible(allowTransparent);
    layout->addWidget(m_transparentCheck);

    auto *previewRow = new QHBoxLayout;
    auto *previewLabel = new QLabel(QStringLiteral("预览"), this);
    previewLabel->setStyleSheet(QStringLiteral("color:#4E5969;font-size:12px;"));
    m_preview = new QLabel(this);
    m_preview->setFixedSize(120, 28);
    previewRow->addWidget(previewLabel);
    previewRow->addWidget(m_preview);
    previewRow->addStretch(1);
    layout->addLayout(previewRow);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    connect(m_hexEdit, &QLineEdit::textEdited, this, [this] { acceptFromHex(); });
    connect(m_transparentCheck, &QCheckBox::toggled, this, [this](bool on) {
        m_transparent = on;
        if (on)
            m_color = QColor(0, 0, 0, 0);
        updatePreview();
    });

    const bool initialTransparent = allowTransparent && initial.alpha() == 0;
    setCurrent(initialTransparent ? QColor("#FFFFFF") : initial, initialTransparent);
}

void ColorPickerDialog::setCurrent(const QColor &color, bool transparent)
{
    m_color = color;
    m_transparent = transparent;
    if (m_transparentCheck) {
        const QSignalBlocker blocker(m_transparentCheck);
        m_transparentCheck->setChecked(transparent);
    }
    if (m_hexEdit) {
        const QString hex = color.alpha() < 255 ? color.name(QColor::HexArgb)
                                                : color.name(QColor::HexRgb);
        m_hexEdit->setText(hex.toUpper());
    }
    updatePreview();
}

void ColorPickerDialog::updatePreview()
{
    if (!m_preview)
        return;
    if (m_transparent) {
        m_preview->setStyleSheet(QStringLiteral(
            "border:1px solid #C9CDD4;border-radius:4px;"
            "background:#FFFFFF;color:#86909C;"));
        m_preview->setText(QStringLiteral("透明 / 无填充"));
        m_preview->setAlignment(Qt::AlignCenter);
    } else {
        const QString c = m_color.name(m_color.alpha() < 255 ? QColor::HexArgb : QColor::HexRgb);
        m_preview->setStyleSheet(QStringLiteral(
            "border:1px solid #C9CDD4;border-radius:4px;background:%1;")
                                     .arg(c));
        m_preview->setText(m_color.name(QColor::HexRgb).toUpper());
        m_preview->setAlignment(Qt::AlignCenter);
    }
}

void ColorPickerDialog::acceptFromHex()
{
    if (!m_hexEdit)
        return;
    QString text = m_hexEdit->text().trimmed();
    if (!text.startsWith(QLatin1Char('#')))
        text.prepend(QLatin1Char('#'));
    const QColor parsed(text);
    if (!parsed.isValid())
        return;
    m_transparent = false;
    if (m_transparentCheck) {
        const QSignalBlocker blocker(m_transparentCheck);
        m_transparentCheck->setChecked(false);
    }
    m_color = parsed;
    updatePreview();
}

bool ColorPickerDialog::isTransparent() const
{
    return m_transparent && m_allowTransparent;
}

QColor ColorPickerDialog::getColor(QWidget *parent, const QString &title, const QColor &initial,
                                   bool allowTransparent, bool *transparent)
{
    ColorPickerDialog dialog(title, initial, allowTransparent, parent);
    if (dialog.exec() != QDialog::Accepted)
        return QColor();
    if (transparent)
        *transparent = dialog.isTransparent();
    if (dialog.isTransparent())
        return QColor(0, 0, 0, 0);
    const QColor color = dialog.selectedColor();
    if (color.isValid() && color.alpha() > 0)
        rememberColor(color);
    return color;
}

QStringList ColorPickerDialog::recentColors()
{
    QSettings settings;
    return settings.value(QStringLiteral("recentColors")).toStringList();
}

void ColorPickerDialog::rememberColor(const QColor &color)
{
    if (!color.isValid())
        return;
    const QString name = color.alpha() < 255 ? color.name(QColor::HexArgb)
                                             : color.name(QColor::HexRgb);
    QStringList list = recentColors();
    list.removeAll(name);
    list.prepend(name);
    while (list.size() > kRecentMax)
        list.removeLast();
    QSettings settings;
    settings.setValue(QStringLiteral("recentColors"), list);
}
