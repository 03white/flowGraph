#pragma once

#include <QObject>

namespace http {
class HttpClient;
class Session;
}

class AuthService;
class LoginController;
class AiController;
class SettingsController;
class DocumentController;

// 客户端应用上下文：持有全局共享的网络客户端、会话、鉴权服务与登录控制器。
class ClientContext : public QObject
{
    Q_OBJECT

public:
    explicit ClientContext(QObject *parent = nullptr);
    ~ClientContext() override;

    http::HttpClient *http() const { return m_http; }
    http::Session *session() const { return m_session; }
    AuthService *authService() const { return m_authService; }
    LoginController *loginController() const { return m_loginController; }
    AiController *aiHomeController() const { return m_aiHomeController; }
    AiController *aiDrawerController() const { return m_aiDrawerController; }
    SettingsController *settingsController() const { return m_settingsController; }
    DocumentController *documentController() const { return m_documentController; }

private:
    http::HttpClient *m_http = nullptr;
    http::Session *m_session = nullptr;
    AuthService *m_authService = nullptr;
    LoginController *m_loginController = nullptr;
    AiController *m_aiHomeController = nullptr;
    AiController *m_aiDrawerController = nullptr;
    SettingsController *m_settingsController = nullptr;
    DocumentController *m_documentController = nullptr;
};
