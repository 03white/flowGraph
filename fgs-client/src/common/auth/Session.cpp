#include "common/auth/Session.h"

namespace http {

Session::Session(QObject *parent)
    : QObject(parent)
{
}

void Session::setSession(const QString &accessToken, const QString &refreshToken,
                         const QJsonObject &user)
{
    m_accessToken = accessToken.trimmed();
    m_refreshToken = refreshToken.trimmed();
    m_user = user;
    emit loginStateChanged(isAuthenticated());
}

void Session::setTokens(const QString &accessToken, const QString &refreshToken)
{
    m_accessToken = accessToken.trimmed();
    m_refreshToken = refreshToken.trimmed();
    emit loginStateChanged(isAuthenticated());
}

void Session::clear()
{
    const bool wasAuthenticated = isAuthenticated();
    m_accessToken.clear();
    m_refreshToken.clear();
    m_user = QJsonObject();
    if (wasAuthenticated)
        emit loginStateChanged(false);
}

void Session::expire()
{
    clear();
    emit authExpired();
}

void Session::disable()
{
    clear();
    emit accountDisabled();
}

} // namespace http
