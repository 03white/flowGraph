#include "LoginPage.h"

#include "ui/component/container/Card.h"
#include "ui/component/popup/Dialog.h"
#include "ui/component/icon/SvgIcon.h"

#include <QAction>
#include <QButtonGroup>
#include <QCheckBox>
#include <QColor>
#include <QElapsedTimer>
#include <QFont>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QShowEvent>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QtMath>

#include <cmath>

namespace {

constexpr int kShellWidth = 760;
constexpr int kShellHeight = 450;

const char *kLoginStyle = R"(
QWidget#LoginPage { background: #FFFFFF; }
QWidget#LoginRight { background: transparent; }
QLabel#LoginTitle { color: #1F2329; font-size: 19px; font-weight: 600; }
QLabel#LoginSubTitle { color: #86909C; font-size: 12px; }
QLabel#LoginFieldLabel { color: #4E5969; font-size: 12px; font-weight: 500; }
QLabel#LoginError { color: #F53F3F; font-size: 11px; }
QLabel#LoginInfo { color: #3668D8; font-size: 11px; }
QLabel#LoginHint { color: #A2A7AF; font-size: 11px; }
QLabel#LoginBottomText { color: #86909C; font-size: 12px; }
QLineEdit#LoginInput, QLineEdit#LoginEmailInput, QLineEdit#LoginCodeInput {
    background: #F7F8FA; color: #1F2329; border: 1px solid #E5E6EB; border-radius: 6px;
    padding: 0px 10px; font-size: 13px; min-height: 34px;
}
QLineEdit#LoginInput:hover, QLineEdit#LoginEmailInput:hover, QLineEdit#LoginCodeInput:hover {
    border-color: #C9CDD4;
}
QLineEdit#LoginInput:focus, QLineEdit#LoginEmailInput:focus, QLineEdit#LoginCodeInput:focus {
    background: #FFFFFF; border-color: #4A7AF0;
}
QCheckBox#LoginRemember { color: #4E5969; font-size: 12px; spacing: 6px; }
QCheckBox#LoginRemember::indicator {
    width: 14px; height: 14px; border: 1px solid #C9CDD4; border-radius: 3px;
    background: #FFFFFF;
}
QCheckBox#LoginRemember::indicator:hover { border-color: #4A7AF0; }
QCheckBox#LoginRemember::indicator:checked {
    background: #4A7AF0; border-color: #4A7AF0;
    image: url(:/icons/ui/check-white.svg);
}
QPushButton#LoginBtn, QPushButton#LoginEmailButton {
    background: #4A7AF0; color: #FFFFFF; border: none; border-radius: 6px;
    font-size: 13px; font-weight: 600; padding: 0px;
}
QPushButton#LoginBtn:hover, QPushButton#LoginEmailButton:hover { background: #3E6CE0; }
QPushButton#LoginBtn:pressed, QPushButton#LoginEmailButton:pressed { background: #3668D8; }
QPushButton#LoginBtn:disabled, QPushButton#LoginEmailButton:disabled { background: #A9BFF5; }
QPushButton#LoginLink {
    background: transparent; border: none; color: #4A7AF0; font-size: 12px; padding: 0px;
}
QPushButton#LoginLink:hover { color: #3668D8; }
QPushButton#LoginLink:pressed { color: #2C57BE; }
QPushButton#LoginMethodTab {
    background: transparent; border: none; border-bottom: 2px solid transparent;
    color: #4E5969; font-size: 12px; padding: 0px 0px 6px 0px; font-weight: 400;
}
QPushButton#LoginMethodTab:hover { color: #1F2329; }
QPushButton#LoginMethodTab:checked {
    color: #3668D8; font-weight: 600; border-bottom: 2px solid #3668D8;
}
QPushButton#LoginCodeButton, QPushButton#LoginQrDemoButton {
    background: #FFFFFF; color: #3668D8; border: 1px solid #C9D8FA; border-radius: 6px;
    font-size: 12px; padding: 0px;
}
QPushButton#LoginCodeButton:hover, QPushButton#LoginQrDemoButton:hover { background: #F2F6FF; }
QPushButton#LoginCodeButton:pressed, QPushButton#LoginQrDemoButton:pressed { background: #E4EDFF; }
QPushButton#LoginCodeButton:disabled { color: #A9BFF5; border-color: #E5E6EB; }
QPushButton#LoginWechatButton {
    background: #07C160; color: #FFFFFF; border: none; border-radius: 6px;
    font-size: 13px; font-weight: 600; padding: 0px;
}
QPushButton#LoginWechatButton:hover { background: #06AD56; }
QPushButton#LoginWechatButton:pressed { background: #059B4C; }
QPushButton#LoginQqButton {
    background: #12B7F5; color: #FFFFFF; border: none; border-radius: 6px;
    font-size: 13px; font-weight: 600; padding: 0px;
}
QPushButton#LoginQqButton:hover { background: #0FA6DD; }
QPushButton#LoginQqButton:pressed { background: #0C95C7; }
)";

// 左侧流程图动画：节点依次点亮，流光粒子沿连线移动，表达“流程逐步推进”。
class LoginFlowCanvas : public QWidget
{
public:
    explicit LoginFlowCanvas(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setFixedWidth(300);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
        setAttribute(Qt::WA_TransparentForMouseEvents, true);

        m_clock.start();
        m_timer.setInterval(33);
        connect(&m_timer, &QTimer::timeout, this, QOverload<>::of(&QWidget::update));
        m_timer.start();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const qreal w = width();
        const qreal h = height();

        // 仅左侧两角圆角，与右侧白色区域自然衔接
        QPainterPath shape;
        shape.moveTo(15, 0);
        shape.lineTo(w, 0);
        shape.lineTo(w, h);
        shape.lineTo(15, h);
        shape.quadTo(0, h, 0, h - 15);
        shape.lineTo(0, 15);
        shape.quadTo(0, 0, 15, 0);
        shape.closeSubpath();

        p.save();
        p.setClipPath(shape);

        // 白色背景 + 极淡蓝色光斑（保持整体白底，不使用蓝色大色块）
        p.fillPath(shape, QColor(0xFF, 0xFF, 0xFF));

        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0x4A, 0x7A, 0xF0, 12));
        p.drawEllipse(QPointF(w * 0.88, h * 0.10), 150, 150);
        p.setBrush(QColor(0x4A, 0x7A, 0xF0, 8));
        p.drawEllipse(QPointF(w * 0.08, h * 0.92), 170, 170);

        // 点阵网格背景
        p.setBrush(QColor(0xE5, 0xE6, 0xEB, 190));
        for (qreal gy = 84; gy < h - 30; gy += 26) {
            for (qreal gx = 22; gx < w - 14; gx += 26)
                p.drawEllipse(QPointF(gx, gy), 1.0, 1.0);
        }

        // 左栏与右侧表单之间的分隔线
        p.setPen(QPen(QColor(0xEE, 0xF0, 0xF3), 1));
        p.drawLine(QPointF(w - 0.5, 0), QPointF(w - 0.5, h));

        drawBrand(p, w);
        drawFlow(p, w, h);
        p.restore();
    }

private:
    void drawBrand(QPainter &p, qreal w)
    {
        Q_UNUSED(w)
        const QPixmap logo = QIcon(QStringLiteral(":/appicon.png")).pixmap(22, 22);
        if (!logo.isNull())
            p.drawPixmap(QRect(20, 18, 22, 22), logo);

        QFont brandFont = font();
        brandFont.setPixelSize(16);
        brandFont.setWeight(QFont::DemiBold);
        p.setFont(brandFont);
        p.setPen(QColor(0x1F, 0x23, 0x29));
        p.drawText(QPointF(49, 34), QStringLiteral("FGS"));

        QFont tagFont = font();
        tagFont.setPixelSize(11);
        p.setFont(tagFont);
        p.setPen(QColor(0x86, 0x90, 0x9C));
        p.drawText(QPointF(20, 58), QStringLiteral("让每一步流程清晰可见"));
    }

    void drawFlow(QPainter &p, qreal w, qreal h)
    {
        const qreal cx = w * 0.5;
        const qreal top = 106;
        const qreal bottom = h - 70;
        const qreal gap = (bottom - top) / 3.0;
        const qreal cy[4] = {top, top + gap, top + gap * 2, bottom};

        struct NodeSpec {
            qreal w;
            qreal h;
            const char *label;
            bool diamond;
        };
        const NodeSpec specs[4] = {
            {96, 32, "开始", false},
            {132, 40, "梳理需求", false},
            {112, 60, "评审通过", true},
            {132, 40, "发布协作", false},
        };

        qreal nodeTop[4];
        qreal nodeBottom[4];
        for (int i = 0; i < 4; ++i) {
            nodeTop[i] = cy[i] - specs[i].h / 2.0;
            nodeBottom[i] = cy[i] + specs[i].h / 2.0;
        }

        const qreal elapsedSec = m_clock.elapsed() / 1000.0;
        const qreal cycle = std::fmod(elapsedSec / 7.0, 1.0);
        const qreal scaled = cycle * 4.0;
        const int activeIndex = qMin(3, int(scaled));
        const qreal local = scaled - activeIndex;
        const qreal pulse = 0.35 + 0.65 * qSin(local * M_PI);

        // 连接线 + 流动虚线 + 箭头
        for (int i = 0; i < 3; ++i) {
            const qreal y1 = nodeBottom[i];
            const qreal y2 = nodeTop[i + 1];
            QPen basePen(QColor(0xD9, 0xDE, 0xE8), 2.0);
            basePen.setCapStyle(Qt::RoundCap);
            p.setPen(basePen);
            p.drawLine(QPointF(cx, y1), QPointF(cx, y2 - 6));

            QPen dashPen(QColor(0x7F, 0xA3, 0xEC), 2.0);
            dashPen.setCapStyle(Qt::RoundCap);
            QList<qreal> pattern;
            pattern << 2.0 << 6.0;
            dashPen.setDashPattern(pattern);
            dashPen.setDashOffset(-elapsedSec * 26.0);
            p.setPen(dashPen);
            p.drawLine(QPointF(cx, y1), QPointF(cx, y2 - 6));

            QPolygonF arrow;
            arrow << QPointF(cx - 4.2, y2 - 7.5) << QPointF(cx + 4.2, y2 - 7.5)
                  << QPointF(cx, y2 - 1.0);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0xB9, 0xC3, 0xD3));
            p.drawPolygon(arrow);
        }

        // 当前推进中的流光粒子
        if (activeIndex < 3) {
            const qreal raw = qBound(0.0, (local - 0.06) / 0.86, 1.0);
            const qreal ease = raw < 0.5 ? 2.0 * raw * raw
                                         : 1.0 - std::pow(-2.0 * raw + 2.0, 2.0) / 2.0;
            const qreal py = nodeBottom[activeIndex]
                             + (nodeTop[activeIndex + 1] - nodeBottom[activeIndex]) * ease;
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x36, 0x68, 0xD8, 42));
            p.drawEllipse(QPointF(cx, py), 8.0, 8.0);
            p.setBrush(QColor(0x36, 0x68, 0xD8));
            p.drawEllipse(QPointF(cx, py), 3.2, 3.2);
        }

        // 节点
        for (int i = 0; i < 4; ++i) {
            const qreal glow = (i == activeIndex) ? pulse : 0.0;
            const QColor fill(int(255 - 21 * glow), int(255 - 14 * glow), 255);
            const QColor stroke(int(214 - 140 * glow), int(220 - 98 * glow),
                                int(232 - 8 * glow));
            const QRectF rect(cx - specs[i].w / 2.0, cy[i] - specs[i].h / 2.0,
                              specs[i].w, specs[i].h);

            p.setPen(Qt::NoPen);
            if (glow > 0.01) {
                p.setBrush(QColor(0x4A, 0x7A, 0xF0, int(26 * glow)));
                if (specs[i].diamond) {
                    QPolygonF outer;
                    outer << QPointF(cx, rect.top() - 6) << QPointF(rect.right() + 9, cy[i])
                          << QPointF(cx, rect.bottom() + 6) << QPointF(rect.left() - 9, cy[i]);
                    p.drawPolygon(outer);
                } else {
                    p.drawRoundedRect(rect.adjusted(-5, -5, 5, 5), 15, 15);
                }
            }

            p.setBrush(fill);
            p.setPen(QPen(stroke, 1.4 + 0.9 * glow));
            if (specs[i].diamond) {
                QPolygonF diamond;
                diamond << QPointF(cx, rect.top()) << QPointF(rect.right(), cy[i])
                        << QPointF(cx, rect.bottom()) << QPointF(rect.left(), cy[i]);
                p.drawPolygon(diamond);
            } else {
                const qreal radius = (i == 0) ? rect.height() / 2.0 : 7.0;
                p.drawRoundedRect(rect, radius, radius);
            }

            QFont labelFont = font();
            labelFont.setPixelSize(12);
            labelFont.setWeight(QFont::Medium);
            p.setFont(labelFont);
            p.setPen(QColor(int(78 - 47 * glow), int(89 - 54 * glow),
                            int(105 - 64 * glow)));
            p.drawText(rect, Qt::AlignCenter,
                       QString::fromUtf8(specs[i].label));
        }

        // 底部说明
        QFont footFont = font();
        footFont.setPixelSize(10);
        p.setFont(footFont);
        p.setPen(QColor(0xA2, 0xA7, 0xAF));
        p.drawText(QRectF(0, h - 30, w, 16), Qt::AlignCenter,
                   QStringLiteral("FGS · 轻量专业流程图工具"));
    }

    QElapsedTimer m_clock;
    QTimer m_timer;
};

// 扫码页二维码示意（演示占位，带扫描线动画）
class LoginQrWidget : public QWidget
{
public:
    explicit LoginQrWidget(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setFixedSize(148, 148);
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        m_clock.start();
        m_timer.setInterval(33);
        connect(&m_timer, &QTimer::timeout, this, QOverload<>::of(&QWidget::update));
        m_timer.start();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRectF frame = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        const QPainterPath clipPath = [&] {
            QPainterPath path;
            path.addRoundedRect(frame, 10, 10);
            return path;
        }();

        p.setPen(QPen(QColor(0xE5, 0xE6, 0xEB), 1));
        p.setBrush(Qt::white);
        p.drawPath(clipPath);

        p.save();
        p.setClipPath(clipPath);

        constexpr int modules = 25;
        constexpr qreal margin = 12.0;
        const qreal cell = (width() - margin * 2.0) / modules;
        const QColor dark(0x1F, 0x23, 0x29);

        auto isFinder = [](int r, int c, int &fr, int &fc) {
            const int zones[3][2] = {{0, 0}, {0, 18}, {18, 0}};
            for (const auto &zone : zones) {
                if (r >= zone[0] && r < zone[0] + 7 && c >= zone[1] && c < zone[1] + 7) {
                    fr = r - zone[0];
                    fc = c - zone[1];
                    return true;
                }
            }
            return false;
        };

        auto isFinderDark = [](int r, int c) {
            return r == 0 || r == 6 || c == 0 || c == 6 || (r >= 2 && r <= 4 && c >= 2 && c <= 4);
        };

        p.setPen(Qt::NoPen);
        for (int r = 0; r < modules; ++r) {
            for (int c = 0; c < modules; ++c) {
                int fr = 0, fc = 0;
                bool on = false;
                if (isFinder(r, c, fr, fc)) {
                    on = isFinderDark(fr, fc);
                } else if (r >= 9 && r <= 15 && c >= 9 && c <= 15) {
                    on = false; // 中心留给 logo
                } else {
                    const int hash = (r * 37 + c * 17 + r * c * 7 + (r ^ c) * 3) % 11;
                    on = hash < 5;
                }
                if (on) {
                    p.fillRect(QRectF(margin + c * cell, margin + r * cell, cell + 0.2, cell + 0.2),
                               dark);
                }
            }
        }

        // 中心 FGS 标记
        const QRectF center(width() / 2.0 - 13, height() / 2.0 - 13, 26, 26);
        QLinearGradient lg(center.topLeft(), center.bottomRight());
        lg.setColorAt(0.0, QColor(0x4F, 0x7D, 0xFF));
        lg.setColorAt(1.0, QColor(0x36, 0x68, 0xD8));
        p.setPen(Qt::NoPen);
        p.setBrush(lg);
        p.drawRoundedRect(center, 6, 6);
        QFont lf = font();
        lf.setPixelSize(13);
        lf.setWeight(QFont::Bold);
        p.setFont(lf);
        p.setPen(Qt::white);
        p.drawText(center, Qt::AlignCenter, QStringLiteral("F"));

        // 扫描线
        const qreal scanT = std::fmod(m_clock.elapsed() / 2200.0, 1.0);
        const qreal scanY = margin + scanT * (height() - margin * 2.0);
        QLinearGradient scan(0, scanY - 7, 0, scanY + 7);
        scan.setColorAt(0.0, QColor(54, 104, 216, 0));
        scan.setColorAt(0.5, QColor(54, 104, 216, 80));
        scan.setColorAt(1.0, QColor(54, 104, 216, 0));
        p.fillRect(QRectF(margin, scanY - 7, width() - margin * 2.0, 14), scan);
        p.setPen(QPen(QColor(54, 104, 216, 200), 1.6));
        p.drawLine(QPointF(margin, scanY), QPointF(width() - margin, scanY));

        p.restore();
    }

private:
    QElapsedTimer m_clock;
    QTimer m_timer;
};

QLabel *makeFieldLabel(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("LoginFieldLabel"));
    return label;
}

QLabel *makeTitle(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("LoginTitle"));
    return label;
}

QLabel *makeSubTitle(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("LoginSubTitle"));
    return label;
}

QPushButton *makeLinkButton(const QString &text, QWidget *parent)
{
    auto *button = new QPushButton(text, parent);
    button->setObjectName(QStringLiteral("LoginLink"));
    button->setCursor(Qt::PointingHandCursor);
    button->setFlat(true);
    return button;
}

} // namespace

LoginPage::LoginPage(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("LoginPage"));
    setStyleSheet(QString::fromUtf8(kLoginStyle));

    m_codeTimer = new QTimer(this);
    m_codeTimer->setInterval(1000);
    connect(m_codeTimer, &QTimer::timeout, this, [this] {
        if (m_codeCountdown > 0)
            --m_codeCountdown;
        if (m_codeCountdown <= 0) {
            m_codeTimer->stop();
            updateEmailButtons();
        } else {
            updateEmailButtons();
        }
    });

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(20, 20, 20, 20);
    outer->setSpacing(0);
    outer->addStretch(1);

    auto *row = new QHBoxLayout;
    row->setSpacing(0);
    row->addStretch(1);

    auto *shell = new Card(this);
    shell->setObjectName(QStringLiteral("LoginShell"));
    shell->setRadius(16);
    shell->setFixedSize(kShellWidth, kShellHeight);
    auto *shellLayout = new QHBoxLayout(shell);
    shellLayout->setContentsMargins(1, 1, 1, 1);
    shellLayout->setSpacing(0);

    // ---------------- 左侧：流程图动画 ----------------
    auto *hero = new LoginFlowCanvas(shell);
    shellLayout->addWidget(hero);

    // ---------------- 右侧：四种登录方式 ----------------
    auto *right = new QWidget(shell);
    right->setObjectName(QStringLiteral("LoginRight"));
    auto *rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(32, 22, 32, 18);
    rightLayout->setSpacing(0);

    auto *tabsRow = new QHBoxLayout;
    tabsRow->setContentsMargins(0, 0, 0, 0);
    tabsRow->setSpacing(2);
    m_methodGroup = new QButtonGroup(this);
    m_methodGroup->setExclusive(true);
    const QStringList methodNames = {
        QStringLiteral("账号密码"),
        QStringLiteral("邮箱登录"),
        QStringLiteral("扫码登录"),
        QStringLiteral("微信/QQ"),
    };
    for (int i = 0; i < methodNames.size(); ++i) {
        auto *tab = new QPushButton(methodNames.at(i), right);
        tab->setObjectName(QStringLiteral("LoginMethodTab"));
        tab->setCheckable(true);
        tab->setCursor(Qt::PointingHandCursor);
        tab->setFixedHeight(32);
        tab->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        tab->setFlat(true);
        m_methodGroup->addButton(tab, i);
        tabsRow->addWidget(tab, 1);
    }
    m_methodGroup->button(0)->setChecked(true);
    connect(m_methodGroup, &QButtonGroup::idClicked, this, &LoginPage::setMethod);
    rightLayout->addLayout(tabsRow);
    rightLayout->addSpacing(14);

    m_methodStack = new QStackedWidget(right);
    m_methodStack->setObjectName(QStringLiteral("LoginMethodStack"));
    auto *accountPage = new QWidget(m_methodStack);
    auto *emailPage = new QWidget(m_methodStack);
    auto *qrPage = new QWidget(m_methodStack);
    auto *thirdPartyPage = new QWidget(m_methodStack);
    buildAccountPage(accountPage);
    buildEmailPage(emailPage);
    buildQrPage(qrPage);
    buildThirdPartyPage(thirdPartyPage);
    m_methodStack->addWidget(accountPage);
    m_methodStack->addWidget(emailPage);
    m_methodStack->addWidget(qrPage);
    m_methodStack->addWidget(thirdPartyPage);
    rightLayout->addWidget(m_methodStack, 1);
    rightLayout->addSpacing(8);

    auto *hint = new QLabel(QStringLiteral("演示环境：任意账号密码 / 邮箱验证码均可登录"), right);
    hint->setObjectName(QStringLiteral("LoginHint"));
    hint->setAlignment(Qt::AlignCenter);
    rightLayout->addWidget(hint);

    shellLayout->addWidget(right, 1);
    row->addWidget(shell, 0, Qt::AlignCenter);
    row->addStretch(1);
    outer->addLayout(row);
    outer->addStretch(1);

}

void LoginPage::buildAccountPage(QWidget *page)
{
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    layout->addWidget(makeTitle(QStringLiteral("账号密码登录"), page));
    layout->addSpacing(4);
    layout->addWidget(makeSubTitle(QStringLiteral("使用 FGS 账号登录，继续你的流程图创作"), page));
    layout->addSpacing(14);

    auto *userLabel = makeFieldLabel(QStringLiteral("账号 / 邮箱"), page);
    layout->addWidget(userLabel);
    layout->addSpacing(4);
    m_userEdit = new QLineEdit(page);
    m_userEdit->setObjectName(QStringLiteral("LoginInput"));
    m_userEdit->setPlaceholderText(QStringLiteral("请输入账号或邮箱"));
    m_userEdit->setClearButtonEnabled(true);
    m_userEdit->setFixedHeight(36);
    m_userEdit->addAction(QIcon(svgicons::pixmap(QStringLiteral("user"), 16,
                                                 svgicons::normalColor())),
                          QLineEdit::LeadingPosition);
    userLabel->setBuddy(m_userEdit);
    layout->addWidget(m_userEdit);
    layout->addSpacing(10);

    auto *pwdLabel = makeFieldLabel(QStringLiteral("密码"), page);
    layout->addWidget(pwdLabel);
    layout->addSpacing(4);
    m_passwordEdit = new QLineEdit(page);
    m_passwordEdit->setObjectName(QStringLiteral("LoginInput"));
    m_passwordEdit->setPlaceholderText(QStringLiteral("请输入密码"));
    m_passwordEdit->setEchoMode(QLineEdit::Password);
    m_passwordEdit->setFixedHeight(36);
    m_passwordEdit->addAction(QIcon(svgicons::pixmap(QStringLiteral("lock"), 16,
                                                     svgicons::normalColor())),
                              QLineEdit::LeadingPosition);
    m_eyeAction = m_passwordEdit->addAction(
        QIcon(svgicons::pixmap(QStringLiteral("eye"), 16, svgicons::normalColor())),
        QLineEdit::TrailingPosition);
    m_eyeAction->setToolTip(QStringLiteral("显示密码"));
    connect(m_eyeAction, &QAction::triggered, this, &LoginPage::togglePasswordVisibility);
    pwdLabel->setBuddy(m_passwordEdit);
    layout->addWidget(m_passwordEdit);
    layout->addSpacing(8);

    auto *optionsRow = new QHBoxLayout;
    optionsRow->setSpacing(8);
    m_remember = new QCheckBox(QStringLiteral("记住账号"), page);
    m_remember->setObjectName(QStringLiteral("LoginRemember"));
    m_remember->setCursor(Qt::PointingHandCursor);
    optionsRow->addWidget(m_remember);
    optionsRow->addStretch(1);
    auto *forgot = makeLinkButton(QStringLiteral("忘记密码？"), page);
    connect(forgot, &QPushButton::clicked, this, [this] {
        Dialog::info(this, QStringLiteral("忘记密码"),
                     QStringLiteral("当前版本暂未开放密码找回，请使用邮箱验证码登录。"));
    });
    optionsRow->addWidget(forgot);
    layout->addLayout(optionsRow);
    layout->addSpacing(4);

    m_accountError = new QLabel(page);
    m_accountError->setObjectName(QStringLiteral("LoginError"));
    m_accountError->setFixedHeight(16);
    m_accountError->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    layout->addWidget(m_accountError);
    layout->addSpacing(4);

    m_loginButton = new QPushButton(QStringLiteral("登 录"), page);
    m_loginButton->setObjectName(QStringLiteral("LoginBtn"));
    m_loginButton->setCursor(Qt::PointingHandCursor);
    m_loginButton->setDefault(true);
    m_loginButton->setAutoDefault(true);
    m_loginButton->setFixedHeight(38);
    connect(m_loginButton, &QPushButton::clicked, this, &LoginPage::attemptAccountLogin);
    layout->addWidget(m_loginButton);
    layout->addSpacing(10);

    auto *bottomRow = new QHBoxLayout;
    bottomRow->setSpacing(4);
    bottomRow->addStretch(1);
    auto *noAccount = new QLabel(QStringLiteral("还没有账号？"), page);
    noAccount->setObjectName(QStringLiteral("LoginBottomText"));
    bottomRow->addWidget(noAccount);
    auto *registerLink = makeLinkButton(QStringLiteral("立即注册"), page);
    connect(registerLink, &QPushButton::clicked, this, [this] {
        Dialog::info(this, QStringLiteral("注册账号"),
                     QStringLiteral("当前版本暂未开放在线注册，敬请期待。"));
    });
    bottomRow->addWidget(registerLink);
    bottomRow->addStretch(1);
    layout->addLayout(bottomRow);
    layout->addStretch(1);

    connect(m_userEdit, &QLineEdit::returnPressed, this, [this] {
        if (m_passwordEdit->text().isEmpty())
            m_passwordEdit->setFocus();
        else
            attemptAccountLogin();
    });
    connect(m_passwordEdit, &QLineEdit::returnPressed, this, &LoginPage::attemptAccountLogin);
    connect(m_userEdit, &QLineEdit::textChanged, this, [this](const QString &) {
        if (m_accountError && !m_accountError->text().isEmpty())
            m_accountError->clear();
    });
    connect(m_passwordEdit, &QLineEdit::textChanged, this, [this](const QString &) {
        if (m_accountError && !m_accountError->text().isEmpty())
            m_accountError->clear();
    });
}

void LoginPage::buildEmailPage(QWidget *page)
{
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    layout->addWidget(makeTitle(QStringLiteral("邮箱登录"), page));
    layout->addSpacing(4);
    layout->addWidget(makeSubTitle(QStringLiteral("使用邮箱验证码快捷登录，无需记忆密码"), page));
    layout->addSpacing(14);

    auto *emailLabel = makeFieldLabel(QStringLiteral("邮箱地址"), page);
    layout->addWidget(emailLabel);
    layout->addSpacing(4);
    m_emailEdit = new QLineEdit(page);
    m_emailEdit->setObjectName(QStringLiteral("LoginEmailInput"));
    m_emailEdit->setPlaceholderText(QStringLiteral("name@example.com"));
    m_emailEdit->setClearButtonEnabled(true);
    m_emailEdit->setFixedHeight(36);
    m_emailEdit->addAction(QIcon(svgicons::pixmap(QStringLiteral("mail"), 16,
                                                  svgicons::normalColor())),
                           QLineEdit::LeadingPosition);
    emailLabel->setBuddy(m_emailEdit);
    layout->addWidget(m_emailEdit);
    layout->addSpacing(10);

    layout->addWidget(makeFieldLabel(QStringLiteral("验证码"), page));
    layout->addSpacing(4);
    auto *codeRow = new QHBoxLayout;
    codeRow->setSpacing(8);
    m_codeEdit = new QLineEdit(page);
    m_codeEdit->setObjectName(QStringLiteral("LoginCodeInput"));
    m_codeEdit->setPlaceholderText(QStringLiteral("请输入 6 位验证码"));
    m_codeEdit->setMaxLength(6);
    m_codeEdit->setFixedHeight(36);
    m_codeButton = new QPushButton(QStringLiteral("获取验证码"), page);
    m_codeButton->setObjectName(QStringLiteral("LoginCodeButton"));
    m_codeButton->setCursor(Qt::PointingHandCursor);
    m_codeButton->setFixedSize(100, 36);
    connect(m_codeButton, &QPushButton::clicked, this, &LoginPage::requestEmailCode);
    codeRow->addWidget(m_codeEdit, 1);
    codeRow->addWidget(m_codeButton);
    layout->addLayout(codeRow);
    layout->addSpacing(4);

    m_emailError = new QLabel(page);
    m_emailError->setObjectName(QStringLiteral("LoginError"));
    m_emailError->setFixedHeight(15);
    m_emailError->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    layout->addWidget(m_emailError);
    m_emailInfo = new QLabel(page);
    m_emailInfo->setObjectName(QStringLiteral("LoginInfo"));
    m_emailInfo->setFixedHeight(15);
    m_emailInfo->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    layout->addWidget(m_emailInfo);
    layout->addSpacing(6);

    m_emailLoginButton = new QPushButton(QStringLiteral("登 录"), page);
    m_emailLoginButton->setObjectName(QStringLiteral("LoginEmailButton"));
    m_emailLoginButton->setCursor(Qt::PointingHandCursor);
    m_emailLoginButton->setFixedHeight(38);
    connect(m_emailLoginButton, &QPushButton::clicked, this, &LoginPage::attemptEmailLogin);
    layout->addWidget(m_emailLoginButton);
    layout->addStretch(1);

    connect(m_codeEdit, &QLineEdit::returnPressed, this, &LoginPage::attemptEmailLogin);
    connect(m_emailEdit, &QLineEdit::returnPressed, this, [this] {
        if (m_codeEdit->text().trimmed().isEmpty())
            m_codeEdit->setFocus();
        else
            attemptEmailLogin();
    });
    connect(m_emailEdit, &QLineEdit::textChanged, this, [this](const QString &) {
        if (m_emailError && !m_emailError->text().isEmpty())
            m_emailError->clear();
    });
    connect(m_codeEdit, &QLineEdit::textChanged, this, [this](const QString &) {
        if (m_emailError && !m_emailError->text().isEmpty())
            m_emailError->clear();
    });
}

void LoginPage::buildQrPage(QWidget *page)
{
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    layout->addWidget(makeTitle(QStringLiteral("扫码登录"), page));
    layout->addSpacing(4);
    layout->addWidget(makeSubTitle(QStringLiteral("打开 FGS 移动端，扫一扫快速登录"), page));
    layout->addSpacing(10);

    m_qrView = new LoginQrWidget(page);
    layout->addWidget(m_qrView, 0, Qt::AlignHCenter);
    layout->addSpacing(8);

    auto *sub = new QLabel(QStringLiteral("二维码 2 分钟内有效，扫码后请在手机上确认"), page);
    sub->setObjectName(QStringLiteral("LoginHint"));
    sub->setAlignment(Qt::AlignCenter);
    layout->addWidget(sub);
    layout->addSpacing(8);

    auto *scanButton = new QPushButton(QStringLiteral("扫码登录暂未开放"), page);
    scanButton->setObjectName(QStringLiteral("LoginQrDemoButton"));
    scanButton->setCursor(Qt::PointingHandCursor);
    scanButton->setFixedHeight(36);
    connect(scanButton, &QPushButton::clicked, this, [this] {
        Dialog::info(this, QStringLiteral("扫码登录"), QStringLiteral("扫码登录暂未开放"));
    });
    layout->addWidget(scanButton);
    layout->addStretch(1);
}

void LoginPage::buildThirdPartyPage(QWidget *page)
{
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    layout->addWidget(makeTitle(QStringLiteral("微信 / QQ 登录"), page));
    layout->addSpacing(4);
    layout->addWidget(makeSubTitle(QStringLiteral("使用微信或 QQ 授权快捷登录 FGS"), page));
    layout->addSpacing(24);

    auto *wechatButton = new QPushButton(QStringLiteral("  微信登录"), page);
    wechatButton->setObjectName(QStringLiteral("LoginWechatButton"));
    wechatButton->setIcon(QIcon(svgicons::pixmap(QStringLiteral("wechat"), 18, Qt::white)));
    wechatButton->setIconSize(QSize(18, 18));
    wechatButton->setCursor(Qt::PointingHandCursor);
    wechatButton->setFixedHeight(40);
    connect(wechatButton, &QPushButton::clicked, this, [this] {
        Dialog::info(this, QStringLiteral("微信登录"), QStringLiteral("微信登录暂未开放"));
    });
    layout->addWidget(wechatButton);
    layout->addSpacing(12);

    auto *qqButton = new QPushButton(QStringLiteral("  QQ 登录"), page);
    qqButton->setObjectName(QStringLiteral("LoginQqButton"));
    qqButton->setIcon(QIcon(svgicons::pixmap(QStringLiteral("qq"), 18, Qt::white)));
    qqButton->setIconSize(QSize(18, 18));
    qqButton->setCursor(Qt::PointingHandCursor);
    qqButton->setFixedHeight(40);
    connect(qqButton, &QPushButton::clicked, this, [this] {
        Dialog::info(this, QStringLiteral("QQ 登录"), QStringLiteral("QQ 登录暂未开放"));
    });
    layout->addWidget(qqButton);
    layout->addSpacing(16);

    auto *hint = new QLabel(QStringLiteral("当前版本暂未开放第三方登录"), page);
    hint->setObjectName(QStringLiteral("LoginHint"));
    hint->setAlignment(Qt::AlignCenter);
    layout->addWidget(hint);
    layout->addStretch(1);
}

QString LoginPage::username() const
{
    if (m_method == 1 && m_emailEdit)
        return m_emailEdit->text().trimmed();
    return m_userEdit ? m_userEdit->text().trimmed() : QString();
}

void LoginPage::resetForShow()
{
    clearErrors();
    m_emailBusy = false;
    m_codeSentOnce = false;
    if (m_codeTimer && m_codeTimer->isActive()) {
        m_codeTimer->stop();
        m_codeCountdown = 0;
    }
    updateEmailButtons();
    if (m_passwordVisible && m_passwordEdit) {
        m_passwordVisible = false;
        m_passwordEdit->setEchoMode(QLineEdit::Password);
        if (m_eyeAction) {
            m_eyeAction->setIcon(QIcon(svgicons::pixmap(QStringLiteral("eye"), 16,
                                                        svgicons::normalColor())));
            m_eyeAction->setToolTip(QStringLiteral("显示密码"));
        }
    }

    if (m_method == 0 && m_userEdit) {
        if (m_userEdit->text().isEmpty())
            m_userEdit->setFocus();
        else if (m_passwordEdit && m_passwordEdit->text().isEmpty())
            m_passwordEdit->setFocus();
    } else if (m_method == 1 && m_emailEdit) {
        m_emailEdit->setFocus();
    }
}

void LoginPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    resetForShow();
}

void LoginPage::setMethod(int index)
{
    if (!m_methodStack || index < 0 || index >= m_methodStack->count())
        return;
    m_method = index;
    m_methodStack->setCurrentIndex(index);
    clearErrors();
    if (m_methodGroup && m_methodGroup->button(index))
        m_methodGroup->button(index)->setChecked(true);

    if (index == 0 && m_userEdit)
        m_userEdit->setFocus();
    else if (index == 1 && m_emailEdit)
        m_emailEdit->setFocus();
}

void LoginPage::showAccountError(const QString &message)
{
    if (m_accountError)
        m_accountError->setText(message);
}

void LoginPage::showEmailError(const QString &message)
{
    if (m_emailError)
        m_emailError->setText(message);
    if (m_emailInfo)
        m_emailInfo->clear();
}

void LoginPage::clearErrors()
{
    if (m_accountError)
        m_accountError->clear();
    if (m_emailError)
        m_emailError->clear();
    if (m_emailInfo)
        m_emailInfo->clear();
}

void LoginPage::updateEmailButtons()
{
    if (m_codeButton) {
        m_codeButton->setEnabled(!m_emailBusy && m_codeCountdown <= 0);
        if (m_emailBusy && m_codeCountdown <= 0)
            m_codeButton->setText(QStringLiteral("发送中..."));
        else if (m_codeCountdown > 0)
            m_codeButton->setText(QStringLiteral("%1s 后重发").arg(m_codeCountdown));
        else
            m_codeButton->setText(m_codeSentOnce ? QStringLiteral("重新获取")
                                                : QStringLiteral("获取验证码"));
    }
    if (m_emailLoginButton) {
        m_emailLoginButton->setEnabled(!m_emailBusy);
        m_emailLoginButton->setText(m_emailBusy ? QStringLiteral("登录中...")
                                                : QStringLiteral("登 录"));
    }
}

void LoginPage::togglePasswordVisibility()
{
    if (!m_passwordEdit)
        return;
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

void LoginPage::attemptAccountLogin()
{
    if (!m_userEdit || !m_passwordEdit)
        return;
    const QString user = m_userEdit->text().trimmed();
    const QString password = m_passwordEdit->text();
    if (user.isEmpty()) {
        showAccountError(QStringLiteral("请输入账号或邮箱"));
        m_userEdit->setFocus();
        return;
    }
    if (password.isEmpty()) {
        showAccountError(QStringLiteral("请输入密码"));
        m_passwordEdit->setFocus();
        return;
    }

    clearErrors();
    const bool remember = m_remember && m_remember->isChecked();
    emit rememberAccountRequested(remember, user);
    showAccountError(QStringLiteral("账号密码登录暂未开放，请使用邮箱验证码登录"));
}

void LoginPage::requestEmailCode()
{
    if (!m_emailEdit || m_emailBusy)
        return;
    const QString email = m_emailEdit->text().trimmed();
    static const QRegularExpression emailPattern(
        QStringLiteral("^[^@\\s]+@[^@\\s]+\\.[^@\\s]+$"));
    if (!emailPattern.match(email).hasMatch()) {
        showEmailError(QStringLiteral("请输入有效的邮箱地址"));
        m_emailEdit->setFocus();
        return;
    }

    clearErrors();
    m_emailBusy = true;
    updateEmailButtons();
    emit emailCodeRequested(EmailCodeRequest{email, QStringLiteral("login")});
}

void LoginPage::attemptEmailLogin()
{
    if (!m_emailEdit || !m_codeEdit || m_emailBusy)
        return;
    const QString email = m_emailEdit->text().trimmed();
    static const QRegularExpression emailPattern(
        QStringLiteral("^[^@\\s]+@[^@\\s]+\\.[^@\\s]+$"));
    if (!emailPattern.match(email).hasMatch()) {
        showEmailError(QStringLiteral("请输入有效的邮箱地址"));
        m_emailEdit->setFocus();
        return;
    }
    const QString code = m_codeEdit->text().trimmed();
    static const QRegularExpression codePattern(QStringLiteral("^\\d{6}$"));
    if (!codePattern.match(code).hasMatch()) {
        showEmailError(QStringLiteral("请输入 6 位数字验证码"));
        m_codeEdit->setFocus();
        return;
    }

    clearErrors();
    m_emailBusy = true;
    updateEmailButtons();
    emit emailLoginRequested(LoginEmailRequest{email, code, QStringLiteral("login")});
}

void LoginPage::onEmailCodeSent(const EmailCodeResult &result)
{
    m_emailBusy = false;
    m_codeSentOnce = true;
    m_codeCountdown = result.cooldownSeconds > 0 ? result.cooldownSeconds : 60;
    const int minutes = result.expiresIn > 0 ? qMax(1, result.expiresIn / 60) : 5;
    QString info = QStringLiteral("验证码已发送，%1 分钟内有效").arg(minutes);
    if (!result.devCode.isEmpty())
        info += QStringLiteral("；开发环境验证码：%1").arg(result.devCode);
    if (m_emailInfo)
        m_emailInfo->setText(info);
    if (m_codeTimer)
        m_codeTimer->start();
    updateEmailButtons();
    if (m_codeEdit)
        m_codeEdit->setFocus();
}

void LoginPage::onEmailCodeFailed(const QString &message)
{
    m_emailBusy = false;
    showEmailError(message);
    updateEmailButtons();
}

void LoginPage::onLoginFailed(const QString &message)
{
    m_emailBusy = false;
    showEmailError(message);
    updateEmailButtons();
}

void LoginPage::setEmailBusy(bool busy)
{
    m_emailBusy = busy;
    updateEmailButtons();
}

void LoginPage::setRememberedAccount(const QString &username, bool remember)
{
    if (m_remember)
        m_remember->setChecked(remember);
    if (remember && m_userEdit && m_userEdit->text().isEmpty())
        m_userEdit->setText(username);
}
