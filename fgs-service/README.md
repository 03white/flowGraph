# FGS Service

FGS 后端服务，TypeScript + Node.js + Express，分层模型参考 01start 后端模板：公共层 `common` + 按业务领域垂直切分的业务模块。

## 目录结构

```
src/
  index.ts                       进程入口：加载 .env、启动 HTTP 服务、优雅退出
  app.ts                         Express 应用装配 拦截器、路由、全局异常、Swagger
  routes.ts                      各业务模块 controller 的统一挂载点
  common/                        公共层 与业务无关的基础架构
    auth/                        鉴权公共能力
      jwt.ts                     签发/校验 accessToken、refreshToken
      password.ts                bcrypt 密码哈希与校验
      auth.middleware.ts         authenticate / optionalAuthenticate / requireRoles
      email-code.ts              邮箱验证码生成、Redis 存储、冷却与校验
    cache/redis.ts               Redis 客户端 ioredis，懒连接与常用读写 helper
    code/error-code.ts           统一错误码：系统码、用户码、错误层级
    config/env.ts                环境变量配置 服务、JWT、MySQL、Redis、MQ、Mail、日志
    constant/                    公共常量 服务信息、请求头、分页默认值
    context/request-context.ts   请求上下文 AsyncLocalStorage，对应 ThreadLocal
    database/mysql.ts            MySQL 连接池 mysql2/promise：query/execute/事务/ping/关闭
    docs/openapi.ts              OpenAPI 3.0 文档定义
    domain/
      response.dto.ts            统一响应体 ResponseDTO code/level/ok/msg/data
      page.param.ts              分页入参 PageParam
      page.result.ts             分页出参 PageResult
    exception/business-exception.ts  业务异常与 HTTP 异常 AppException / BusinessException / BadRequestError / NotFoundError 等
    interceptor/                 拦截器：
      requestContext.ts          请求 ID 与上下文初始化
      requestLogger.ts           HTTP 访问日志 方法/路径/状态码/耗时
      cors.ts                    跨域
      notFound.ts                404 兜底
      errorHandler.ts            全局异常拦截，统一转换为 ResponseDTO
      asyncHandler.ts            async 控制器异常转发包装
      repeatSubmit.ts            基于 Redis 的防重复提交中间件
    logger/logger.ts             结构化日志 支持 LOG_LEVEL 与 requestId 注入
    mail/mailer.ts               SMTP 邮件发送 nodemailer
    mq/rabbitmq.ts               RabbitMQ 发布/消费封装 amqplib
    util/
      page.util.ts               分页参数解析、PageResult 构造
      string.util.ts             字符串判空工具
      validator.util.ts          邮箱等校验工具
  auth/                          登录鉴权模块
    controller/auth.controller.ts
    service/auth.service.ts
    dao/auth.dao.ts
    domain/
      dto/auth.dto.ts
      vo/auth.vo.ts
      do/user.do.ts
      enums/auth-scene.enum.ts / user-status.enum.ts
  health/                        健康检查模块
    controller/health.controller.ts
    service/health.service.ts
    domain/{dto,vo}
    dao/
  sample/                        示例业务模块 参考 01start 示例表 sample 的完整 CRUD
    controller/sample.controller.ts
    service/sample.service.ts
    dao/sample.dao.ts            内存实现，后续可替换为 MySQL DAO
    domain/
      vo/sample.vo.ts
      dto/sample.dto.ts          入参校验与 DTO 解析
      do/sample.do.ts            对应 sample 表字段
      enums/sample-sex.enum.ts
test/                            单元测试 + 接口测试 node:test
sql/001_auth.sql                 登录鉴权用户表建表脚本
```

分层约定，每个业务模块目录内，如 `src/sample/`：

- `controller`：接收请求、参数校验与 DTO 转换、调用 service、返回 `ResponseDTO`
- `service`：业务逻辑编排，调用 dao / 领域对象
- `dao`：数据访问，后续接入 MySQL / Redis 等
- `domain/vo`：返回给前端的视图对象
- `domain/dto`：请求入参 / 模块间传输对象
- `domain/do`：与数据库表对应的数据对象
- `domain/enums`：枚举、常量

新增领域模块，如 `documents`、`ai` 时，复制 `sample/` 的分层结构，并在 `src/routes.ts` 中挂载对应 controller。

## 接口约定

统一响应体，`ResponseDTO<T>`：

```json
// 成功
{ "code": 0, "level": null, "ok": true, "msg": "success", "data": {} }

// 失败 HTTP 状态码与错误码同时生效
{
  "code": 30001,
  "level": "user",
  "ok": false,
  "msg": "参数错误",
  "data": { "requestId": "xxx", "details": { "field": "name" } }
}
```

- 错误码：`0` 成功；`10001+` 系统错误；`30001+` 用户侧错误，参数错误 30001、数据不存在 30002、已存在 30003、无权限 30005、未登录 30007、账号禁用 30008、验证码错误 30011、验证码发送频繁 30012 等
- 错误层级：`system` / `user` / `unexpected`
- 请求头 `x-request-id` 会透传，未传时服务端自动生成并在响应头回传；同时写入请求上下文与日志
- 请求体 JSON 格式错误由全局异常拦截器统一返回 400

## 常用中间件与鉴权

以下能力均为懒连接/懒初始化，服务启动不依赖外部中间件在线；首次使用时才建立连接，优雅退出时统一关闭。

### 鉴权

```ts
import { authenticate, requireRoles } from "./common/auth/auth.middleware.js";
import { signAccessToken, signRefreshToken, verifyRefreshToken } from "./common/auth/jwt.js";
import { hashPassword, verifyPassword } from "./common/auth/password.js";

// 登录成功后签发
const accessToken = signAccessToken({ id: user.id, username: user.username, roles: ["user"] });
const refreshToken = signRefreshToken({ id: user.id });

// 路由保护：支持 x-access-token 或 Authorization: Bearer <token>
router.get("/profile", authenticate, handler);
router.post("/admin", authenticate, requireRoles("admin"), handler);
```

- 令牌载荷：`userId / username / roles / type (access|refresh)`，通过 `JWT_SECRET`、`JWT_ACCESS_EXPIRES_IN`，默认 2h、`JWT_REFRESH_EXPIRES_IN`，默认 7d，配置
- 校验通过后会写入请求上下文，`getRequestUserId()` 可读取

### 邮箱验证码登录，Redis

```ts
import { createEmailVerificationCode, verifyEmailVerificationCode } from "./common/auth/email-code.js";
import { sendMail } from "./common/mail/mailer.js";

const code = await createEmailVerificationCode("login", email, { ttlSeconds: 300, cooldownSeconds: 60 });
await sendMail({ to: email, subject: "FGS 登录验证码", text: `验证码：${code}，5 分钟内有效` });
// 登录时校验 默认校验成功即消费
await verifyEmailVerificationCode("login", email, inputCode);
```

- 验证码存 Redis，带 `REDIS_KEY_PREFIX`，默认 6 位、5 分钟有效、60 秒发送冷却；重复发送返回错误码 `30012`
- `MAIL_ENABLED=false` 时 `sendMail` 只写告警日志不真正发信，方便本地开发

### MySQL / Redis / RabbitMQ / 邮件

```ts
import { mysqlQuery, mysqlExecute, withMysqlTransaction, pingMysql } from "./common/database/mysql.js";
import { redisGet, redisSet, redisSetIfAbsent, redisDel, pingRedis } from "./common/cache/redis.js";
import { publishMessage, consumeMessage } from "./common/mq/rabbitmq.js";

const rows = await mysqlQuery("SELECT * FROM sample WHERE id = ?", [id]);
await withMysqlTransaction(async (conn) => {
  await conn.execute("UPDATE sample SET age = ? WHERE id = ?", [31, id]);
});

await redisSet("demo:key", "value", 60);
await publishMessage("document.changed", { documentId: "d1" });
await consumeMessage("document-sync", "document.changed", async (msg) => {
  // 处理消息，成功后自动 ack；失败 nack
});
```

- 防重复提交：`router.post("/submit", repeatSubmit({ windowSeconds: 3 }), handler)`，重复请求返回错误码 `30004`
- 启动与退出日志使用结构化日志；退出时自动关闭 MySQL 连接池、Redis、RabbitMQ 连接与邮件传输
- 配置项见 `.env.example`；生产环境必须显式配置 `JWT_SECRET`

## 接口文档，Swagger / OpenAPI

参考 01start 后端的 Swagger/knife4j 文档能力，服务启动后可直接访问：

- Swagger UI：`http://localhost:3000/swagger/`
- OpenAPI JSON：`http://localhost:3000/api-docs.json`

接口定义位于 `src/common/docs/openapi.ts`，新增模块时同步补充 paths 与 schemas。路径按当前 `API_PREFIX` 生成。

## Docker 构建与运行

```bash
cd fgs-service
docker build -t fgs-service:0.1.0 .
docker run --rm -p 3000:3000 --env-file .env fgs-service:0.1.0
```

- 多阶段构建：`node:22-alpine` 构建 TypeScript，运行阶段仅安装生产依赖并以非 root 用户 `node` 运行
- 内置 `HEALTHCHECK`：定时请求 `/health`
- `.dockerignore` 已排除 `node_modules`、`dist`、`.env`、测试文件等
- 容器内默认监听 `0.0.0.0:3000`，可通过环境变量覆盖

## 环境变量

复制 `.env.example` 为 `.env` 后按需修改：

| 变量 | 默认值 | 说明 |
|---|---|---|
| `NODE_ENV` | `development` | `development` / `production` / `test` |
| `HOST` | `0.0.0.0` | 监听地址 |
| `PORT` | `3000` | 监听端口 |
| `API_PREFIX` | `/api/v1` | 业务 API 统一前缀，探活 `/health` 不带前缀 |
| `CORS_ORIGIN` | `*` | 允许跨域来源 |
| `BODY_LIMIT` | `1mb` | JSON 请求体大小上限 |
| `LOG_LEVEL` | `info` | 日志级别：`debug` / `info` / `warn` / `error` |
| `JWT_SECRET` | 开发默认值 | JWT 密钥，生产环境必填 |
| `JWT_ACCESS_EXPIRES_IN` / `JWT_REFRESH_EXPIRES_IN` | `2h` / `7d` | 令牌有效期 |
| `JWT_ISSUER` | `fgs-service` | 令牌签发者 |
| `DB_HOST` / `DB_PORT` / `DB_USER` / `DB_PASSWORD` / `DB_NAME` | `127.0.0.1` / `3306` / `root` / 空 / `fgs` | MySQL 连接 |
| `DB_POOL_SIZE` / `DB_CHARSET` | `10` / `utf8mb4` | MySQL 连接池与字符集 |
| `DB_ALLOW_PUBLIC_KEY_RETRIEVAL` | `false`，示例文件为 `true` | 本地无 TLS 连接 MySQL 8 caching_sha2_password 时设为 `true` |
| `REDIS_HOST` / `REDIS_PORT` / `REDIS_PASSWORD` / `REDIS_DB` | `127.0.0.1` / `6379` / 空 / `0` | Redis 连接 |
| `REDIS_KEY_PREFIX` / `REDIS_CONNECT_TIMEOUT_MS` | `fgs:` / `5000` | Redis key 前缀与连接超时 |
| `MQ_ENABLED` / `MQ_URL` | `true` / `amqp://guest:guest@127.0.0.1:5672` | RabbitMQ 开关与地址 |
| `MQ_EXCHANGE` / `MQ_EXCHANGE_TYPE` / `MQ_QUEUE_PREFIX` | `fgs.events` / `topic` / `fgs.` | 交换机与队列前缀 |
| `MAIL_ENABLED` / `MAIL_HOST` / `MAIL_PORT` / `MAIL_SECURE` | `false` / `127.0.0.1` / `1025` / `false` | SMTP 配置 |
| `MAIL_USER` / `MAIL_PASSWORD` / `MAIL_FROM` | 空 / 空 / `FGS <no-reply@fgs.local>` | SMTP 账号与发件人 |

## 命令

```bash
npm install
npm run dev        # 开发热重载
npm run typecheck  # 类型检查
npm test           # 运行测试
npm run build      # 编译到 dist/
npm start          # 运行编译产物
```

## 示例模块接口，`/api/v1/sample`

| 方法 | 路径 | 说明 |
|---|---|---|
| GET | `/sample/page?pageNum=1&pageSize=10&name=&sex=` | 分页查询，name 模糊、sex 精确 |
| GET | `/sample/:id` | 按 id 查询详情 |
| POST | `/sample` | 新增，body：`{ name, sex, age }`，校验失败返回 400 |
| PUT | `/sample/:id` | 更新，body 至少传 `name` / `sex` / `age` 之一 |
| DELETE | `/sample/:id` | 删除 |

`sample` 表字段参考 01start 示例表：`id / name / sex / age / create_by / create_time / update_by / update_time`；
当前 DAO 为内存实现并内置 3 条示例数据，重启后重置。

健康检查：`GET /health`，或 `/api/v1/health`，返回统一响应体；`?detail=true` 额外返回 `uptimeSeconds`。
