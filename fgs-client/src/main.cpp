#include "ui/view/MainWindow.h"
#include "app/CliRunner.h"
#include "app/ClientContext.h"
#include "ui/component/button/IconButton.h"
#include "ui/component/editor/Canvas.h"
#include "core/Page.h"
#include "core/Flowchart.h"
#include "io/ImageExporter.h"
#include "io/GifExporter.h"
#include "io/PdfExporter.h"
#include "io/SvgExporter.h"

#include <QApplication>
#include <QDir>
#include <QEvent>
#include <QEventLoop>
#include <QFile>
#include <QFileOpenEvent>
#include <QFont>
#include <QIcon>
#include <QImage>
#include <QImageReader>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QAbstractButton>
#include <QPalette>
#include <QPushButton>
#include <QStyleFactory>
#include <QTabBar>
#include <QTimer>
#include <QToolButton>

#include <cmath>

int main(int argc, char *argv[])
{
    // 必须在 QApplication 构造之前设置：允许 125% / 150% 等非整数缩放不做取整
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("FlowGraph"));
    app.setApplicationDisplayName(QStringLiteral("FGS"));
    app.setOrganizationName(QStringLiteral("FlowGraph"));
    app.setApplicationVersion(QStringLiteral("1.7.0"));
    cli::applyPlatformUiFont(app);
    app.setWindowIcon(QIcon(QStringLiteral(":/appicon.png")));

    const QStringList args = QCoreApplication::arguments();

    // 支持命令行传入 .fg / .svg 直接打开（跳过带值的开发参数）
    QString openPath;
    for (int i = 1; i < args.size(); ++i) {
        const QString arg = args.at(i);
        if (arg == QStringLiteral("--screenshot") || arg == QStringLiteral("--tab")
            || arg == QStringLiteral("--size")) {
            ++i;
            continue;
        }
        if (arg.startsWith(QStringLiteral("--")))
            continue;
        openPath = arg;
        break;
    }

    // 应用级上下文由入口创建并持有，MainWindow 只接收非拥有型控制器指针
    ClientContext clientContext;

    // 命令行传入文件时直接打开文件标签，不显示首页
    MainWindow window(nullptr, openPath.isEmpty(), clientContext.loginController(),
                      clientContext.aiHomeController(), clientContext.aiDrawerController(),
                      clientContext.settingsController(), clientContext.documentController());
    // 开发/自动化参数需要直接操作画布：跳过首页，先建一个空白文档标签
    const bool forceHome = args.contains(QStringLiteral("--home"))
                           || args.contains(QStringLiteral("--home-ai"));
    const bool wantLogin = args.contains(QStringLiteral("--login"));
    const bool devNeedsCanvas =
        args.contains(QStringLiteral("--selftest")) || args.contains(QStringLiteral("--demo"))
        || args.contains(QStringLiteral("--screenshot")) || args.contains(QStringLiteral("--conn"))
        || args.contains(QStringLiteral("--property")) || args.contains(QStringLiteral("--ai"))
        || args.indexOf(QStringLiteral("--tab")) > 0
        || args.indexOf(QStringLiteral("--size")) > 0;
    if (devNeedsCanvas && !forceHome && !wantLogin
        && (openPath.isEmpty() || args.contains(QStringLiteral("--selftest"))))
        window.newBlankDocument();
    cli::installFileOpenHandler(app, window);
    // 正常启动先显示登录页；开发/自动化参数（--selftest/--demo/--screenshot/--home 等）
    // 默认跳过登录，保持既有自测与截图行为；--login 可强制显示登录页用于截图/调试。
    const bool showLogin = wantLogin || (!devNeedsCanvas && !forceHome);
    if (showLogin)
        window.showLoginPage();
    window.show();
    window.raise();
    window.activateWindow();

    if (args.contains(QStringLiteral("--home-ai"))) {
        if (auto *aiNav = window.findChild<IconButton *>(QStringLiteral("HomeNavAiAssistant")))
            aiNav->click();
    }

    const int tabIdx = args.indexOf(QStringLiteral("--tab"));
    if (tabIdx > 0 && tabIdx + 1 < args.size())
        window.selectRibbonTab(args.at(tabIdx + 1).toInt());

    if (args.contains(QStringLiteral("--demo")))
        window.loadDemoContent();
    if (args.contains(QStringLiteral("--property")))
        window.setPropertyPanelOpen(true, false);
    if (args.contains(QStringLiteral("--ai")))
        window.setAiDrawerOpen(true, false);
    const int sizeIdx = args.indexOf(QStringLiteral("--size"));
    if (sizeIdx > 0 && sizeIdx + 1 < args.size()) {
        const QStringList parts = args.at(sizeIdx + 1).split(QLatin1Char('x'));
        if (parts.size() == 2)
            window.resize(parts.at(0).toInt(), parts.at(1).toInt());
    }
    if (args.contains(QStringLiteral("--conn")) && window.canvas())
        window.canvas()->selectFirstConnector();

    if (!openPath.isEmpty() && !args.contains(QStringLiteral("--selftest")))
        window.openFile(openPath);

    if (args.contains(QStringLiteral("--selftest"))) {
        // 等布局与 fitToWindow 完成后再跑
        QTimer::singleShot(200, &window, [&window] {
            window.raise();
            window.activateWindow();
            QApplication::setActiveWindow(&window);
            const bool ok = cli::runSelfTest(window);
            QCoreApplication::exit(ok ? 0 : 1);
        });
        return app.exec();
    }

    // 开发辅助：--screenshot <path> 渲染窗口后截图退出，用于自动化视觉检查
    const int idx = args.indexOf(QStringLiteral("--screenshot"));
    if (idx > 0 && idx + 1 < args.size()) {
        const QString path = args.at(idx + 1);
        QTimer::singleShot(600, &window, [&window, path] {
            const bool ok = window.grab().save(path);
            QCoreApplication::exit(ok ? 0 : 1);
        });
    }

    return app.exec();
}
