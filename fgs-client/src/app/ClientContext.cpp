#include "app/ClientContext.h"

#include "app/controllers/AiController.h"
#include "app/controllers/DocumentController.h"
#include "app/controllers/LoginController.h"
#include "app/controllers/SettingsController.h"
#include "common/auth/AuthInterceptor.h"
#include "common/http/HttpClient.h"
#include "common/http/interceptors/LogInterceptor.h"
#include "common/http/interceptors/RetryInterceptor.h"
#include "common/auth/Session.h"
#include "service/auth/AuthService.h"

#include <memory>

ClientContext::ClientContext(QObject *parent)
    : QObject(parent)
    , m_http(new http::HttpClient(http::HttpClient::defaultBaseUrl(), this))
    , m_session(new http::Session(this))
{
    m_http->use(std::make_unique<http::LogInterceptor>())
          .use(std::make_unique<http::AuthInterceptor>(*m_http, *m_session))
          .use(std::make_unique<http::RetryInterceptor>(1, 200));

    m_settingsController = new SettingsController(this);
    m_authService = new AuthService(m_http, m_session, this);
    m_loginController = new LoginController(m_authService, m_settingsController, this);
    m_aiHomeController = new AiController(false, QString(), this);
    m_aiDrawerController = new AiController(true, QString(), this);
    m_documentController = new DocumentController(this);
}

ClientContext::~ClientContext() = default;
