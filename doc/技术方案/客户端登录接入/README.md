# 客户端登录接入设计文档

> 状态：已实现
> 适用范围：fgs-client v1.6 登录页与 fgs-service v0.1 auth 接口
> 最后更新：2026-12-31
> 关联代码：`fgs-client/src/ui/view/LoginPage.*`、`fgs-client/src/ui/view/MainWindow.*`、`fgs-client/src/app/ClientContext.*`、`fgs-client/src/app/controllers/LoginController.*`、`fgs-client/src/service/auth/AuthService.*`、`fgs-client/src/common/http/HttpClient.*`
> 关联文档：[服务端登录鉴权模块](../登录鉴权模块/README.md)、[接口设计](../接口设计.md)、[客户端架构重构方案](../客户端架构重构方案.md)、[客户端网络层](../客户端网络层/README.md)

## 本文档导航

| 章节 | 文档 | 内容 |
|---|---|---|
| 01 | [01-方案设计.md](01-方案设计.md) | 背景、目标、范围、关键决策、整体架构与登录流程 |
| 02 | [02-接口对接.md](02-接口对接.md) | 数据实体、LoginController、AuthService 与 HttpClient 对接 |
| 03 | [03-页面交互.md](03-页面交互.md) | LoginPage 交互、ClientContext、LoginController、MainWindow 衔接 |
| 04 | [04-测试与验收.md](04-测试与验收.md) | 测试策略、用例清单、实施步骤、验收标准 |
| 05 | [05-安全与限制.md](05-安全与限制.md) | 安全边界、已知限制、后续演进 |

## 一分钟概览

- **目标**：把客户端 `LoginPage` 从演示登录升级为真实调用 `fgs-service` 邮箱验证码登录，登录成功进入主界面。
- **范围**：邮箱验证码发送、邮箱验证码登录、错误提示与按钮状态、令牌内存保存、刷新令牌方法、登录后主界面切换。
- **不做**：账号密码登录、扫码登录、微信和 QQ 登录、令牌本地持久化、自动登录、登出入口。
- **关键约定**：
  1. `LoginPage` 只做展示、输入校验与发出数据实体，不持有 Service，不直接访问网络。
  2. `ClientContext` 持有 `HttpClient`、`Session`、`AuthService`、`LoginController`，由 `main.cpp` 或 `CliRunner` 创建。
  3. `LoginController` 接收 UI 数据实体并调用 `AuthService`，把结果转为结果实体发回界面。
  4. `MainWindow` 只接收非拥有型 `LoginController` 指针，负责信号连接与页面切换，不创建业务 Service。
  5. 令牌仅保存在 `http::Session` 内存中，应用重启后重新登录；`AppSettings` 仍只记住账号邮箱。
  6. 账号密码、扫码、微信、QQ 入口改为明确占位提示，不再触发假登录成功。
  7. 开发环境后端返回 `devCode` 时，登录页可直接显示该验证码，方便本地联调。

## 实施状态

客户端登录接入已全部实现：

- `LoginPage`：邮箱验证码信号与结果槽改为数据实体，占位入口提示
- `ClientContext`：持有 `HttpClient`、`Session`、`AuthService`、`LoginController`
- `LoginController`：接收 UI 请求实体并调用 `AuthService`，转发结果实体
- `AuthService`：构造注入 `HttpClient` 与 `Session`，方法收发 DTO 实体
- `MainWindow`：接收非拥有型 `LoginController`，只做信号连接与页面切换
- `main.cpp` 与 `CliRunner`：创建 `ClientContext` 并传入 `MainWindow`
- 测试：`FGS --selftest` 171 项通过，`fgs-net-tests` 46 项通过，真实联调 7 项通过
- 文档已同步状态与验收记录
