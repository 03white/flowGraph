# 0004. 鉴权采用 JWT + 邮箱验证码与 Redis 验证码存储

> 状态：已接受
> 日期：2026-12-31
> 关联文档：`fgs-service/README.md`、`doc/技术方案/服务端架构.md`

## 背景

客户端登录页目前为界面演示，服务端需要提供统一的登录鉴权能力，支持「邮箱验证码登录」等常见方式，并让后续业务模块，文档管理、AI 代理等，通过统一中间件获取当前用户。

## 决策

- 采用无状态 JWT，`jsonwebtoken`：
  - access token 载荷：`userId / username / roles / type=access`；refresh token `type=refresh`
  - 通过 `JWT_SECRET`、`JWT_ACCESS_EXPIRES_IN`，默认 `2h`、`JWT_REFRESH_EXPIRES_IN`，默认 `7d`、`JWT_ISSUER` 配置
  - 生产环境缺少 `JWT_SECRET` 时启动直接报错
- 请求头同时兼容 `Authorization: Bearer <token>` 与 `x-access-token: <token>`，延续 01start 习惯
- 鉴权中间件，`common/auth/auth.middleware.ts`：
  - `authenticate` / `optionalAuthenticate` / `requireRoles(...)`
  - 校验通过后把 `userId / username / roles` 写入 `AsyncLocalStorage` 请求上下文
- 密码使用 `bcryptjs` 哈希，`hashPassword / verifyPassword`
- 邮箱验证码：
  - 存 Redis，key 前缀 `fgs:`，key 为 `auth:email-code:<scene>:<email>`，默认 6 位、5 分钟有效、60 秒发送冷却
  - 错误码：`30011` 验证码错误/过期、`30012` 发送过于频繁
  - 发送邮件走 `common/mail/mailer.ts`，`nodemailer`，`MAIL_ENABLED=false` 时只记录告警日志不真正发信
- 客户端通过 `services/AuthService` 调用后续 `/api/v1/auth/*` 接口，`net/ApiClient` 自动附带鉴权头。

## 备选方案

- **服务端 Session + Redis**：需要维护会话存储与过期清理，后续多端/横向扩展还需处理共享；当前先选无状态 JWT。
- **仅账号密码登录**：需求明确需要邮箱验证码登录，已包含验证码基础设施。

## 后果

- 当前只完成公共中间件与工具，业务 `auth` 模块，发送验证码、验证码登录、用户表、刷新令牌等 Controller/Service/DAO，仍需按 `sample` 结构补齐。
- 登录页尚未接入真实 `AuthService`，待 auth 接口完成后联调；未实现 token 吊销/黑名单，如需强制下线后续可加 Redis 黑名单。
