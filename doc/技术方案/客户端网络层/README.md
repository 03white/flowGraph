# 客户端网络层设计文档

> 状态：已实现
> 适用范围：fgs-client 网络请求封装
> 最后更新：2026-12-31
> 关联代码：`fgs-client/src/common/http/`、`fgs-client/src/common/auth/`、`fgs-client/src/service/auth/`
> 关联文档：[客户端架构重构方案](../客户端架构重构方案.md)、[客户端登录接入](../客户端登录接入/README.md)

## 本文档导航

| 章节 | 文档 | 内容 |
|---|---|---|
| 01 | [01-接口设计.md](01-接口设计.md) | 请求、响应、回调、`endpoint<GET>` 调用形态与请求构造器 |
| 02 | [02-拦截器设计.md](02-拦截器设计.md) | 链式洋葱拦截器模型、执行顺序、内置拦截器与 401 刷新流程 |
| 03 | [03-迁移与验收.md](03-迁移与验收.md) | 从 `ApiClient` 迁移、AuthService 接入方式、测试与验收标准 |

## 一分钟概览

- **目标**：把现有 `ApiClient` 重构为表达式风格的 `HttpClient`，支持 `client.endpoint<GET>("path", [](const Response &res) { ... })` 和可组合的洋葱拦截器。
- **核心形态**：

```cpp
http::HttpClient client("http://127.0.0.1:3000");

// GET 简写
client.endpoint<GET>("/api/v1/auth/me", [this](const http::Response &res) {
    if (res.success())
        handleUser(res.data.toObject());
});

// POST 携带 JSON
client.endpoint<POST>("/api/v1/auth/login/email",
                      QJsonObject{{"email", email}, {"code", code}},
                      [this](const http::Response &res) {
                          if (res.success())
                              handleLogin(res.data.toObject());
                      });

// 构造器写法
client.endpoint<GET>("/api/v1/sample/page")
      .query("pageNum", "1")
      .header("X-Trace-Id", traceId)
      .send([this](const http::Response &res) { ... });
```

- **拦截器**：链式注册，洋葱模型执行。请求按注册顺序进入，响应按相反顺序返回，每个拦截器都可以改写请求、改写响应、短路返回、失败重试或异步等待后再调用 `next`。
- **分层**：`HttpClient` 负责传输与拦截器管线；业务服务 `AuthService`、后续 `DocumentService`、`AiService` 只在回调里处理 `Response` 与业务数据，不再直接碰 `QNetworkReply` 和 JSON 解析细节。
- **序列化**：采用显式 DTO 加 `JsonCodec` 模板编解码，不使用 C++ 反射；仅在字段读写宏这种高重复位置少量使用宏。
- **迁移**：先实现 `HttpClient` 与拦截器框架，替换旧 `ApiClient`，再在这个新形态上做客户端登录接入。

## 已确定的关键决策

1. 方法用类型标签表达：`GET`、`POST`、`PUT`、`PATCH`、`DELETE`，调用形态为 `endpoint<GET>(path, callback)`。
2. 回调统一接收 `http::Response`，响应已解析 `ResponseDTO` 的 `code`、`ok`、`msg`、`data`，并保留 HTTP 状态码与网络错误信息。
3. 拦截器接口采用异步回调式洋葱模型，支持在 `next` 前后做处理，也支持重试和异步刷新令牌。
4. 拦截器通过 `use` 链式注册，注册顺序即请求进入顺序，响应逆序返回。
5. 鉴权拦截器独立成组件，负责附加令牌、处理 401 刷新重试与 403 禁用账号；不把鉴权逻辑写进页面或单个业务服务。
6. 旧 `ApiClient` 逐步废弃并删除，不保留两套网络封装。

## 实施状态

网络层与 AuthService 迁移已完成：

- 基础类型与拦截器接口：`HttpTypes.h`、`Interceptor.h`、`JsonCodec.h`
- 客户端主体：`HttpClient.h/.cpp`、`RequestBuilder.h/.cpp`
- 内置拦截器：`LogInterceptor`、`RetryInterceptor`、`AuthInterceptor`
- 会话：`Session.h/.cpp`
- 业务迁移：`AuthService`、`AuthTypes.h` 已完成 DTO 编解码与 HttpClient 调用
- 旧 `ApiClient` 已删除
- 测试：`fgs-net-tests` 37 项通过，`ctest` 2 个目标全部通过
