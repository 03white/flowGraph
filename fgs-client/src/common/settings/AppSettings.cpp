#include "common/settings/AppSettings.h"

#include <QSettings>

QByteArray AppSettings::windowGeometry()
{
    QSettings settings;
    return settings.value(QStringLiteral("windowGeometry")).toByteArray();
}

void AppSettings::setWindowGeometry(const QByteArray &geometry)
{
    QSettings settings;
    settings.setValue(QStringLiteral("windowGeometry"), geometry);
}

bool AppSettings::sidebarCollapsed()
{
    QSettings settings;
    return settings.value(QStringLiteral("sidebarCollapsed"), false).toBool();
}

void AppSettings::setSidebarCollapsed(bool collapsed)
{
    QSettings settings;
    settings.setValue(QStringLiteral("sidebarCollapsed"), collapsed);
}

int AppSettings::sidebarWidth()
{
    QSettings settings;
    return settings.value(QStringLiteral("sidebarWidth"), 300).toInt();
}

void AppSettings::setSidebarWidth(int width)
{
    QSettings settings;
    settings.setValue(QStringLiteral("sidebarWidth"), width);
}

bool AppSettings::ribbonVisible()
{
    QSettings settings;
    return settings.value(QStringLiteral("ribbonVisible"), true).toBool();
}

void AppSettings::setRibbonVisible(bool visible)
{
    QSettings settings;
    settings.setValue(QStringLiteral("ribbonVisible"), visible);
}

QStringList AppSettings::recentShapes()
{
    QSettings settings;
    return settings.value(QStringLiteral("recentShapes")).toStringList();
}

void AppSettings::setRecentShapes(const QStringList &names)
{
    QSettings settings;
    settings.setValue(QStringLiteral("recentShapes"), names);
}

QStringList AppSettings::recentFiles()
{
    QSettings settings;
    return settings.value(QStringLiteral("recentFiles")).toStringList();
}

void AppSettings::setRecentFiles(const QStringList &files)
{
    QSettings settings;
    settings.setValue(QStringLiteral("recentFiles"), files);
}

void AppSettings::addRecentFile(const QString &path, int limit)
{
    if (path.isEmpty())
        return;
    QStringList files = recentFiles();
    files.removeAll(path);
    files.prepend(path);
    while (files.size() > limit)
        files.removeLast();
    setRecentFiles(files);
}

void AppSettings::renameRecentFile(const QString &oldPath, const QString &newPath)
{
    QStringList files = recentFiles();
    files.removeAll(oldPath);
    files.removeAll(newPath);
    setRecentFiles(files);
}

bool AppSettings::loginRemember()
{
    QSettings settings;
    return settings.value(QStringLiteral("login/remember"), false).toBool();
}

void AppSettings::setLoginRemember(bool remember)
{
    QSettings settings;
    settings.setValue(QStringLiteral("login/remember"), remember);
}

QString AppSettings::loginUsername()
{
    QSettings settings;
    return settings.value(QStringLiteral("login/username")).toString();
}

void AppSettings::setLoginUsername(const QString &username)
{
    QSettings settings;
    settings.setValue(QStringLiteral("login/username"), username);
}

void AppSettings::clearLoginUsername()
{
    QSettings settings;
    settings.remove(QStringLiteral("login/username"));
}

QStringList AppSettings::recentColors()
{
    QSettings settings;
    return settings.value(QStringLiteral("recentColors")).toStringList();
}

void AppSettings::setRecentColors(const QStringList &colors)
{
    QSettings settings;
    settings.setValue(QStringLiteral("recentColors"), colors);
}

QString AppSettings::aiBaseUrl(const QString &fallback)
{
    QSettings settings;
    return settings.value(QStringLiteral("ai/baseUrl"), fallback).toString().trimmed();
}

QString AppSettings::aiModel(const QString &fallback)
{
    QSettings settings;
    return settings.value(QStringLiteral("ai/model"), fallback).toString().trimmed();
}

QString AppSettings::aiApiKey()
{
    QSettings settings;
    return settings.value(QStringLiteral("ai/apiKey")).toString().trimmed();
}

void AppSettings::setAiConfig(const QString &baseUrl, const QString &apiKey, const QString &model)
{
    QSettings settings;
    settings.setValue(QStringLiteral("ai/baseUrl"), baseUrl.trimmed());
    settings.setValue(QStringLiteral("ai/apiKey"), apiKey.trimmed());
    settings.setValue(QStringLiteral("ai/model"), model.trimmed());
}

bool AppSettings::closeToTray()
{
    QSettings settings;
    return settings.value(QStringLiteral("closeToTray"), true).toBool();
}

void AppSettings::setCloseToTray(bool enabled)
{
    QSettings settings;
    settings.setValue(QStringLiteral("closeToTray"), enabled);
}
