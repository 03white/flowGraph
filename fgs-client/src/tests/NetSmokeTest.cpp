// fgs-app 网络层冒烟测试：使用本地 mock HTTP 服务验证 HttpClient、JsonCodec 与拦截器。
#include "common/auth/AuthInterceptor.h"
#include "common/http/HttpClient.h"
#include "common/http/Interceptor.h"
#include "common/http/interceptors/LogInterceptor.h"
#include "common/http/interceptors/RetryInterceptor.h"
#include "common/auth/Session.h"
#include "app/ClientContext.h"
#include "app/controllers/LoginController.h"
#include "service/auth/AuthService.h"
#include "service/auth/AuthTypes.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>

#include <functional>
#include <iostream>
#include <map>

namespace {

using namespace http;

int g_failures = 0;

void check(bool condition, const char *what)
{
    if (condition) {
        std::cout << "PASS " << what << '\n';
    } else {
        std::cerr << "FAIL " << what << '\n';
        ++g_failures;
    }
}

bool waitFor(const std::function<bool()> &predicate, int timeoutMs = 4000)
{
    QElapsedTimer timer;
    timer.start();
    while (!predicate() && timer.elapsed() < timeoutMs) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(5);
    }
    QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    return predicate();
}

struct MockReply {
    int status = 200;
    QByteArray contentType = QByteArrayLiteral("application/json");
    QByteArray body;
};

struct ParsedRequest {
    QString method;
    QString path;
    QByteArray body;
    std::map<QByteArray, QByteArray> headers;

    QByteArray header(const QByteArray &name) const
    {
        for (const auto &entry : headers) {
            if (entry.first.toLower() == name.toLower())
                return entry.second;
        }
        return {};
    }
};

ParsedRequest parseRequest(const QByteArray &raw)
{
    ParsedRequest request;
    const int headerEnd = raw.indexOf("\r\n\r\n");
    const QByteArray head = headerEnd >= 0 ? raw.left(headerEnd) : raw;
    const QList<QByteArray> lines = head.split('\n');
    if (!lines.isEmpty()) {
        const QList<QByteArray> requestLine = lines.first().trimmed().split(' ');
        if (requestLine.size() >= 2) {
            request.method = QString::fromLatin1(requestLine.at(0));
            const QString target = QString::fromLatin1(requestLine.at(1));
            const int queryIndex = target.indexOf('?');
            request.path = queryIndex >= 0 ? target.left(queryIndex) : target;
            if (queryIndex >= 0)
                request.headers["__query__"] = target.mid(queryIndex + 1).toLatin1();
        }
    }
    for (int i = 1; i < lines.size(); ++i) {
        const QByteArray line = lines.at(i).trimmed();
        const int colon = line.indexOf(':');
        if (colon <= 0)
            continue;
        request.headers[line.left(colon).trimmed().toLower()] = line.mid(colon + 1).trimmed();
    }
    if (headerEnd >= 0)
        request.body = raw.mid(headerEnd + 4);
    return request;
}

MockReply jsonReply(int status, const QJsonObject &envelope)
{
    MockReply reply;
    reply.status = status;
    reply.body = QJsonDocument(envelope).toJson(QJsonDocument::Compact);
    return reply;
}

MockReply okReply(const QJsonObject &data)
{
    return jsonReply(200, QJsonObject{
                              {QStringLiteral("code"), 0},
                              {QStringLiteral("level"), QJsonValue::Null},
                              {QStringLiteral("ok"), true},
                              {QStringLiteral("msg"), QStringLiteral("success")},
                              {QStringLiteral("data"), data},
                          });
}

MockReply errorReply(int status, int code, const QString &message)
{
    return jsonReply(status, QJsonObject{
                                 {QStringLiteral("code"), code},
                                 {QStringLiteral("level"), QStringLiteral("user")},
                                 {QStringLiteral("ok"), false},
                                 {QStringLiteral("msg"), message},
                                 {QStringLiteral("data"), QJsonObject{}},
                             });
}

class MockServer {
public:
    using Handler = std::function<MockReply(const ParsedRequest &)>;

    MockServer()
        : m_server(new QTcpServer)
    {
        QObject::connect(m_server, &QTcpServer::newConnection, [this]() {
            while (QTcpSocket *socket = m_server->nextPendingConnection()) {
                auto *buffer = new QByteArray;
                QObject::connect(socket, &QTcpSocket::readyRead, [this, socket, buffer]() {
                    buffer->append(socket->readAll());
                    const int headerEnd = buffer->indexOf("\r\n\r\n");
                    if (headerEnd < 0)
                        return;
                    int contentLength = 0;
                    const ParsedRequest parsed = parseRequest(*buffer);
                    const QByteArray lengthHeader = parsed.header("content-length");
                    if (!lengthHeader.isEmpty())
                        contentLength = lengthHeader.toInt();
                    if (buffer->size() < headerEnd + 4 + contentLength)
                        return;

                    const ParsedRequest request = parseRequest(*buffer);
                    MockReply reply = m_handler ? m_handler(request)
                                                : errorReply(404, 10002, QStringLiteral("not found"));
                    QByteArray response;
                    response += "HTTP/1.1 " + QByteArray::number(reply.status) + " OK\r\n";
                    response += "Content-Type: " + reply.contentType + "\r\n";
                    response += "Content-Length: " + QByteArray::number(reply.body.size()) + "\r\n";
                    response += "Connection: close\r\n\r\n";
                    response += reply.body;
                    socket->write(response);
                    socket->flush();
                    socket->disconnectFromHost();
                });
                QObject::connect(socket, &QTcpSocket::disconnected, socket, [socket, buffer]() {
                    delete buffer;
                    socket->deleteLater();
                });
            }
        });
    }

    ~MockServer()
    {
        m_server->close();
        delete m_server;
    }

    bool start()
    {
        return m_server->listen(QHostAddress::LocalHost, 0);
    }

    QString baseUrl() const
    {
        return QStringLiteral("http://127.0.0.1:%1").arg(m_server->serverPort());
    }

    void setHandler(Handler handler) { m_handler = std::move(handler); }

private:
    QTcpServer *m_server = nullptr;
    Handler m_handler;
};

class OrderInterceptor final : public http::Interceptor {
public:
    OrderInterceptor(QString name, QVector<QString> *events)
        : m_name(std::move(name))
        , m_events(events)
    {
    }

    void intercept(Request request, Next next, ResponseCallback done) override
    {
        m_events->append(m_name + QStringLiteral("-req"));
        next(std::move(request), [this, done = std::move(done)](const Response &response) {
            m_events->append(m_name + QStringLiteral("-res"));
            done(response);
        });
    }

private:
    QString m_name;
    QVector<QString> *m_events = nullptr;
};

class ShortCircuitInterceptor final : public http::Interceptor {
public:
    void intercept(Request, Next, ResponseCallback done) override
    {
        Response response;
        response.transportOk = true;
        response.httpStatus = 200;
        response.ok = false;
        response.code = 30007;
        response.message = QStringLiteral("已短路");
        done(response);
    }
};

void testJsonCodec()
{
    EmailCodeRequest request{QStringLiteral("user@example.com"), QStringLiteral("login")};
    const QJsonObject encoded = json::encode(request);
    check(encoded.value(QStringLiteral("email")).toString() == QStringLiteral("user@example.com"),
          "JsonCodec 编码 EmailCodeRequest 字段");
    check(encoded.value(QStringLiteral("scene")).toString() == QStringLiteral("login"),
          "JsonCodec 编码默认 scene");

    const QJsonObject userJson{
        {QStringLiteral("id"), QStringLiteral("u1")},
        {QStringLiteral("email"), QStringLiteral("user@example.com")},
        {QStringLiteral("nickname"), QStringLiteral("user")},
        {QStringLiteral("roles"), QJsonArray{QStringLiteral("user")}},
        {QStringLiteral("createdAt"), QStringLiteral("2026-12-31T00:00:00.000Z")},
    };
    const QJsonObject loginJson{
        {QStringLiteral("accessToken"), QStringLiteral("a")},
        {QStringLiteral("refreshToken"), QStringLiteral("r")},
        {QStringLiteral("tokenType"), QStringLiteral("Bearer")},
        {QStringLiteral("expiresIn"), QStringLiteral("2h")},
        {QStringLiteral("user"), userJson},
    };
    LoginData login;
    QString error;
    check(json::decode(QJsonValue(loginJson), login, &error), "JsonCodec 解码 LoginData");
    check(login.user.email == QStringLiteral("user@example.com"), "JsonCodec 解码用户邮箱");
    check(login.user.roles == QStringList{QStringLiteral("user")}, "JsonCodec 解码用户角色数组");
}

void testHttpClientBasics()
{
    MockServer server;
    check(server.start(), "mock 服务启动");

    QByteArray receivedQuery;
    server.setHandler([&receivedQuery](const ParsedRequest &request) {
        receivedQuery = request.header("__query__");
        return okReply(QJsonObject{{QStringLiteral("echo"), QStringLiteral("ok")}});
    });

    http::HttpClient client(server.baseUrl());
    bool done = false;
    http::Response result;
    client.endpoint<http::GET>("/api/v1/ping",
                               [&done, &result](const http::Response &response) {
                                   result = response;
                                   done = true;
                               });
    check(waitFor([&done]() { return done; }), "GET 简写回调触发");
    check(result.success() && result.code == 0, "GET 成功响应解析");
    check(result.data.toObject().value(QStringLiteral("echo")).toString() == QStringLiteral("ok"),
          "GET 响应 data 解析");

    // 链式 query 需要显式 send，这里重新发一次
    done = false;
    result = http::Response{};
    client.endpoint<http::GET>("/api/v1/ping")
        .query("pageNum", "2")
        .send([&done, &result](const http::Response &response) {
            result = response;
            done = true;
        });
    check(waitFor([&done]() { return done; }), "RequestBuilder 发送回调触发");
    check(receivedQuery == QByteArrayLiteral("pageNum=2"), "RequestBuilder query 参数拼装");
    check(result.success(), "RequestBuilder 请求成功");

    // POST DTO 与 JSON 解析
    QByteArray receivedBody;
    QByteArray receivedContentType;
    server.setHandler([&receivedBody, &receivedContentType](const ParsedRequest &request) {
        receivedBody = request.body;
        receivedContentType = request.header("content-type");
        return okReply(QJsonObject{
            {QStringLiteral("email"), QStringLiteral("user@example.com")},
            {QStringLiteral("expiresIn"), 300},
            {QStringLiteral("cooldownSeconds"), 60},
            {QStringLiteral("devCode"), QStringLiteral("123456")},
        });
    });
    done = false;
    QString decodeError;
    EmailCodeResult codeResult;
    client.endpoint<http::POST>(
        "/api/v1/auth/email-code",
        EmailCodeRequest{QStringLiteral("user@example.com"), QStringLiteral("login")},
        [&done, &codeResult, &decodeError](const http::Response &response) {
            if (response.success())
                response.dataAs(codeResult, &decodeError);
            done = true;
        });
    check(waitFor([&done]() { return done; }), "POST DTO 请求回调触发");
    check(receivedContentType.contains("application/json"), "POST 自动设置 Content-Type");
    const QJsonObject bodyObject = QJsonDocument::fromJson(receivedBody).object();
    check(bodyObject.value(QStringLiteral("email")).toString() == QStringLiteral("user@example.com"),
          "POST DTO 序列化请求体");
    check(codeResult.devCode == QStringLiteral("123456"), "Response::dataAs 解码响应 DTO");

    // 业务失败与非 JSON 响应
    server.setHandler([](const ParsedRequest &) {
        return errorReply(400, 30001, QStringLiteral("参数错误"));
    });
    done = false;
    result = http::Response{};
    client.endpoint<http::GET>("/api/v1/fail", [&done, &result](const http::Response &response) {
        result = response;
        done = true;
    });
    check(waitFor([&done]() { return done; }), "失败响应回调触发");
    check(!result.success() && result.code == 30001 && result.message == QStringLiteral("参数错误"),
          "业务失败响应解析");

    server.setHandler([](const ParsedRequest &) {
        MockReply reply;
        reply.status = 200;
        reply.body = QByteArrayLiteral("not-json");
        return reply;
    });
    done = false;
    result = http::Response{};
    client.endpoint<http::GET>("/api/v1/bad", [&done, &result](const http::Response &response) {
        result = response;
        done = true;
    });
    check(waitFor([&done]() { return done; }), "非 JSON 响应回调触发");
    check(!result.success() && result.message == QStringLiteral("服务端返回了无效响应"),
          "非 JSON 响应返回可读错误");
}

void testInterceptors()
{
    MockServer server;
    server.start();

    QVector<QString> events;
    bool done = false;
    http::Response result;
    server.setHandler([&result](const ParsedRequest &) {
        Q_UNUSED(result)
        return okReply(QJsonObject{});
    });

    {
        http::HttpClient client(server.baseUrl());
        client.use(std::make_unique<OrderInterceptor>(QStringLiteral("A"), &events))
              .use(std::make_unique<OrderInterceptor>(QStringLiteral("B"), &events));
        client.endpoint<http::GET>("/api/v1/order",
                                   [&done, &result](const http::Response &response) {
                                       result = response;
                                       done = true;
                                   });
        check(waitFor([&done]() { return done; }), "拦截器链回调触发");
        check(events == QVector<QString>{QStringLiteral("A-req"), QStringLiteral("B-req"),
                                         QStringLiteral("B-res"), QStringLiteral("A-res")},
              "拦截器洋葱顺序：请求正序，响应逆序");
    }

    // 短路拦截器
    events.clear();
    int serverCalls = 0;
    server.setHandler([&serverCalls](const ParsedRequest &) {
        ++serverCalls;
        return okReply(QJsonObject{});
    });
    done = false;
    result = http::Response{};
    {
        http::HttpClient client(server.baseUrl());
        client.use(std::make_unique<ShortCircuitInterceptor>());
        client.endpoint<http::GET>("/api/v1/short",
                                   [&done, &result](const http::Response &response) {
                                       result = response;
                                       done = true;
                                   });
        check(waitFor([&done]() { return done; }), "短路拦截器回调触发");
        check(result.code == 30007 && result.message == QStringLiteral("已短路"),
              "短路拦截器直接返回响应");
        QThread::msleep(50);
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        check(serverCalls == 0, "短路拦截器不调用传输层");
    }

    // 重试拦截器：第一次 500，第二次 200
    int attempts = 0;
    server.setHandler([&attempts](const ParsedRequest &) {
        ++attempts;
        if (attempts == 1)
            return jsonReply(500, QJsonObject{{QStringLiteral("code"), 10001},
                                              {QStringLiteral("ok"), false},
                                              {QStringLiteral("msg"), QStringLiteral("server error")},
                                              {QStringLiteral("data"), QJsonObject{}}});
        return okReply(QJsonObject{{QStringLiteral("attempt"), attempts}});
    });
    done = false;
    result = http::Response{};
    {
        http::HttpClient client(server.baseUrl());
        client.use(std::make_unique<http::RetryInterceptor>(1, 0));
        client.endpoint<http::GET>("/api/v1/retry",
                                   [&done, &result](const http::Response &response) {
                                       result = response;
                                       done = true;
                                   });
        check(waitFor([&done, &attempts]() { return done; }),
              "重试拦截器最终回调触发");
        check(attempts == 2 && result.success(), "5xx 响应自动重试一次并成功");
        check(result.data.toObject().value(QStringLiteral("attempt")).toInt() == 2,
              "重试拿到第二次响应");
    }
}

void testAuthInterceptor()
{
    MockServer server;
    server.start();

    http::HttpClient client(server.baseUrl());
    http::Session session;
    session.setSession(QStringLiteral("old-access"), QStringLiteral("old-refresh"),
                       QJsonObject{{QStringLiteral("email"), QStringLiteral("user@example.com")}});

    int refreshCalls = 0;
    int privateCalls = 0;
    QByteArray firstAuthHeader;
    QByteArray secondAuthHeader;
    QByteArray secondAccessHeader;

    server.setHandler([&](const ParsedRequest &request) {
        if (request.path == QStringLiteral("/api/v1/auth/refresh")) {
            ++refreshCalls;
            return okReply(QJsonObject{{QStringLiteral("accessToken"), QStringLiteral("new-access")},
                                       {QStringLiteral("refreshToken"), QStringLiteral("new-refresh")},
                                       {QStringLiteral("tokenType"), QStringLiteral("Bearer")}});
        }
        if (request.path == QStringLiteral("/api/v1/private")) {
            ++privateCalls;
            if (privateCalls == 1) {
                firstAuthHeader = request.header("authorization");
                return errorReply(401, 30007, QStringLiteral("您还未登录或登录已失效，请重新登录"));
            }
            secondAuthHeader = request.header("authorization");
            secondAccessHeader = request.header("x-access-token");
            return okReply(QJsonObject{{QStringLiteral("ok"), true}});
        }
        return errorReply(404, 10002, QStringLiteral("not found"));
    });

    client.use(std::make_unique<http::AuthInterceptor>(client, session));

    bool done = false;
    http::Response result;
    client.endpoint<http::GET>("/api/v1/private",
                               [&done, &result](const http::Response &response) {
                                   result = response;
                                   done = true;
                               });
    check(waitFor([&done]() { return done; }), "401 刷新重试后回调触发");
    check(privateCalls == 2, "401 后原请求重试一次");
    check(refreshCalls == 1, "401 后触发一次刷新令牌请求");
    check(firstAuthHeader == QByteArrayLiteral("Bearer old-access"), "首次请求带旧令牌");
    check(secondAuthHeader == QByteArrayLiteral("Bearer new-access")
              && secondAccessHeader == QByteArrayLiteral("new-access"),
          "重试请求带刷新后的新令牌");
    check(session.accessToken() == QStringLiteral("new-access")
              && session.refreshToken() == QStringLiteral("new-refresh"),
          "刷新成功后更新 Session 令牌");
    check(result.success(), "刷新重试最终成功");

    // 禁用账号 30008 触发 Session disable
    bool disabled = false;
    QObject::connect(&session, &http::Session::accountDisabled, [&disabled]() { disabled = true; });
    server.setHandler([](const ParsedRequest &) {
        return errorReply(403, 30008, QStringLiteral("账号已被禁用"));
    });
    done = false;
    result = http::Response{};
    client.endpoint<http::GET>("/api/v1/private",
                               [&done, &result](const http::Response &response) {
                                   result = response;
                                   done = true;
                               });
    check(waitFor([&done]() { return done; }), "30008 响应回调触发");
    check(result.code == 30008 && disabled && !session.isAuthenticated(),
          "30008 清理会话并发出禁用通知");
}


void testClientContextAndLoginController()
{
    MockServer server;
    check(server.start(), "ClientContext 测试 mock 服务启动");

    ClientContext context;
    check(context.http() != nullptr && context.session() != nullptr
              && context.authService() != nullptr && context.loginController() != nullptr,
          "ClientContext 创建 http 与 session 与 authService 与 loginController");
    context.authService()->configure(server.baseUrl());

    QJsonObject receivedEmailCodeBody;
    QJsonObject receivedLoginBody;
    server.setHandler([&receivedEmailCodeBody, &receivedLoginBody](const ParsedRequest &request) {
        const QJsonObject body = QJsonDocument::fromJson(request.body).object();
        if (request.path == QStringLiteral("/api/v1/auth/email-code")) {
            receivedEmailCodeBody = body;
            return okReply(QJsonObject{
                {QStringLiteral("email"), QStringLiteral("user@example.com")},
                {QStringLiteral("expiresIn"), 300},
                {QStringLiteral("cooldownSeconds"), 60},
                {QStringLiteral("devCode"), QStringLiteral("654321")},
            });
        }
        if (request.path == QStringLiteral("/api/v1/auth/login/email")) {
            receivedLoginBody = body;
            return okReply(QJsonObject{
                {QStringLiteral("accessToken"), QStringLiteral("access-token")},
                {QStringLiteral("refreshToken"), QStringLiteral("refresh-token")},
                {QStringLiteral("tokenType"), QStringLiteral("Bearer")},
                {QStringLiteral("expiresIn"), QStringLiteral("2h")},
                {QStringLiteral("user"), QJsonObject{
                    {QStringLiteral("id"), QStringLiteral("user-1")},
                    {QStringLiteral("email"), QStringLiteral("user@example.com")},
                    {QStringLiteral("nickname"), QStringLiteral("user")},
                    {QStringLiteral("roles"), QJsonArray{QStringLiteral("user")}},
                    {QStringLiteral("createdAt"), QStringLiteral("2026-12-31T00:00:00.000Z")},
                }},
            });
        }
        return errorReply(404, 10002, QStringLiteral("not found"));
    });

    bool codeDone = false;
    EmailCodeResult codeResult;
    QObject::connect(context.loginController(), &LoginController::emailCodeSent,
                     [&codeDone, &codeResult](const EmailCodeResult &result) {
                         codeResult = result;
                         codeDone = true;
                     });
    context.loginController()->requestEmailCode(
        EmailCodeRequest{QStringLiteral("user@example.com"), QStringLiteral("login")});
    check(waitFor([&codeDone]() { return codeDone; }), "LoginController 发送验证码请求实体回调触发");
    check(codeResult.devCode == QStringLiteral("654321")
              && codeResult.cooldownSeconds == 60,
          "LoginController 返回 EmailCodeResult 实体");
    check(receivedEmailCodeBody.value(QStringLiteral("email")).toString()
                  == QStringLiteral("user@example.com")
              && receivedEmailCodeBody.value(QStringLiteral("scene")).toString()
                     == QStringLiteral("login"),
          "EmailCodeRequest 实体序列化为 JSON 请求体");

    bool loginDone = false;
    LoginData loginData;
    QObject::connect(context.loginController(), &LoginController::loginSucceeded,
                     [&loginDone, &loginData](const LoginData &data) {
                         loginData = data;
                         loginDone = true;
                     });
    context.loginController()->loginWithEmail(
        LoginEmailRequest{QStringLiteral("user@example.com"), QStringLiteral("123456"),
                          QStringLiteral("login")});
    check(waitFor([&loginDone]() { return loginDone; }), "LoginController 登录请求实体回调触发");
    check(loginData.user.email == QStringLiteral("user@example.com")
              && loginData.accessToken == QStringLiteral("access-token"),
          "LoginController 返回 LoginData 实体");
    check(receivedLoginBody.value(QStringLiteral("email")).toString()
                  == QStringLiteral("user@example.com")
              && receivedLoginBody.value(QStringLiteral("code")).toString()
                     == QStringLiteral("123456"),
          "LoginEmailRequest 实体序列化为 JSON 请求体");
    check(context.session()->isAuthenticated()
              && context.session()->accessToken() == QStringLiteral("access-token")
              && context.session()->refreshToken() == QStringLiteral("refresh-token")
              && context.session()->user().value(QStringLiteral("email")).toString()
                     == QStringLiteral("user@example.com"),
          "登录成功写入 Session 令牌与用户信息");
}


void testRealAuthServiceIntegration()
{
    if (qgetenv("FGS_RUN_AUTH_INTEGRATION") != "1") {
        std::cout << "SKIP real auth integration, set FGS_RUN_AUTH_INTEGRATION=1 to enable\n";
        return;
    }

    ClientContext context;
    const QString configuredBaseUrl = QString::fromUtf8(qgetenv("FGS_API_BASE_URL")).trimmed();
    if (!configuredBaseUrl.isEmpty())
        context.authService()->configure(configuredBaseUrl);

    const QString email =
        QStringLiteral("client-it-%1@example.com").arg(QDateTime::currentMSecsSinceEpoch());

    bool codeDone = false;
    EmailCodeResult codeResult;
    QString codeError;
    QObject::connect(context.loginController(), &LoginController::emailCodeSent,
                     [&codeDone, &codeResult](const EmailCodeResult &result) {
                         codeResult = result;
                         codeDone = true;
                     });
    QObject::connect(context.loginController(), &LoginController::emailCodeFailed,
                     [&codeDone, &codeError](const QString &message) {
                         codeError = message;
                         codeDone = true;
                     });

    context.loginController()->requestEmailCode(
        EmailCodeRequest{email, QStringLiteral("login")});
    check(waitFor([&codeDone]() { return codeDone; }, 10000),
          "真实联调发送验证码请求完成");
    check(codeError.isEmpty() && codeResult.devCode.size() == 6,
          "真实联调返回 6 位 devCode");
    if (codeResult.devCode.size() != 6) {
        std::cerr << "real integration failed at email-code: " << codeError.toStdString() << '\n';
        return;
    }

    bool loginDone = false;
    LoginData loginData;
    QString loginError;
    QObject::connect(context.loginController(), &LoginController::loginSucceeded,
                     [&loginDone, &loginData](const LoginData &data) {
                         loginData = data;
                         loginDone = true;
                     });
    QObject::connect(context.loginController(), &LoginController::loginFailed,
                     [&loginDone, &loginError](const QString &message) {
                         loginError = message;
                         loginDone = true;
                     });

    context.loginController()->loginWithEmail(
        LoginEmailRequest{email, codeResult.devCode, QStringLiteral("login")});
    check(waitFor([&loginDone]() { return loginDone; }, 10000),
          "真实联调邮箱验证码登录请求完成");
    check(loginError.isEmpty() && !loginData.accessToken.isEmpty()
              && !loginData.refreshToken.isEmpty() && loginData.user.email == email,
          "真实联调登录成功返回令牌与用户实体");
    check(context.session()->isAuthenticated()
              && context.session()->accessToken() == loginData.accessToken
              && context.session()->user().value(QStringLiteral("email")).toString() == email,
          "真实联调登录态写入 Session");

    bool meDone = false;
    AuthUser currentUser;
    QString meError;
    QObject::connect(context.authService(), &AuthService::currentUserFetched,
                     [&meDone, &currentUser](const AuthUser &user) {
                         currentUser = user;
                         meDone = true;
                     });
    QObject::connect(context.authService(), &AuthService::currentUserFetchFailed,
                     [&meDone, &meError](const QString &message) {
                         meError = message;
                         meDone = true;
                     });
    context.authService()->fetchCurrentUser();
    check(waitFor([&meDone]() { return meDone; }, 10000),
          "真实联调获取当前用户请求完成");
    check(meError.isEmpty() && currentUser.email == email,
          "真实联调 /auth/me 返回当前用户");
    std::cout << "REAL_INTEGRATION_EMAIL=" << email.toStdString() << '\n';
    std::cout << "REAL_INTEGRATION_USER_ID=" << loginData.user.id.toStdString() << '\n';
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    testJsonCodec();
    testHttpClientBasics();
    testInterceptors();
    testAuthInterceptor();
    testClientContextAndLoginController();
    testRealAuthServiceIntegration();

    if (g_failures > 0) {
        std::cerr << g_failures << " check(s) failed\n";
        return 1;
    }
    std::cout << "All network smoke checks passed\n";
    return 0;
}
