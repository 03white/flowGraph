#pragma once

#include <QJsonObject>
#include <QObject>
#include <QString>

namespace http {

// 客户端登录会话：保存内存中的令牌与用户信息，不写入磁盘。
class Session : public QObject {
    Q_OBJECT

public:
    explicit Session(QObject *parent = nullptr);

    bool isAuthenticated() const { return !m_accessToken.isEmpty(); }
    QString accessToken() const { return m_accessToken; }
    QString refreshToken() const { return m_refreshToken; }
    QJsonObject user() const { return m_user; }

    void setSession(const QString &accessToken, const QString &refreshToken,
                    const QJsonObject &user = QJsonObject());
    void setTokens(const QString &accessToken, const QString &refreshToken);
    void clear();

    // 登录失效：清理会话并通知界面回到登录页
    void expire();
    // 账号禁用：清理会话并通知界面提示账号禁用
    void disable();

signals:
    void loginStateChanged(bool authenticated);
    void authExpired();
    void accountDisabled();

private:
    QString m_accessToken;
    QString m_refreshToken;
    QJsonObject m_user;
};

} // namespace http
