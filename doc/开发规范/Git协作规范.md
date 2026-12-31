# FGS Git 协作规范

> 状态：活文档
> 适用范围：全仓库
> 最后更新：2026-12-31
> 关联文档：`doc/README.md`、`doc/开发规范/编码规范.md`

## 1. 分支约定

- `main`：稳定分支，保持可构建、可发布；不直接在 `main` 上做实验性开发。
- 功能/修复分支从 `main` 切出，命名体现范围与主题：
  - 客户端：`feat/client-xxx`、`fix/client-xxx`
  - 服务端：`backend/ts`，当前多技术栈对比分支、`feat/service-xxx`、`fix/service-xxx`
  - 文档：`docs/xxx`
- 多后端技术栈对比分支统一以 `backend/<stack>` 命名，现有 `backend/cpp`、`backend/java`、`backend/go`、`backend/ts`，合并前与团队确认。

## 2. 提交信息

参考现有提交风格，优先使用 `type(scope): 描述`，Conventional Commits：

```text
feat(client): 新增 xxx 交互
fix(client): 修复 xxx 问题
feat(service): 新增 auth 邮箱验证码登录
docs: 同步服务端架构与接口文档
refactor(client): 拆分 Canvas 实现文件
release: v1.7.0 — xxx
```

- 标题简洁说清“做了什么”，正文说明“为什么”与影响范围；涉及界面改动可附截图说明。
- 不提交构建产物，`build/`、`dist/`、`node_modules/`、`.env` 等，均在 `.gitignore` 中。
- 不提交个人 IDE 配置、临时日志、`.DS_Store`。

## 3. 提交前检查

### 客户端，fgs-client

```bash
cd fgs-client
cmake --build --preset macos-clang-ninja-release -j 4
ctest --test-dir build/macos-clang-ninja -C Release --output-on-failure
./build/macos-clang-ninja/Release/FGS.app/Contents/MacOS/FGS --selftest
```

- 修改了 UI 交互/视觉：运行 `--selftest`，全 PASS，并按需用 `--demo --screenshot` 验证截图。
- 修改了 `core/command/io/render`：同步补充 `fgs-client/src/tests/CoreSmokeTest.cpp` 或相关测试。
- 修改了 QSS：确认放在 `fgs-client/resources/styles/app.qss` 并已登记到 `resources.qrc`。

### 服务端，fgs-service

```bash
cd fgs-service
npm run typecheck
npm test
npm run build
```

- 修改接口/错误码/环境变量：同步更新 `fgs-service/README.md`、`.env.example`、`src/common/docs/openapi.ts` 与 `doc/技术方案/接口设计.md`。
- 修改公共中间件/鉴权/数据库访问：补充对应单元测试；新增外部中间件依赖需说明本地运行前置条件。

## 4. PR / 合并检查清单

- [ ] 变更范围聚焦，可独立回滚
- [ ] 客户端/服务端构建与测试通过
- [ ] 文档是否需要同步：需求/架构/接口/数据库/发布流程/ADR
- [ ] 新增配置项是否更新 `.env.example` 与 README
- [ ] 无敏感信息/密钥/真实 token 入库
- [ ] 涉及接口变更：客户端 `HttpClient/AuthService` 与 Swagger 文档是否同步

## 5. 发布

- 版本号在 `fgs-client/CMakeLists.txt` 与 `fgs-client/installer/windows/FGS.iss` 同步维护。
- 打 tag，如 `v1.7.0`，前确认 `doc/发布/发布文档.md`、Release Notes 与 CI 状态；发布流程见 `doc/发布/GitHub发布与CICD.md`。
- Release Notes 发布后作为历史归档，不再回改。
