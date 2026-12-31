#include "HomePage.h"

#include "app/controllers/SettingsController.h"

#include "ui/component/button/IconButton.h"
#include "ui/view/AiAssistantPage.h"
#include "ui/component/icon/SvgIcon.h"

#include <QAbstractButton>
#include <QAction>
#include <QDateTime>
#include <QDir>
#include <QEnterEvent>
#include <QFileInfo>
#include <QFontMetrics>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLayoutItem>
#include <QLineEdit>
#include <QPainter>
#include <QPaintEvent>
#include <QPushButton>
#include <QScrollArea>
#include <QShowEvent>
#include <QStandardPaths>
#include <QVBoxLayout>

#include <cmath>

namespace {

// 用固定高度容器 + 手动几何排布"新建/打开"按钮：
// 避免 macOS 下 QPushButton 样式表与 QVBoxLayout 缓存高度不一致导致两按钮贴合/重叠。
class ActionButtonBox : public QWidget
{
public:
    ActionButtonBox(QPushButton *newBtn, QPushButton *openBtn, QWidget *parent)
        : QWidget(parent)
        , m_newBtn(newBtn)
        , m_openBtn(openBtn)
    {
        m_newBtn->setParent(this);
        m_openBtn->setParent(this);
        setFixedHeight(kNewHeight + kGap + kOpenHeight);
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        const int w = width();
        m_newBtn->setGeometry(0, 0, w, kNewHeight);
        m_openBtn->setGeometry(0, kNewHeight + kGap, w, kOpenHeight);
    }

private:
    static constexpr int kNewHeight = 36;
    static constexpr int kOpenHeight = 34;
    static constexpr int kGap = 8;
    QPushButton *m_newBtn = nullptr;
    QPushButton *m_openBtn = nullptr;
};

void clearLayout(QLayout *layout)
{
    if (!layout)
        return;
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
            delete item;
        } else if (QLayout *child = item->layout()) {
            // 子布局本身即 QLayoutItem，只删除一次，避免二次释放崩溃
            clearLayout(child);
            delete child;
        } else {
            delete item;
        }
    }
}

constexpr int kTablePadX = 12;

struct TableColumns
{
    int nameX = 0;
    int nameW = 0;
    int typeX = 0;
    int typeW = 0;
    int ownerX = 0;
    int ownerW = 0;
    int timeX = 0;
    int timeW = 0;
};

TableColumns computeTableColumns(int totalWidth)
{
    TableColumns c;
    const int inner = qMax(320, totalWidth - kTablePadX * 2);
    c.timeW = qBound(92, int(std::round(inner * 0.16)), 150);
    c.ownerW = qBound(92, int(std::round(inner * 0.19)), 180);
    c.typeW = qBound(84, int(std::round(inner * 0.18)), 160);
    c.nameW = qMax(140, inner - c.typeW - c.ownerW - c.timeW);

    c.nameX = kTablePadX;
    c.typeX = c.nameX + c.nameW + 12;
    c.ownerX = c.typeX + c.typeW;
    c.timeX = c.ownerX + c.ownerW;
    c.nameW = qMax(80, c.nameW - 12);
    return c;
}

QString currentOwnerName()
{
    QString user = qEnvironmentVariable("USERNAME").trimmed();
    if (user.isEmpty())
        user = qEnvironmentVariable("USER").trimmed();
    return user.isEmpty() ? QStringLiteral("本机用户") : user;
}

QString formatRelativeTime(const QDateTime &modified, bool exists)
{
    if (!exists || !modified.isValid())
        return QStringLiteral("—");
    const QDateTime now = QDateTime::currentDateTime();
    const qint64 secs = modified.secsTo(now);
    if (secs < 60)
        return QStringLiteral("刚刚");
    if (secs < 3600)
        return QStringLiteral("%1分钟前").arg(secs / 60);
    if (secs < 86400)
        return QStringLiteral("%1小时前").arg(secs / 3600);
    const qint64 days = secs / 86400;
    if (days <= 7)
        return QStringLiteral("%1天前").arg(days);
    return modified.toString(QStringLiteral("yyyy-MM-dd"));
}

// 首页文件表格列头（文件名 | 文件类型 | 拥有者 | 修改时间），与数据行共享同一列宽计算
class RecentTableHeader : public QWidget
{
public:
    explicit RecentTableHeader(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setObjectName(QStringLiteral("HomeRecentTableHeader"));
        setFixedHeight(30);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::TextAntialiasing, true);
        QFont f = font();
        f.setPixelSize(12);
        f.setWeight(QFont::Normal);
        p.setFont(f);
        p.setPen(QColor(0x86, 0x90, 0x9C));

        const TableColumns c = computeTableColumns(width());
        const int h = height();
        p.drawText(QRect(c.nameX, 0, c.nameW, h), Qt::AlignLeft | Qt::AlignVCenter,
                   QStringLiteral("文件名"));
        p.drawText(QRect(c.typeX, 0, c.typeW, h), Qt::AlignLeft | Qt::AlignVCenter,
                   QStringLiteral("文件类型"));
        p.drawText(QRect(c.ownerX, 0, c.ownerW, h), Qt::AlignLeft | Qt::AlignVCenter,
                   QStringLiteral("拥有者"));
        p.drawText(QRect(c.timeX, 0, c.timeW, h), Qt::AlignLeft | Qt::AlignVCenter,
                   QStringLiteral("修改时间"));
    }
};

// 首页无框文件表格行（对齐参考图：实心彩色图标 + 4 列文本 + 淡灰底分隔线 + 柔和圆角悬停态）
class RecentFileRow : public QAbstractButton
{
public:
    RecentFileRow(const QString &iconName, const QString &name, const QString &fileType,
                  const QString &owner, const QString &timeText, bool exists,
                  QWidget *parent = nullptr)
        : QAbstractButton(parent)
        , m_iconName(iconName)
        , m_name(name)
        , m_fileType(fileType)
        , m_owner(owner)
        , m_timeText(timeText)
        , m_exists(exists)
    {
        setObjectName(QStringLiteral("HomeRecentItem"));
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::NoFocus);
        setFixedHeight(50);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    QSize sizeHint() const override { return QSize(560, 50); }

protected:
    void enterEvent(QEnterEvent *event) override
    {
        m_hover = true;
        update();
        QAbstractButton::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override
    {
        m_hover = false;
        update();
        QAbstractButton::leaveEvent(event);
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing
                             | QPainter::SmoothPixmapTransform,
                         true);

        if (m_hover || isDown()) {
            p.setPen(Qt::NoPen);
            p.setBrush(isDown() ? QColor(0xE4, 0xE8, 0xF0) : QColor(0xEC, 0xEF, 0xF5));
            p.drawRoundedRect(QRectF(rect()).adjusted(0.0, 2.0, 0.0, -2.0), 6.0, 6.0);
        } else {
            p.setPen(QPen(QColor(0xEB, 0xEE, 0xF3), 1.0));
            p.drawLine(QPointF(kTablePadX, height() - 0.5),
                       QPointF(width() - kTablePadX, height() - 0.5));
        }

        const TableColumns c = computeTableColumns(width());
        const int h = height();

        // 图标 + 文件名
        constexpr int kIconSize = 22;
        const QPixmap pm = svgicons::pixmap(m_iconName, kIconSize, Qt::white);
        if (!pm.isNull()) {
            p.save();
            if (!m_exists)
                p.setOpacity(0.45);
            p.drawPixmap(QPointF(c.nameX, (h - kIconSize) / 2.0), pm);
            p.restore();
        }

        QFont nameFont = font();
        nameFont.setPixelSize(13);
        nameFont.setWeight(QFont::Normal);
        p.setFont(nameFont);
        p.setPen(m_exists ? QColor(0x1F, 0x23, 0x29) : QColor(0x9A, 0xA1, 0xAC));
        const int textX = c.nameX + kIconSize + 10;
        const int textW = qMax(40, c.nameW - kIconSize - 10);
        const QString displayName = m_exists ? m_name : (m_name + QStringLiteral("（文件不存在）"));
        const QString elidedName = QFontMetrics(nameFont).elidedText(displayName, Qt::ElideRight,
                                                                     textW);
        p.drawText(QRect(textX, 0, textW, h), Qt::AlignLeft | Qt::AlignVCenter, elidedName);

        // 文件类型 / 拥有者 / 修改时间
        QFont metaFont = font();
        metaFont.setPixelSize(13);
        metaFont.setWeight(QFont::Normal);
        p.setFont(metaFont);
        p.setPen(QColor(0x86, 0x90, 0x9C));
        const QFontMetrics metaFm(metaFont);
        p.drawText(QRect(c.typeX, 0, c.typeW, h), Qt::AlignLeft | Qt::AlignVCenter,
                   metaFm.elidedText(m_fileType, Qt::ElideRight, c.typeW));
        p.drawText(QRect(c.ownerX, 0, c.ownerW, h), Qt::AlignLeft | Qt::AlignVCenter,
                   metaFm.elidedText(m_owner, Qt::ElideRight, c.ownerW));
        p.drawText(QRect(c.timeX, 0, c.timeW, h), Qt::AlignLeft | Qt::AlignVCenter,
                   metaFm.elidedText(m_timeText, Qt::ElideRight, c.timeW));
    }

private:
    QString m_iconName;
    QString m_name;
    QString m_fileType;
    QString m_owner;
    QString m_timeText;
    bool m_exists = true;
    bool m_hover = false;
};

const char *kHomeStyle = R"(
QWidget#HomePage { background: #F5F6F8; }
QWidget#HomeSide { background: #FFFFFF; border-right: 1px solid #E8EBF0; }
QWidget#HomeMain { background: #F5F6F8; }
QWidget#HomeScrollContent { background: transparent; border: none; }
QLabel#HomeBrand { color: #1F2329; font-size: 18px; font-weight: 700; }
QLabel#HomeSideFooter { color: #A2A7AF; font-size: 11px; }
QPushButton#HomeNewBtn {
    background: #4A7AF0; color: #FFFFFF; border: none; border-radius: 4px;
    font-size: 14px; font-weight: 600; padding: 0;
}
QPushButton#HomeNewBtn:hover { background: #3E6CE0; }
QPushButton#HomeOpenBtn {
    background: #FFFFFF; color: #3668D8; border: 1px solid #D6E2FF; border-radius: 4px;
    font-size: 13px; padding: 0;
}
QPushButton#HomeOpenBtn:hover { background: #F5F8FF; border-color: #3668D8; }
QLineEdit#HomeSearch {
    background: #FFFFFF; color: #1F2329; border: 1px solid #E5E6EB; border-radius: 18px;
    padding: 5px 12px; font-size: 13px; min-height: 24px;
}
QLineEdit#HomeSearch:hover { background: #FFFFFF; border-color: #C9CDD4; }
QLineEdit#HomeSearch:focus { background: #FFFFFF; border-color: #3668D8; }
QLabel#HomeSectionTitle { color: #1F2329; font-size: 16px; font-weight: 600; }
QLabel#HomeSectionCount { color: #86909C; font-size: 12px; }
QLabel#HomeRecentGroupHeader { color: #4E5969; font-size: 12px; padding: 8px 12px 4px 12px; }
QLabel#HomeEmptyTitle { color: #86909C; font-size: 13px; }
QLabel#HomeEmptyHint { color: #A2A7AF; font-size: 12px; }
QPushButton#HomeRecentItem {
    background: #FFFFFF; color: #1F2329; border: 1px solid #EEF0F3; border-radius: 8px;
    font-size: 13px; text-align: left; padding: 8px 12px;
}
QPushButton#HomeRecentItem:hover { border-color: #3668D8; background: #F7F9FF; }
QPushButton#HomeTemplateCard {
    background: #FFFFFF; color: #1F2329; border: 1px solid #EEF0F3; border-radius: 10px;
    font-size: 13px; text-align: left; padding: 12px 14px;
}
QPushButton#HomeTemplateCard:hover { border-color: #3668D8; background: #F7F9FF; }
QScrollArea { background: transparent; border: none; }
QScrollArea > QWidget > QWidget { background: transparent; }
)";

struct TemplateInfo
{
    QString name;
    QString desc;
};

const QVector<TemplateInfo> &builtinTemplates()
{
    static const QVector<TemplateInfo> kTemplates = {
        {QStringLiteral("基本业务流程图"), QStringLiteral("开始→处理→判断→归档")},
        {QStringLiteral("审批流"), QStringLiteral("申请、审批与驳回分支")},
        {QStringLiteral("系统架构图"), QStringLiteral("客户端·网关·服务·数据库")},
    };
    return kTemplates;
}

} // namespace

HomePage::HomePage(QWidget *parent, AiController *aiController,
                   SettingsController *settingsController)
    : QWidget(parent)
    , m_settingsController(settingsController)
{
    setObjectName(QStringLiteral("HomePage"));
    setStyleSheet(QString::fromUtf8(kHomeStyle));

    auto *outer = new QHBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // ---------------- 左侧导航栏 ----------------
    auto *side = new QWidget(this);
    side->setObjectName(QStringLiteral("HomeSide"));
    side->setAttribute(Qt::WA_StyledBackground, true);
    side->setFixedWidth(232);
    auto *sideLayout = new QVBoxLayout(side);
    sideLayout->setContentsMargins(14, 16, 14, 12);
    sideLayout->setSpacing(8);

    auto *brandRow = new QHBoxLayout();
    brandRow->setSpacing(8);
    auto *brandIcon = new QLabel(side);
    brandIcon->setPixmap(QIcon(QStringLiteral(":/appicon.png")).pixmap(28, 28));
    brandIcon->setFixedSize(28, 28);
    brandRow->addWidget(brandIcon);
    auto *brand = new QLabel(
        QStringLiteral("<span style='color:#1F2329;'>F</span>"
                       "<span style='color:#3668D8;'>G</span>"
                       "<span style='color:#1F2329;'>S</span>"),
        side);
    brand->setObjectName(QStringLiteral("HomeBrand"));
    brand->setTextFormat(Qt::RichText);
    brandRow->addWidget(brand);
    brandRow->addStretch(1);
    sideLayout->addLayout(brandRow);
    sideLayout->addSpacing(6);

    auto *newBtn = new QPushButton(QStringLiteral("＋  新建"), side);
    newBtn->setObjectName(QStringLiteral("HomeNewBtn"));
    newBtn->setCursor(Qt::PointingHandCursor);
    newBtn->setToolTip(QStringLiteral("新建空白流程图（A4 横向）"));
    connect(newBtn, &QPushButton::clicked, this, [this] {
        emit newBlankRequested(QStringLiteral("A4-landscape"));
    });

    auto *openBtn = new QPushButton(QStringLiteral(" 打开"), side);
    openBtn->setObjectName(QStringLiteral("HomeOpenBtn"));
    openBtn->setCursor(Qt::PointingHandCursor);
    openBtn->setIcon(QIcon(svgicons::pixmap(QStringLiteral("open"), 16, svgicons::activeColor())));
    openBtn->setIconSize(QSize(16, 16));
    connect(openBtn, &QPushButton::clicked, this, &HomePage::openRequested);
    sideLayout->addWidget(new ActionButtonBox(newBtn, openBtn, side));
    sideLayout->addSpacing(8);

    auto makeNav = [this, side](const QString &icon, const QString &selectedIcon,
                                const QString &text, Section section) {
        auto *button = new IconButton(side);
        button->setIconName(icon, 16);
        if (!selectedIcon.isEmpty())
            button->setSelectedIconName(selectedIcon, 16);
        button->setLabel(text);
        button->setAnimatedSelection(true);
        button->setSelectionPopEnabled(true);
        if (section == Section::AiAssistant)
            button->setSelectedSpinAngle(22.0);
        button->setCheckable(true);
        button->setFixedHeight(34);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        connect(button, &IconButton::clicked, this, [this, section] { setSection(section); });
        return button;
    };
    auto *navBox = new QWidget(side);
    auto *navLayout = new QVBoxLayout(navBox);
    navLayout->setContentsMargins(0, 0, 0, 0);
    navLayout->setSpacing(2);
    m_navAiAssistant = makeNav(QStringLiteral("ai-assistant"),
                              QStringLiteral("ai-assistant-fill"),
                              QStringLiteral("AI 助手"), Section::AiAssistant);
    m_navAiAssistant->setObjectName(QStringLiteral("HomeNavAiAssistant"));
    m_navRecent = makeNav(QStringLiteral("clock"), QStringLiteral("clock-fill"),
                          QStringLiteral("最近打开"), Section::Recent);
    m_navTemplates = makeNav(QStringLiteral("template"), QStringLiteral("template-fill"),
                             QStringLiteral("模板"), Section::Templates);
    m_navMy = makeNav(QStringLiteral("star"), QStringLiteral("star-fill"),
                      QStringLiteral("我的模板"), Section::MyTemplates);
    navLayout->addWidget(m_navAiAssistant);
    navLayout->addWidget(m_navRecent);
    navLayout->addWidget(m_navTemplates);
    navLayout->addWidget(m_navMy);

    auto *divider = new QFrame(navBox);
    divider->setFixedHeight(1);
    divider->setStyleSheet(QStringLiteral("background: #EEF0F3; border: none;"));
    navLayout->addSpacing(4);
    navLayout->addWidget(divider);
    navLayout->addSpacing(4);

    // 预留后续功能入口（点击显示“功能规划中”）
    m_navImport = makeNav(QStringLiteral("import"), QStringLiteral("import-fill"),
                          QStringLiteral("导入"), Section::Import);
    m_navFavorites = makeNav(QStringLiteral("star"), QStringLiteral("star-fill"),
                             QStringLiteral("我的收藏"), Section::Favorites);
    m_navCloud = makeNav(QStringLiteral("cloud"), QStringLiteral("cloud-fill"),
                         QStringLiteral("我的云文件"), Section::Cloud);
    m_navCollab = makeNav(QStringLiteral("collab"), QStringLiteral("collab-fill"),
                          QStringLiteral("协作"), Section::Collaboration);
    m_navTrash = makeNav(QStringLiteral("trash"), QStringLiteral("trash-fill"),
                         QStringLiteral("回收站"), Section::Trash);
    navLayout->addWidget(m_navImport);
    navLayout->addWidget(m_navFavorites);
    navLayout->addWidget(m_navCloud);
    navLayout->addWidget(m_navCollab);
    navLayout->addWidget(m_navTrash);
    sideLayout->addWidget(navBox);
    sideLayout->addStretch(1);

    auto *footer = new QLabel(QStringLiteral("FGS 1.7.0\n本地流程图工具"), side);
    footer->setObjectName(QStringLiteral("HomeSideFooter"));
    footer->setAlignment(Qt::AlignLeft | Qt::AlignBottom);
    sideLayout->addWidget(footer);
    outer->addWidget(side);

    // ---------------- 右侧内容区 ----------------
    auto *main = new QWidget(this);
    main->setObjectName(QStringLiteral("HomeMain"));
    main->setAttribute(Qt::WA_StyledBackground, true);
    auto *mainLayout = new QVBoxLayout(main);
    mainLayout->setContentsMargins(24, 16, 24, 16);
    mainLayout->setSpacing(12);
    m_mainLayout = mainLayout;

    auto *topRow = new QHBoxLayout();
    topRow->setContentsMargins(0, 0, 0, 0);
    topRow->setSpacing(8);
    m_search = new QLineEdit(main);
    m_search->setObjectName(QStringLiteral("HomeSearch"));
    m_search->setPlaceholderText(QStringLiteral("搜索最近文件或模板"));
    m_search->setClearButtonEnabled(true);
    m_search->setFixedHeight(36);
    m_search->setMinimumWidth(220);
    m_search->setMaximumWidth(420);
    m_search->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_search->addAction(QIcon(svgicons::pixmap(QStringLiteral("search"), 15,
                                               QColor(0x86, 0x90, 0x9C))),
                        QLineEdit::LeadingPosition);
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString &) { rebuildContent(); });
    topRow->addWidget(m_search);

    auto *refreshButton = new IconButton(main);
    refreshButton->setIconName(QStringLiteral("refresh"), 16);
    refreshButton->setToolTip(QStringLiteral("刷新"));
    refreshButton->setFixedSize(28, 28);
    connect(refreshButton, &IconButton::clicked, this, &HomePage::refresh);
    topRow->addWidget(refreshButton, 0, Qt::AlignVCenter);
    topRow->addStretch(1);
    m_searchBar = new QWidget(main);
    m_searchBar->setLayout(topRow);
    mainLayout->addWidget(m_searchBar);

    auto *titleRow = new QHBoxLayout();
    titleRow->setContentsMargins(0, 0, 0, 0);
    titleRow->setSpacing(8);
    m_title = new QLabel(main);
    m_title->setObjectName(QStringLiteral("HomeSectionTitle"));
    m_count = new QLabel(main);
    m_count->setObjectName(QStringLiteral("HomeSectionCount"));
    titleRow->addWidget(m_title);
    titleRow->addWidget(m_count, 0, Qt::AlignBottom);
    titleRow->addStretch(1);
    m_titleBar = new QWidget(main);
    m_titleBar->setLayout(titleRow);
    mainLayout->addWidget(m_titleBar);

    auto *scroll = new QScrollArea(main);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *content = new QWidget(scroll);
    content->setObjectName(QStringLiteral("HomeScrollContent"));
    m_contentLayout = new QVBoxLayout(content);
    m_contentLayout->setContentsMargins(0, 0, 4, 0);
    m_contentLayout->setSpacing(8);
    scroll->setWidget(content);
    m_contentScroll = scroll;
    mainLayout->addWidget(scroll, 1);

    // AI 助手内嵌页面（与列表内容切换显示）
    m_aiPanel = new AiAssistantPage(aiController, main);
    m_aiPanel->hide();
    connect(m_aiPanel, &AiAssistantPage::flowchartInsertRequested, this,
            &HomePage::aiFlowchartInsertRequested);
    mainLayout->addWidget(m_aiPanel, 1);

    outer->addWidget(main, 1);

    updateNavStates();
    rebuildContent();
}

void HomePage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (m_aiPanel)
        m_aiPanel->reloadHistory();
    refresh();
}

void HomePage::refresh()
{
    rebuildContent();
}

void HomePage::showAiAssistant()
{
    setSection(Section::AiAssistant);
    if (m_aiPanel) {
        m_aiPanel->reloadHistory();
        m_aiPanel->show();
    }
}

void HomePage::sendAiPrompt(const QString &prompt)
{
    showAiAssistant();
    if (m_aiPanel)
        m_aiPanel->sendPrompt(prompt);
}

void HomePage::setSection(Section section)
{
    if (m_section == section)
        return;
    m_section = section;
    updateNavStates();
    rebuildContent();
}

void HomePage::updateNavStates()
{
    const auto sync = [](IconButton *button, bool checked) {
        if (!button)
            return;
        // 不屏蔽信号：IconButton 通过 toggled 启动填充色动画
        button->setChecked(checked);
    };
    sync(m_navAiAssistant, m_section == Section::AiAssistant);
    sync(m_navRecent, m_section == Section::Recent);
    sync(m_navTemplates, m_section == Section::Templates);
    sync(m_navMy, m_section == Section::MyTemplates);
    sync(m_navImport, m_section == Section::Import);
    sync(m_navFavorites, m_section == Section::Favorites);
    sync(m_navCloud, m_section == Section::Cloud);
    sync(m_navCollab, m_section == Section::Collaboration);
    sync(m_navTrash, m_section == Section::Trash);
}

void HomePage::rebuildContent()
{
    const bool aiMode = m_section == Section::AiAssistant;
    if (m_mainLayout) {
        m_mainLayout->setContentsMargins(aiMode ? 0 : 24, aiMode ? 0 : 16,
                                         aiMode ? 0 : 24, aiMode ? 0 : 16);
        m_mainLayout->setSpacing(aiMode ? 0 : 12);
    }
    if (m_searchBar)
        m_searchBar->setVisible(!aiMode);
    if (m_titleBar)
        m_titleBar->setVisible(!aiMode);
    if (m_contentScroll)
        m_contentScroll->setVisible(!aiMode);
    if (m_aiPanel)
        m_aiPanel->setVisible(aiMode);
    if (aiMode)
        return;
    if (!m_contentLayout)
        return;
    m_contentLayout->setSpacing(8);
    clearLayout(m_contentLayout);
    switch (m_section) {
    case Section::AiAssistant:
        break;
    case Section::Recent:
        if (m_title)
            m_title->setText(QStringLiteral("最近打开"));
        buildRecentSection();
        break;
    case Section::Templates:
        if (m_title)
            m_title->setText(QStringLiteral("模板"));
        buildTemplatesSection();
        break;
    case Section::MyTemplates:
        if (m_title)
            m_title->setText(QStringLiteral("我的模板"));
        buildMyTemplatesSection();
        break;
    case Section::Import:
        if (m_title)
            m_title->setText(QStringLiteral("导入"));
        if (m_count)
            m_count->setText(QStringLiteral("敬请期待"));
        addEmptyState(QStringLiteral("功能规划中"),
                      QStringLiteral("「导入」功能正在规划中，敬请期待"));
        break;
    case Section::Favorites:
        if (m_title)
            m_title->setText(QStringLiteral("我的收藏"));
        if (m_count)
            m_count->setText(QStringLiteral("敬请期待"));
        addEmptyState(QStringLiteral("功能规划中"),
                      QStringLiteral("「我的收藏」功能正在规划中，敬请期待"));
        break;
    case Section::Cloud:
        if (m_title)
            m_title->setText(QStringLiteral("我的云文件"));
        if (m_count)
            m_count->setText(QStringLiteral("敬请期待"));
        addEmptyState(QStringLiteral("功能规划中"),
                      QStringLiteral("「我的云文件」功能正在规划中，敬请期待"));
        break;
    case Section::Collaboration:
        if (m_title)
            m_title->setText(QStringLiteral("协作"));
        if (m_count)
            m_count->setText(QStringLiteral("敬请期待"));
        addEmptyState(QStringLiteral("功能规划中"),
                      QStringLiteral("「协作」功能正在规划中，敬请期待"));
        break;
    case Section::Trash:
        if (m_title)
            m_title->setText(QStringLiteral("回收站"));
        if (m_count)
            m_count->setText(QStringLiteral("敬请期待"));
        addEmptyState(QStringLiteral("功能规划中"),
                      QStringLiteral("「回收站」功能正在规划中，敬请期待"));
        break;
    }
}

void HomePage::addEmptyState(const QString &title, const QString &hint)
{
    auto *box = new QWidget(this);
    auto *layout = new QVBoxLayout(box);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    layout->addStretch(1);

    auto *icon = new QLabel(box);
    icon->setPixmap(svgicons::pixmap(QStringLiteral("empty-files"), 132, Qt::white));
    icon->setAlignment(Qt::AlignCenter);
    layout->addWidget(icon);

    auto *titleLabel = new QLabel(title, box);
    titleLabel->setObjectName(QStringLiteral("HomeEmptyTitle"));
    titleLabel->setAlignment(Qt::AlignCenter);
    layout->addWidget(titleLabel);

    auto *hintLabel = new QLabel(hint, box);
    hintLabel->setObjectName(QStringLiteral("HomeEmptyHint"));
    hintLabel->setAlignment(Qt::AlignCenter);
    hintLabel->setWordWrap(true);
    layout->addWidget(hintLabel);

    layout->addStretch(2);
    m_contentLayout->addWidget(box, 1);
}

void HomePage::buildRecentSection()
{
    const QStringList files = m_settingsController ? m_settingsController->recentFiles() : QStringList();
    const QString query = m_search ? m_search->text().trimmed() : QString();

    QStringList filtered;
    for (const QString &path : files) {
        if (query.isEmpty()
            || QFileInfo(path).fileName().contains(query, Qt::CaseInsensitive)
            || path.contains(query, Qt::CaseInsensitive)) {
            filtered.append(path);
        }
    }
    if (m_count)
        m_count->setText(QStringLiteral("共 %1 个文件").arg(filtered.size()));

    if (filtered.isEmpty()) {
        if (query.isEmpty()) {
            addEmptyState(QStringLiteral("暂无最近打开的文件"),
                          QStringLiteral("点击左侧「+ 新建」创建第一个流程图，或点击「打开」导入已有文件"));
        } else {
            addEmptyState(QStringLiteral("未找到匹配的文件"),
                          QStringLiteral("试试更换搜索关键词"));
        }
        return;
    }

    m_contentLayout->setSpacing(0);
    m_contentLayout->addWidget(new RecentTableHeader(this));

    struct RecentEntry
    {
        QString path;
        QString name;
        QString fileType;
        QString iconName;
        QString timeText;
        bool exists = true;
    };
    QVector<RecentEntry> within7Days;
    QVector<RecentEntry> within30Days;
    QVector<RecentEntry> earlier;
    const QDateTime now = QDateTime::currentDateTime();
    const QString owner = currentOwnerName();

    for (const QString &path : filtered) {
        QFileInfo info(path);
        const bool exists = info.exists();
        const bool isSvg = info.suffix().compare(QStringLiteral("svg"), Qt::CaseInsensitive) == 0;
        RecentEntry entry;
        entry.path = path;
        entry.name = info.completeBaseName().isEmpty() ? info.fileName() : info.completeBaseName();
        entry.fileType = isSvg ? QStringLiteral("SVG 文件") : QStringLiteral("本地文件");
        entry.iconName = isSvg ? QStringLiteral("tab-svg") : QStringLiteral("tab-document");
        entry.exists = exists;
        const QDateTime modified = exists ? info.lastModified() : QDateTime();
        entry.timeText = formatRelativeTime(modified, exists);

        if (exists && modified.isValid()) {
            const qint64 secs = modified.secsTo(now);
            if (secs <= 7LL * 86400LL)
                within7Days.append(entry);
            else if (secs <= 30LL * 86400LL)
                within30Days.append(entry);
            else
                earlier.append(entry);
        } else {
            earlier.append(entry);
        }
    }

    auto addGroup = [this, &owner](const QString &groupTitle, const QVector<RecentEntry> &entries) {
        if (entries.isEmpty())
            return;
        auto *groupLabel = new QLabel(groupTitle, this);
        groupLabel->setObjectName(QStringLiteral("HomeRecentGroupHeader"));
        m_contentLayout->addWidget(groupLabel);
        for (const RecentEntry &entry : entries) {
            auto *row = new RecentFileRow(entry.iconName, entry.name, entry.fileType, owner,
                                          entry.timeText, entry.exists, this);
            row->setToolTip(QDir::toNativeSeparators(entry.path));
            const QString path = entry.path;
            connect(row, &QAbstractButton::clicked, this, [this, path] { emit recentRequested(path); });
            m_contentLayout->addWidget(row);
        }
    };

    addGroup(QStringLiteral("7天内"), within7Days);
    addGroup(QStringLiteral("1个月内"), within30Days);
    addGroup(QStringLiteral("更早"), earlier);
    m_contentLayout->addStretch(1);
}

void HomePage::buildTemplatesSection()
{
    const QString query = m_search ? m_search->text().trimmed() : QString();
    const auto &templates = builtinTemplates();
    QVector<int> matched;
    for (int i = 0; i < templates.size(); ++i) {
        if (query.isEmpty() || templates.at(i).name.contains(query, Qt::CaseInsensitive)
            || templates.at(i).desc.contains(query, Qt::CaseInsensitive)) {
            matched.append(i);
        }
    }
    if (m_count)
        m_count->setText(QStringLiteral("共 %1 个模板").arg(matched.size()));
    if (matched.isEmpty()) {
        addEmptyState(QStringLiteral("未找到匹配的模板"), QStringLiteral("试试更换搜索关键词"));
        return;
    }

    auto *grid = new QGridLayout();
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(12);
    const QColor cardColor(0x36, 0x68, 0xD8);
    for (int n = 0; n < matched.size(); ++n) {
        const int index = matched.at(n);
        const TemplateInfo &tpl = templates.at(index);
        auto *card = new QPushButton(QStringLiteral("%1\n%2").arg(tpl.name, tpl.desc), this);
        card->setObjectName(QStringLiteral("HomeTemplateCard"));
        card->setCursor(Qt::PointingHandCursor);
        card->setFixedHeight(104);
        card->setIcon(QIcon(svgicons::pixmap(QStringLiteral("template"), 20, cardColor)));
        card->setIconSize(QSize(20, 20));
        card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        connect(card, &QPushButton::clicked, this, [this, index] { emit templateRequested(index); });
        grid->addWidget(card, n / 3, n % 3);
    }
    for (int col = 0; col < 3; ++col)
        grid->setColumnStretch(col, 1);
    m_contentLayout->addLayout(grid);
    m_contentLayout->addStretch(1);
}

void HomePage::buildMyTemplatesSection()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                        + QStringLiteral("/templates");
    const QStringList files = QDir(dir).entryList({QStringLiteral("*.fgpage.json")}, QDir::Files,
                                                  QDir::Name);
    const QString query = m_search ? m_search->text().trimmed() : QString();
    const QString suffix = QStringLiteral(".fgpage.json");

    QStringList matched;
    for (const QString &fileName : files) {
        const QString name = fileName.left(fileName.size() - suffix.size());
        if (query.isEmpty() || name.contains(query, Qt::CaseInsensitive))
            matched.append(fileName);
    }
    if (m_count)
        m_count->setText(QStringLiteral("共 %1 个模板").arg(matched.size()));

    if (matched.isEmpty()) {
        if (files.isEmpty()) {
            addEmptyState(QStringLiteral("暂无自定义模板"),
                          QStringLiteral("在文档工具栏「模板 → 将当前页保存为模板…」中添加"));
        } else {
            addEmptyState(QStringLiteral("未找到匹配的模板"),
                          QStringLiteral("试试更换搜索关键词"));
        }
        return;
    }

    const QColor itemColor(0x4E, 0x59, 0x69);
    for (const QString &fileName : matched) {
        const QString name = fileName.left(fileName.size() - suffix.size());
        const QString path = dir + QLatin1Char('/') + fileName;
        auto *item = new QPushButton(this);
        item->setObjectName(QStringLiteral("HomeRecentItem"));
        item->setCursor(Qt::PointingHandCursor);
        item->setFixedHeight(48);
        item->setIcon(QIcon(svgicons::pixmap(QStringLiteral("template"), 18, itemColor)));
        item->setIconSize(QSize(18, 18));
        item->setText(QStringLiteral("%1\n我的模板").arg(name));
        item->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        connect(item, &QPushButton::clicked, this,
                [this, path] { emit customTemplateRequested(path); });
        m_contentLayout->addWidget(item);
    }
    m_contentLayout->addStretch(1);
}
