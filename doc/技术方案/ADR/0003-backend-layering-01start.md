# 0003. 服务端采用 01start 风格的 common + 领域模块分层

> 状态：已接受
> 日期：2026-12-31
> 关联文档：`fgs-service/README.md`、`doc/技术方案/服务端架构.md`

## 背景

后端需要在 TypeScript / Java / C++ / Go 等多技术栈分支之间保持一致的接口与代码组织，降低团队理解和联调成本；前期已搭建一版按全局 `controller/service/domain` 分层的骨架，对照 01start 后端模板，Java SmartTMS：`tms-common` + `tms-admin` 领域模块，后需要统一约定。

## 决策

- 采用领域垂直切分的模块结构：

```
fgs-service/src/
  app.ts / index.ts / routes.ts
  common/         公共层：错误码、ResponseDTO、分页、请求上下文、拦截器、日志、数据库/缓存/MQ/邮件/鉴权工具、Swagger 定义
  <domain>/       业务模块 如 health、sample：controller/ + service/ + dao/ + domain/{vo,dto,do,enums}
```

- 不使用 `module/` 多一层前缀，模块直接放在 `src/<domain>/`。
- 统一采用 `ResponseDTO{code,level,ok,msg,data}` 与错误码体系，保留 HTTP 状态码语义；参数校验失败等由全局异常拦截器统一输出。
- 同时提供 Swagger UI，`/swagger/`，与 OpenAPI JSON，`/api-docs.json`。
- 公共能力与业务无关：MySQL / Redis / RabbitMQ / Mail / JWT 等均为懒初始化封装，放在 `common/`。

## 备选方案

- **全局分层，src/controller、src/service、src/domain，**：领域扩展时跨目录跳转多，且不符合同组 01start 模板习惯，已调整为按模块垂直切分。
- **完整微服务化，参考 01start Java 的 Nacos/Gateway/Sentinel，**：当前处于单体服务阶段，先做模块化单体，等有明确拆分需求再引入。

## 后果

- 新模块复制 `src/sample/` 即可获得完整分层示例，DTO 校验、DO/DAO/VO 转换、Service、Controller 挂载。
- 跨技术栈分支可以按相同模块/接口组织对比实现。
- 所有新接口需要同步更新 `common/docs/openapi.ts` 与 `doc/技术方案/接口设计.md`。
