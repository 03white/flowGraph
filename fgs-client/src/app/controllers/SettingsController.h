#pragma once

#include <QByteArray>
#include <QColor>
#include <QObject>
#include <QString>
#include <QStringList>

// 应用设置控制器：封装 QSettings 读写，供 UI 页面与 MainWindow 使用，UI 不直接访问 AppSettings。
class SettingsController : public QObject
{
    Q_OBJECT

public:
    explicit SettingsController(QObject *parent = nullptr);

    QByteArray windowGeometry() const;
    void setWindowGeometry(const QByteArray &geometry);

    bool sidebarCollapsed() const;
    void setSidebarCollapsed(bool collapsed);
    int sidebarWidth() const;
    void setSidebarWidth(int width);
    bool ribbonVisible() const;
    void setRibbonVisible(bool visible);

    QStringList recentShapes() const;
    void setRecentShapes(const QStringList &names);

    QStringList recentFiles() const;
    void setRecentFiles(const QStringList &files);
    void addRecentFile(const QString &path, int limit = 10);
    void renameRecentFile(const QString &oldPath, const QString &newPath);

    bool loginRemember() const;
    void setLoginRemember(bool remember);
    QString loginUsername() const;
    void setLoginUsername(const QString &username);
    void clearLoginUsername();

    QStringList recentColors() const;
    void setRecentColors(const QStringList &colors);
    void rememberRecentColor(const QColor &color);

    bool closeToTray() const;
    void setCloseToTray(bool enabled);
};
