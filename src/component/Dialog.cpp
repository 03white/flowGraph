#include "Dialog.h"

#include "IconButton.h"
#include "SvgIcon.h"

#include <QEvent>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPushButton>
#include <QShowEvent>
#include <QVBoxLayout>
#include <QWindow>

namespace {

const char *kDialogStyle = R"(
QWidget#DialogSurface { background: #FFFFFF; border: 1px solid #E5E6EB; border-radius: 10px; }
QLabel#DialogTitle { color: #1F2329; font-size: 15px; font-weight: 600; }
QLabel#DialogMessage { color: #4E5969; font-size: 13px; }
QLabel#DialogFieldLabel { color: #4E5969; font-size: 13px; }
QLabel { color: #4E5969; font-size: 13px; }
QLineEdit, QDoubleSpinBox, QSpinBox, QComboBox {
    background: #FFFFFF; color: #1F2329; border: 1px solid #E2E4E9; border-radius: 6px;
    padding: 4px 8px; min-height: 24px;
    selection-background-color: #3668D8; selection-color: #FFFFFF;
}
QLineEdit:hover, QDoubleSpinBox:hover, QSpinBox:hover, QComboBox:hover { border-color: #C9CDD4; }
QLineEdit:focus, QDoubleSpinBox:focus, QSpinBox:focus, QComboBox:focus { border-color: #3668D8; }
QDoubleSpinBox:disabled, QSpinBox:disabled, QComboBox:disabled {
    background: #EFEFF2; color: #A9AFB8; border-color: #E5E6EB;
}
QDoubleSpinBox::up-button, QDoubleSpinBox::down-button,
QSpinBox::up-button, QSpinBox::down-button { width: 0; border: none; }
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
QPushButton#DialogPrimary {
    background: #3668D8; color: #FFFFFF; border: none; border-radius: 7px;
    font-size: 13px; font-weight: 600; padding: 6px 18px; min-width: 68px; min-height: 30px;
}
QPushButton#DialogPrimary:hover { background: #2C57BE; }
QPushButton#DialogPrimary:pressed { background: #254AA8; }
QPushButton#DialogPrimary:disabled { background: #B9CBF3; }
QPushButton#DialogSecondary {
    background: #FFFFFF; color: #1F2329; border: 1px solid #DDE1E7; border-radius: 7px;
    font-size: 13px; padding: 6px 18px; min-width: 68px; min-height: 30px;
}
QPushButton#DialogSecondary:hover { border-color: #3668D8; color: #3668D8; background: #F7F9FF; }
QPushButton#DialogSecondary:pressed { background: #EEF3FF; }
QPushButton#DialogSecondary:disabled { background: #F2F3F5; color: #A9AFB8; border-color: #E5E6EB; }
)";

} // namespace

Dialog::Dialog(QWidget *parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("Dialog"));
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setStyleSheet(QString::fromUtf8(kDialogStyle));
    setMinimumWidth(340);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(16, 16, 16, 16);
    outer->setSpacing(0);

    auto *surface = new QWidget(this);
    surface->setObjectName(QStringLiteral("DialogSurface"));
    surface->setAttribute(Qt::WA_StyledBackground, true);
    outer->addWidget(surface);

    auto *shadow = new QGraphicsDropShadowEffect(surface);
    shadow->setBlurRadius(28);
    shadow->setOffset(0, 6);
    shadow->setColor(QColor(0x1F, 0x23, 0x29, 90));
    surface->setGraphicsEffect(shadow);

    auto *layout = new QVBoxLayout(surface);
    layout->setContentsMargins(20, 14, 20, 16);
    layout->setSpacing(12);

    m_titleBar = new QWidget(surface);
    auto *titleLayout = new QHBoxLayout(m_titleBar);
    titleLayout->setContentsMargins(0, 0, 0, 0);
    titleLayout->setSpacing(8);
    m_titleLabel = new QLabel(m_titleBar);
    m_titleLabel->setObjectName(QStringLiteral("DialogTitle"));
    titleLayout->addWidget(m_titleLabel);
    titleLayout->addStretch(1);
    auto *closeButton = new IconButton(m_titleBar);
    closeButton->setIconName(QStringLiteral("close"), 12);
    closeButton->setToolTip(QStringLiteral("关闭"));
    closeButton->setFixedSize(24, 24);
    connect(closeButton, &IconButton::clicked, this, &QDialog::reject);
    titleLayout->addWidget(closeButton);
    m_titleBar->installEventFilter(this);
    m_titleLabel->installEventFilter(this);
    layout->addWidget(m_titleBar);

    m_messageRow = new QWidget(surface);
    auto *messageLayout = new QHBoxLayout(m_messageRow);
    messageLayout->setContentsMargins(0, 0, 0, 0);
    messageLayout->setSpacing(12);
    m_iconBadge = new QLabel(m_messageRow);
    m_iconBadge->setObjectName(QStringLiteral("DialogIconBadge"));
    m_iconBadge->setFixedSize(36, 36);
    m_iconBadge->setAlignment(Qt::AlignCenter);
    messageLayout->addWidget(m_iconBadge, 0, Qt::AlignTop);
    m_messageLabel = new QLabel(m_messageRow);
    m_messageLabel->setObjectName(QStringLiteral("DialogMessage"));
    m_messageLabel->setWordWrap(true);
    m_messageLabel->setTextFormat(Qt::PlainText);
    m_messageLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_messageLabel->setMinimumWidth(260);
    messageLayout->addWidget(m_messageLabel, 1);
    m_messageRow->hide();
    layout->addWidget(m_messageRow);

    m_contentLayout = new QVBoxLayout();
    m_contentLayout->setContentsMargins(0, 0, 0, 0);
    m_contentLayout->setSpacing(10);
    layout->addLayout(m_contentLayout);

    m_buttonLayout = new QHBoxLayout();
    m_buttonLayout->setContentsMargins(0, 4, 0, 0);
    m_buttonLayout->setSpacing(8);
    m_buttonLayout->addStretch(1);
    layout->addLayout(m_buttonLayout);
}

void Dialog::setTitle(const QString &title)
{
    if (m_titleLabel)
        m_titleLabel->setText(title);
    setWindowTitle(title);
}

void Dialog::setIconType(IconType type)
{
    applyIcon(type);
}

void Dialog::setMessage(const QString &text)
{
    if (!m_messageRow || !m_messageLabel)
        return;
    m_messageLabel->setText(text);
    m_messageRow->setVisible(!text.isEmpty());
}

void Dialog::applyIcon(IconType type)
{
    if (!m_iconBadge)
        return;
    QString name;
    QString bg;
    QColor color(0x36, 0x68, 0xD8);
    switch (type) {
    case IconType::Info:
        name = QStringLiteral("dialog-info");
        bg = QStringLiteral("#EAF0FF");
        color = QColor(0x36, 0x68, 0xD8);
        break;
    case IconType::Warning:
        name = QStringLiteral("dialog-warning");
        bg = QStringLiteral("#FFF4E5");
        color = QColor(0xF5, 0x9A, 0x23);
        break;
    case IconType::Error:
        name = QStringLiteral("dialog-error");
        bg = QStringLiteral("#FDECEC");
        color = QColor(0xE8, 0x50, 0x3A);
        break;
    case IconType::Question:
        name = QStringLiteral("dialog-question");
        bg = QStringLiteral("#EAF0FF");
        color = QColor(0x36, 0x68, 0xD8);
        break;
    case IconType::Success:
        name = QStringLiteral("dialog-success");
        bg = QStringLiteral("#E8F7EE");
        color = QColor(0x2E, 0xA5, 0x5F);
        break;
    case IconType::None:
        m_iconBadge->clear();
        m_iconBadge->hide();
        return;
    }
    m_iconBadge->show();
    m_iconBadge->setStyleSheet(
        QStringLiteral("QLabel#DialogIconBadge{background:%1;border-radius:18px;}").arg(bg));
    m_iconBadge->setPixmap(svgicons::pixmap(name, 20, color));
}

QPushButton *Dialog::addButton(const QString &text, ButtonRole role, bool autoConnect)
{
    auto *button = new QPushButton(text, this);
    button->setObjectName(role == ButtonRole::Primary ? QStringLiteral("DialogPrimary")
                                                      : QStringLiteral("DialogSecondary"));
    button->setCursor(Qt::PointingHandCursor);
    button->setMinimumHeight(32);
    if (role == ButtonRole::Primary)
        button->setDefault(true);
    if (m_buttonLayout)
        m_buttonLayout->addWidget(button);
    if (autoConnect) {
        if (role == ButtonRole::Primary)
            connect(button, &QPushButton::clicked, this, &QDialog::accept);
        else
            connect(button, &QPushButton::clicked, this, &QDialog::reject);
    }
    return button;
}

bool Dialog::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_titleBar || watched == m_titleLabel) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
            if (mouseEvent->button() == Qt::LeftButton) {
                if (windowHandle() && windowHandle()->startSystemMove()) {
                    m_dragging = false;
                } else {
                    m_dragging = true;
                    m_dragOffset = mouseEvent->globalPosition().toPoint() - frameGeometry().topLeft();
                }
                return true;
            }
        } else if (event->type() == QEvent::MouseMove) {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
            if (m_dragging && (mouseEvent->buttons() & Qt::LeftButton)) {
                move(mouseEvent->globalPosition().toPoint() - m_dragOffset);
                return true;
            }
        } else if (event->type() == QEvent::MouseButtonRelease) {
            m_dragging = false;
        }
    }
    return QDialog::eventFilter(watched, event);
}

void Dialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    if (m_centered)
        return;
    m_centered = true;
    if (layout())
        layout()->activate();
    adjustSize();
    if (QWidget *p = parentWidget()) {
        QWidget *owner = p->window();
        const QRect r = owner->frameGeometry();
        move(r.center() - QPoint(width() / 2, height() / 2));
    }
}

void Dialog::showMessage(QWidget *parent, const QString &title, const QString &text, IconType type)
{
    Dialog dlg(parent);
    dlg.setTitle(title);
    dlg.setIconType(type);
    dlg.setMessage(text);
    dlg.setMinimumWidth(400);
    dlg.addButton(QStringLiteral("确定"), ButtonRole::Primary);
    dlg.exec();
}

void Dialog::info(QWidget *parent, const QString &title, const QString &text)
{
    showMessage(parent, title, text, IconType::Info);
}

void Dialog::success(QWidget *parent, const QString &title, const QString &text)
{
    showMessage(parent, title, text, IconType::Success);
}

void Dialog::warning(QWidget *parent, const QString &title, const QString &text)
{
    showMessage(parent, title, text, IconType::Warning);
}

void Dialog::error(QWidget *parent, const QString &title, const QString &text)
{
    showMessage(parent, title, text, IconType::Error);
}

bool Dialog::confirm(QWidget *parent, const QString &title, const QString &text,
                     const QString &confirmText, const QString &cancelText)
{
    Dialog dlg(parent);
    dlg.setTitle(title);
    dlg.setIconType(IconType::Question);
    dlg.setMessage(text);
    dlg.setMinimumWidth(400);
    dlg.addButton(cancelText.isEmpty() ? QStringLiteral("取消") : cancelText,
                  ButtonRole::Secondary);
    dlg.addButton(confirmText.isEmpty() ? QStringLiteral("确定") : confirmText,
                  ButtonRole::Primary);
    return dlg.exec() == QDialog::Accepted;
}

Dialog::SaveChoice Dialog::askSave(QWidget *parent, const QString &title, const QString &text,
                                   const QString &saveText, const QString &discardText,
                                   const QString &cancelText)
{
    Dialog dlg(parent);
    dlg.setTitle(title);
    dlg.setIconType(IconType::Warning);
    dlg.setMessage(text);
    dlg.setMinimumWidth(420);

    SaveChoice choice = SaveChoice::Cancel;
    QPushButton *cancel = dlg.addButton(cancelText.isEmpty() ? QStringLiteral("取消") : cancelText,
                                        ButtonRole::Secondary, false);
    QPushButton *discard =
        dlg.addButton(discardText.isEmpty() ? QStringLiteral("不保存") : discardText,
                      ButtonRole::Secondary, false);
    QPushButton *save = dlg.addButton(saveText.isEmpty() ? QStringLiteral("保存") : saveText,
                                      ButtonRole::Primary, false);
    QObject::connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(discard, &QPushButton::clicked, &dlg, [&] {
        choice = SaveChoice::Discard;
        dlg.accept();
    });
    QObject::connect(save, &QPushButton::clicked, &dlg, [&] {
        choice = SaveChoice::Save;
        dlg.accept();
    });
    dlg.exec();
    return choice;
}

QString Dialog::inputText(QWidget *parent, const QString &title, const QString &label,
                          const QString &defaultText, bool *ok, bool password)
{
    Dialog dlg(parent);
    dlg.setTitle(title);
    dlg.setMinimumWidth(400);

    auto *fieldLabel = new QLabel(label, &dlg);
    fieldLabel->setObjectName(QStringLiteral("DialogFieldLabel"));
    auto *edit = new QLineEdit(defaultText, &dlg);
    if (password)
        edit->setEchoMode(QLineEdit::Password);
    edit->selectAll();
    edit->setFocus();
    if (dlg.contentLayout()) {
        dlg.contentLayout()->addWidget(fieldLabel);
        dlg.contentLayout()->addWidget(edit);
    }
    dlg.addButton(QStringLiteral("取消"), ButtonRole::Secondary);
    dlg.addButton(QStringLiteral("确定"), ButtonRole::Primary);

    const bool accepted = dlg.exec() == QDialog::Accepted;
    if (ok)
        *ok = accepted;
    return accepted ? edit->text() : QString();
}
