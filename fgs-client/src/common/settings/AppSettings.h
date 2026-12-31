#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

// 统一本地设置访问入口：封装 QSettings 键名与默认值，页面/组件不再直接操作 QSettings。
class AppSettings
{
public:
    // 窗口
    static QByteArray windowGeometry();
    static void setWindowGeometry(const QByteArray &geometry);

    // 侧边栏 / 功能区
    static bool sidebarCollapsed();
    static void setSidebarCollapsed(bool collapsed);
    static int sidebarWidth();
    static void setSidebarWidth(int width);
    static bool ribbonVisible();
    static void setRibbonVisible(bool visible);
    static QStringList recentShapes();
    static void setRecentShapes(const QStringList &names);

    // 最近文件
    static QStringList recentFiles();
    static void setRecentFiles(const QStringList &files);
    static void addRecentFile(const QString &path, int limit = 10);
    static void renameRecentFile(const QString &oldPath, const QString &newPath);

    // 登录信息
    static bool loginRemember();
    static void setLoginRemember(bool remember);
    static QString loginUsername();
    static void setLoginUsername(const QString &username);
    static void clearLoginUsername();

    // 颜色
    static QStringList recentColors();
    static void setRecentColors(const QStringList &colors);

    // AI 配置
    static QString aiBaseUrl(const QString &fallback = QString());
    static QString aiModel(const QString &fallback = QString());
    static QString aiApiKey();
    static void setAiConfig(const QString &baseUrl, const QString &apiKey, const QString &model);

    // 托盘
    static bool closeToTray();
    static void setCloseToTray(bool enabled);
};
