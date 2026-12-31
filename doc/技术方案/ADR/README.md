# 架构决策记录，ADR

> 状态：活文档 · 最后更新：2026-12-31

ADR，Architecture Decision Record，用于记录影响长期结构的决策：背景、决策、备选方案与后果。已接受的 ADR 不直接改写；决策变更时新增一篇 ADR，并在旧 ADR 中标注“已被 000N 取代”。

| 编号 | 标题 | 状态 |
|---|---|---|
| [0001](0001-monorepo-client-service.md) | 仓库拆分为 fgs-client 与 fgs-service 的 monorepo 结构 | 已接受 |
| [0002](0002-client-static-libs.md) | 客户端拆分为 fgs-core / fgs-app 静态库与独立测试目标 | 已接受 |
| [0003](0003-backend-layering-01start.md) | 服务端采用 01start 风格的 common + 领域模块分层 | 已接受 |
| [0004](0004-auth-jwt-email-code.md) | 鉴权采用 JWT + 邮箱验证码与 Redis 验证码存储 | 已接受 |

## 模板

```markdown
# 000N. 标题

> 状态：提议 / 已接受 / 已取代
> 日期：YYYY-MM-DD
> 关联文档：...

## 背景
## 决策
## 备选方案
## 后果
```
