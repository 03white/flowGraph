#include "LoginPage.h"

#include "component/Card.h"
#include "component/Dialog.h"
#include "component/SvgIcon.h"

#include <QAction>
#include <QCheckBox>
#include <QColor>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLinearGradient>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSettings>
#include <QShowEvent>
#include <QVBoxLayout>

namespace {

constexpr int kCardWidth = 380;

const char *kLoginStyle = R"(
QWidget#LoginPage { background: #F5F6F8; }
QWidget#LoginMain { background: #F5F6F8; }
QWidget#LoginHero { background: transparent; }
QLabel#HeroBrand { color: #FFFFFF; font-size: 25px; font-weight: 700; }
QLabel#HeroTagline { color: rgba(255,255,255,0.82); font-size: 13px; }
QLabel#HeroTitle { color: #FFFFFF; font-size: 30px; font-weight: 700; }
QLabel#HeroSubTitle { color: rgba(255,255,255,0.82); font-size: 14px; }
QLabel#HeroFeature { color: rgba(255,255,255,0.92); font-size: 13px; }
QLabel#HeroFooter { color: rgba(255,255,255,0.58); font-size: 11px; }
QLabel#LoginTitle { color: #1F2329; font-size: 22px; font-weight: 700; }
QLabel#LoginSubTitle { color: #86909C; font-size: 12px; }
QLabel#LoginFieldLabel { color: #4E5969; font-size: 12px; font-weight: 500; }
QLabel#LoginError { color: #F53F3F; font-size: 12px; }
QLabel#LoginHint { color: #A2A7AF; font-size: 11px; }
QLabel#LoginBottomText { color: #86909C; font-size: 12px; }
QLineEdit#LoginInput {
    background: #F7F8FA; color: #1F2329; border: 1px solid #E5E6EB; border-radius: 8px;
    padding: 0px 10px; font-size: 13px; min-height: 40px;
}
QLineEdit#LoginInput:hover { border-color: #C9CDD4; }
QLineEdit#LoginInput:focus { background: #FFFFFF; border-color: #4A7AF0; }
QCheckBox#LoginRemember { color: #4E5969; font-size: 12px; spacing: 6px; }
QCheckBox#LoginRemember::indicator {
    width: 15px; height: 15px; border: 1px solid #C9CDD4; border-radius: 4px;
    background: #FFFFFF;
}
QCheckBox#LoginRemember::indicator:hover { border-color: #4A7AF0; }
QCheckBox#LoginRemember::indicator:checked {
    background: #4A7AF0; border-color: #4A7AF0;
    image: url(:/icons/ui/check-white.svg);
}
QPushButton#LoginBtn {
    background: #4A7AF0; color: #FFFFFF; border: none; border-radius: 8px;
    font-size: 14px; font-weight: 600; padding: 0px; min-height: 42px;
}
QPushButton#LoginBtn:hover { background: #3E6CE0; }
QPushButton#LoginBtn:pressed { background: #3668D8; }
QPushButton#LoginLink {
    background: transparent; border: none; color: #4A7AF0; font-size: 12px; padding: 0px;
}
QPushButton#LoginLink:hover { color: #3668D8; }
QPushButton#LoginLink:pressed { color: #2C57BE; }
)";

// 左侧品牌区：蓝色渐变 + 流程图元素装饰
class LoginHero : public QWidget
{
public:
    explicit LoginHero(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("LoginHero"));
        setAttribute(Qt::WA_StyledBackground, false);
        setMinimumWidth(320);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        QLinearGradient gradient(0, 0, width(), height());
        gradient.setColorAt(0.0, QColor(0x4F, 0x7D, 0xFF));
        gradient.setColorAt(1.0, QColor(0x1B, 0x44, 0xC4));
        p.fillRect(rect(), gradient);

        // 柔和光斑
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255, 14));
        p.drawEllipse(QPointF(width() * 0.82, height() * 0.14), 190, 190);
        p.setBrush(QColor(255, 255, 255, 10));
        p.drawEllipse(QPointF(width() * 0.12, height() * 0.88), 230, 230);

        // 右下角流程图装饰（低对比度，不抢内容）
        const qreal scale = qMin(width(), height()) / 520.0;
        p.save();
        p.translate(width() * 0.66, height() * 0.67);
        p.scale(scale, scale);
        p.setPen(QPen(QColor(255, 255, 255, 34), 5.0, Qt::SolidLine, Qt::RoundCap,
                      Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        // 连接线
        QPainterPath path1;
        path1.moveTo(0, 36);
        path1.lineTo(0, 112);
        path1.lineTo(78, 112);
        p.drawPath(path1);
        QPainterPath path2;
        path2.moveTo(152, 160);
        path2.lineTo(152, 222);
        path2.lineTo(76, 222);
        p.drawPath(path2);

        // 圆角节点
        p.setPen(QPen(QColor(255, 255, 255, 50), 4.0));
        p.setBrush(QColor(255, 255, 255, 22));
        p.drawRoundedRect(QRectF(-72, -28, 144, 64), 16, 16);
        p.drawRoundedRect(QRectF(-72, 190, 144, 64), 16, 16);
        // 菱形判断节点
        QPolygonF diamond;
        diamond << QPointF(152, 62) << QPointF(232, 112) << QPointF(152, 162)
                << QPointF(72, 112);
        p.drawPolygon(diamond);
        p.restore();
    }
};

QLabel *makeFieldLabel(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("LoginFieldLabel"));
    return label;
}

} // namespace

LoginPage::LoginPage(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("LoginPage"));
    setStyleSheet(QString::fromUtf8(kLoginStyle));

    auto *outer = new QHBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // ---------------- 左侧品牌与介绍 ----------------
    auto *hero = new LoginHero(this);
    auto *heroLayout = new QVBoxLayout(hero);
    heroLayout->setContentsMargins(48, 64, 44, 36);
    heroLayout->setSpacing(0);

    auto *brandRow = new QHBoxLayout;
    brandRow->setSpacing(12);
    auto *brandIcon = new QLabel(hero);
    brandIcon->setPixmap(QIcon(QStringLiteral(":/appicon.png")).pixmap(42, 42));
    brandIcon->setFixedSize(42, 42);
    brandRow->addWidget(brandIcon);
    auto *brand = new QLabel(QStringLiteral("FlowGraph"), hero);
    brand->setObjectName(QStringLiteral("HeroBrand"));
    brandRow->addWidget(brand);
    brandRow->addStretch(1);
    heroLayout->addLayout(brandRow);

    auto *tagline = new QLabel(QStringLiteral("轻量 · 专业 · 本地化流程图工具"), hero);
    tagline->setObjectName(QStringLiteral("HeroTagline"));
    heroLayout->addSpacing(12);
    heroLayout->addWidget(tagline);
    heroLayout->addSpacing(56);

    auto *heroTitle = new QLabel(QStringLiteral("让复杂流程，\n一目了然"), hero);
    heroTitle->setObjectName(QStringLiteral("HeroTitle"));
    heroTitle->setWordWrap(true);
    heroLayout->addWidget(heroTitle);
    heroLayout->addSpacing(12);
    auto *heroSub = new QLabel(QStringLiteral("从业务流程到系统架构，用一个工具清晰表达。"), hero);
    heroSub->setObjectName(QStringLiteral("HeroSubTitle"));
    heroSub->setWordWrap(true);
    heroLayout->addWidget(heroSub);
    heroLayout->addSpacing(28);

    const QStringList features = {
        QStringLiteral("多文档标签与多页面管理"),
        QStringLiteral("内置流程图 / 审批流 / 架构图模板"),
        QStringLiteral("本地文件读写与 PNG / PDF / SVG 导出"),
    };
    for (const QString &feature : features) {
        auto *row = new QHBoxLayout;
        row->setSpacing(10);
        auto *dot = new QLabel(hero);
        dot->setFixedSize(6, 6);
        dot->setStyleSheet(QStringLiteral("background: rgba(255,255,255,0.85); border-radius: 3px;"));
        row->addWidget(dot, 0, Qt::AlignVCenter);
        auto *text = new QLabel(feature, hero);
        text->setObjectName(QStringLiteral("HeroFeature"));
        row->addWidget(text, 1);
        heroLayout->addLayout(row);
        heroLayout->addSpacing(12);
    }
    heroLayout->addStretch(1);

    auto *heroFooter = new QLabel(QStringLiteral("FlowGraph 1.3.0 · 本地流程图工具"), hero);
    heroFooter->setObjectName(QStringLiteral("HeroFooter"));
    heroLayout->addWidget(heroFooter);
    outer->addWidget(hero, 5);

    // ---------------- 右侧登录表单 ----------------
    auto *main = new QWidget(this);
    main->setObjectName(QStringLiteral("LoginMain"));
    main->setAttribute(Qt::WA_StyledBackground, true);
    auto *mainLayout = new QVBoxLayout(main);
    mainLayout->setContentsMargins(24, 24, 24, 24);
    mainLayout->addStretch(1);

    auto *card = new Card(main);
    card->setRadius(14);
    card->setFixedWidth(kCardWidth);
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(32, 30, 32, 26);
    cardLayout->setSpacing(0);

    auto *title = new QLabel(QStringLiteral("欢迎回来"), card);
    title->setObjectName(QStringLiteral("LoginTitle"));
    cardLayout->addWidget(title);
    auto *subTitle = new QLabel(QStringLiteral("登录 FlowGraph 账号，继续你的流程图创作"), card);
    subTitle->setObjectName(QStringLiteral("LoginSubTitle"));
    cardLayout->addSpacing(6);
    cardLayout->addWidget(subTitle);
    cardLayout->addSpacing(24);

    auto *userLabel = makeFieldLabel(QStringLiteral("账号 / 邮箱"), card);
    cardLayout->addWidget(userLabel);
    cardLayout->addSpacing(6);
    m_userEdit = new QLineEdit(card);
    m_userEdit->setObjectName(QStringLiteral("LoginInput"));
    m_userEdit->setPlaceholderText(QStringLiteral("请输入账号或邮箱"));
    m_userEdit->setClearButtonEnabled(true);
    m_userEdit->addAction(QIcon(svgicons::pixmap(QStringLiteral("user"), 16,
                                                 svgicons::normalColor())),
                          QLineEdit::LeadingPosition);
    userLabel->setBuddy(m_userEdit);
    cardLayout->addWidget(m_userEdit);
    cardLayout->addSpacing(16);

    auto *pwdLabel = makeFieldLabel(QStringLiteral("密码"), card);
    cardLayout->addWidget(pwdLabel);
    cardLayout->addSpacing(6);
    m_passwordEdit = new QLineEdit(card);
    m_passwordEdit->setObjectName(QStringLiteral("LoginInput"));
    m_passwordEdit->setPlaceholderText(QStringLiteral("请输入密码"));
    m_passwordEdit->setEchoMode(QLineEdit::Password);
    m_passwordEdit->addAction(QIcon(svgicons::pixmap(QStringLiteral("lock"), 16,
                                                     svgicons::normalColor())),
                              QLineEdit::LeadingPosition);
    m_eyeAction = m_passwordEdit->addAction(
        QIcon(svgicons::pixmap(QStringLiteral("eye"), 16, svgicons::normalColor())),
        QLineEdit::TrailingPosition);
    m_eyeAction->setToolTip(QStringLiteral("显示密码"));
    connect(m_eyeAction, &QAction::triggered, this, &LoginPage::togglePasswordVisibility);
    pwdLabel->setBuddy(m_passwordEdit);
    cardLayout->addWidget(m_passwordEdit);
    cardLayout->addSpacing(10);

    auto *optionsRow = new QHBoxLayout;
    optionsRow->setSpacing(8);
    m_remember = new QCheckBox(QStringLiteral("记住账号"), card);
    m_remember->setObjectName(QStringLiteral("LoginRemember"));
    m_remember->setCursor(Qt::PointingHandCursor);
    optionsRow->addWidget(m_remember);
    optionsRow->addStretch(1);
    auto *forgot = new QPushButton(QStringLiteral("忘记密码？"), card);
    forgot->setObjectName(QStringLiteral("LoginLink"));
    forgot->setCursor(Qt::PointingHandCursor);
    forgot->setFlat(true);
    connect(forgot, &QPushButton::clicked, this, [this] {
        Dialog::info(this, QStringLiteral("忘记密码"),
                     QStringLiteral("当前版本暂未接入在线找回密码功能，请联系管理员或直接使用任意账号密码进入演示。"));
    });
    optionsRow->addWidget(forgot);
    cardLayout->addLayout(optionsRow);
    cardLayout->addSpacing(6);

    m_error = new QLabel(card);
    m_error->setObjectName(QStringLiteral("LoginError"));
    m_error->setFixedHeight(18);
    m_error->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    cardLayout->addWidget(m_error);
    cardLayout->addSpacing(8);

    m_loginButton = new QPushButton(QStringLiteral("登 录"), card);
    m_loginButton->setObjectName(QStringLiteral("LoginBtn"));
    m_loginButton->setCursor(Qt::PointingHandCursor);
    m_loginButton->setDefault(true);
    m_loginButton->setAutoDefault(true);
    connect(m_loginButton, &QPushButton::clicked, this, &LoginPage::attemptLogin);
    cardLayout->addWidget(m_loginButton);
    cardLayout->addSpacing(14);

    auto *bottomRow = new QHBoxLayout;
    bottomRow->setSpacing(4);
    bottomRow->addStretch(1);
    auto *noAccount = new QLabel(QStringLiteral("还没有账号？"), card);
    noAccount->setObjectName(QStringLiteral("LoginBottomText"));
    bottomRow->addWidget(noAccount);
    auto *registerLink = new QPushButton(QStringLiteral("立即注册"), card);
    registerLink->setObjectName(QStringLiteral("LoginLink"));
    registerLink->setCursor(Qt::PointingHandCursor);
    registerLink->setFlat(true);
    connect(registerLink, &QPushButton::clicked, this, [this] {
        Dialog::info(this, QStringLiteral("注册账号"),
                     QStringLiteral("当前版本暂未开放在线注册，敬请期待。"));
    });
    bottomRow->addWidget(registerLink);
    bottomRow->addStretch(1);
    cardLayout->addLayout(bottomRow);
    cardLayout->addSpacing(16);

    auto *hint = new QLabel(QStringLiteral("演示登录：输入任意账号与密码即可进入"), card);
    hint->setObjectName(QStringLiteral("LoginHint"));
    hint->setAlignment(Qt::AlignCenter);
    cardLayout->addWidget(hint);

    mainLayout->addWidget(card, 0, Qt::AlignHCenter);
    mainLayout->addStretch(1);
    outer->addWidget(main, 6);

    // 读取“记住账号”设置
    QSettings settings;
    const bool remember = settings.value(QStringLiteral("login/remember"), false).toBool();
    m_remember->setChecked(remember);
    if (remember)
        m_userEdit->setText(settings.value(QStringLiteral("login/username")).toString());

    connect(m_userEdit, &QLineEdit::returnPressed, this, [this] {
        if (m_passwordEdit->text().isEmpty())
            m_passwordEdit->setFocus();
        else
            attemptLogin();
    });
    connect(m_passwordEdit, &QLineEdit::returnPressed, this, &LoginPage::attemptLogin);
    connect(m_userEdit, &QLineEdit::textChanged, this, [this](const QString &) { clearError(); });
    connect(m_passwordEdit, &QLineEdit::textChanged, this, [this](const QString &) { clearError(); });
}

QString LoginPage::username() const
{
    return m_userEdit ? m_userEdit->text().trimmed() : QString();
}

void LoginPage::resetForShow()
{
    clearError();
    if (m_userEdit) {
        const QString savedUser = m_userEdit->text();
        if (savedUser.isEmpty())
            m_userEdit->setFocus();
        else if (m_passwordEdit && m_passwordEdit->text().isEmpty())
            m_passwordEdit->setFocus();
    }
}

void LoginPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    resetForShow();
}

void LoginPage::showError(const QString &message)
{
    if (m_error)
        m_error->setText(message);
}

void LoginPage::clearError()
{
    if (m_error && !m_error->text().isEmpty())
        m_error->clear();
}

void LoginPage::togglePasswordVisibility()
{
    m_passwordVisible = !m_passwordVisible;
    m_passwordEdit->setEchoMode(m_passwordVisible ? QLineEdit::Normal : QLineEdit::Password);
    if (m_eyeAction) {
        m_eyeAction->setIcon(QIcon(svgicons::pixmap(
            m_passwordVisible ? QStringLiteral("eye-off") : QStringLiteral("eye"),
            16, svgicons::normalColor())));
        m_eyeAction->setToolTip(m_passwordVisible ? QStringLiteral("隐藏密码")
                                                  : QStringLiteral("显示密码"));
    }
    m_passwordEdit->setFocus();
}

void LoginPage::attemptLogin()
{
    const QString user = m_userEdit->text().trimmed();
    const QString password = m_passwordEdit->text();
    if (user.isEmpty()) {
        showError(QStringLiteral("请输入账号或邮箱"));
        m_userEdit->setFocus();
        return;
    }
    if (password.isEmpty()) {
        showError(QStringLiteral("请输入密码"));
        m_passwordEdit->setFocus();
        return;
    }

    clearError();
    QSettings settings;
    const bool remember = m_remember && m_remember->isChecked();
    settings.setValue(QStringLiteral("login/remember"), remember);
    if (remember)
        settings.setValue(QStringLiteral("login/username"), user);
    else
        settings.remove(QStringLiteral("login/username"));
    emit loginSucceeded(user);
}
