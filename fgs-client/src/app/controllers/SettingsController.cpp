#include "app/controllers/SettingsController.h"

#include "common/settings/AppSettings.h"

#include <algorithm>

namespace {
constexpr int kRecentColorMax = 8;
}

SettingsController::SettingsController(QObject *parent)
    : QObject(parent)
{
}

QByteArray SettingsController::windowGeometry() const
{
    return AppSettings::windowGeometry();
}

void SettingsController::setWindowGeometry(const QByteArray &geometry)
{
    AppSettings::setWindowGeometry(geometry);
}

bool SettingsController::sidebarCollapsed() const
{
    return AppSettings::sidebarCollapsed();
}

void SettingsController::setSidebarCollapsed(bool collapsed)
{
    AppSettings::setSidebarCollapsed(collapsed);
}

int SettingsController::sidebarWidth() const
{
    return AppSettings::sidebarWidth();
}

void SettingsController::setSidebarWidth(int width)
{
    AppSettings::setSidebarWidth(width);
}

bool SettingsController::ribbonVisible() const
{
    return AppSettings::ribbonVisible();
}

void SettingsController::setRibbonVisible(bool visible)
{
    AppSettings::setRibbonVisible(visible);
}

QStringList SettingsController::recentShapes() const
{
    return AppSettings::recentShapes();
}

void SettingsController::setRecentShapes(const QStringList &names)
{
    AppSettings::setRecentShapes(names);
}

QStringList SettingsController::recentFiles() const
{
    return AppSettings::recentFiles();
}

void SettingsController::setRecentFiles(const QStringList &files)
{
    AppSettings::setRecentFiles(files);
}

void SettingsController::addRecentFile(const QString &path, int limit)
{
    AppSettings::addRecentFile(path, limit);
}

void SettingsController::renameRecentFile(const QString &oldPath, const QString &newPath)
{
    AppSettings::renameRecentFile(oldPath, newPath);
}

bool SettingsController::loginRemember() const
{
    return AppSettings::loginRemember();
}

void SettingsController::setLoginRemember(bool remember)
{
    AppSettings::setLoginRemember(remember);
}

QString SettingsController::loginUsername() const
{
    return AppSettings::loginUsername();
}

void SettingsController::setLoginUsername(const QString &username)
{
    AppSettings::setLoginUsername(username);
}

void SettingsController::clearLoginUsername()
{
    AppSettings::clearLoginUsername();
}

QStringList SettingsController::recentColors() const
{
    return AppSettings::recentColors();
}

void SettingsController::setRecentColors(const QStringList &colors)
{
    AppSettings::setRecentColors(colors);
}

void SettingsController::rememberRecentColor(const QColor &color)
{
    if (!color.isValid())
        return;
    const QString name = color.alpha() < 255 ? color.name(QColor::HexArgb)
                                             : color.name(QColor::HexRgb);
    QStringList list = recentColors();
    list.removeAll(name);
    list.prepend(name);
    while (list.size() > kRecentColorMax)
        list.removeLast();
    setRecentColors(list);
}

bool SettingsController::closeToTray() const
{
    return AppSettings::closeToTray();
}

void SettingsController::setCloseToTray(bool enabled)
{
    AppSettings::setCloseToTray(enabled);
}
