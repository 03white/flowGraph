# 登录鉴权模块 auth 设计文档

> 状态：已实现
> 适用范围：fgs-service v0.1
> 最后更新：2026-12-31
> 关联代码：`fgs-service/src/common/auth/`、`fgs-service/src/common/mail/`、`fgs-service/src/common/cache/redis.ts`、`fgs-service/src/common/database/mysql.ts`
> 关联文档：[ADR 0004](../ADR/0004-auth-jwt-email-code.md)、[服务端架构](../服务端架构.md)、[接口设计](../接口设计.md)、[数据库设计](../数据库设计.md)

## 本文档导航

| 章节 | 文档 | 内容 |
|---|---|---|
| 01 | [01-方案设计.md](01-方案设计.md) | 背景、目标、范围、关键决策、登录流程、模块目录与开发模式 |
| 02 | [02-数据库设计.md](02-数据库设计.md) | `sys_user` 表结构、字段约定、索引 |
| 03 | [03-接口设计.md](03-接口设计.md) | 4 个接口的请求/响应/校验/错误码 |
| 04 | [04-测试与验收.md](04-测试与验收.md) | 测试策略、用例清单、实施步骤、验收标准 |
| 05 | [05-安全与限制.md](05-安全与限制.md) | 安全边界、已知限制、后续演进 |

## 一分钟概览

- **目标**：提供真实可用的邮箱验证码登录，替换客户端 `LoginPage` 演示登录，为后续业务模块提供 `req.auth.userId`。
- **接口**：`POST /auth/email-code`、`POST /auth/login/email`、`POST /auth/refresh`、`GET /auth/me`。
- **数据**：新增 `sys_user` 表，邮箱唯一，单角色，支持禁用状态，预留密码哈希字段。
- **复用公共层**：JWT、鉴权中间件、Redis 验证码，6 位/5 分钟/60 秒冷却、邮件发送、MySQL 连接池、统一响应/错误码。

## 已确定的关键决策

详见 [01-方案设计](01-方案设计.md)。

1. 首次邮箱验证码登录**自动创建用户**。
2. 邮箱是唯一登录标识，入库前统一 `trim().toLowerCase()`。
3. 验证码**校验成功后才消费**，输错不失效。
4. 单角色 `role` 字段，JWT 输出 `roles: [role]` 兼容后续扩展。
5. refreshToken 为无状态 JWT，暂不做服务端吊销黑名单。
6. `status = 0` 禁用账号禁止登录/刷新/取信息，返回错误码 `30008`。
7. 开发环境且 `MAIL_ENABLED=false` 时通过日志与 `data.devCode` 提供验证码；生产环境绝不返回。

## 实施状态

已按设计完成实现：

- 后端模块：`fgs-service/src/auth/`
- 数据库脚本：`fgs-service/sql/001_auth.sql`
- 测试：`fgs-service/test/auth-module.test.ts`
- 验证结果：`npm run typecheck`、`npm test` 31 项、`npm run build` 全部通过
- 客户端登录页接入 `AuthService` 留待后续联调
