# 0001. 仓库拆分为 fgs-client 与 fgs-service 的 monorepo 结构

> 状态：已接受
> 日期：2026-12-31
> 关联文档：`doc/技术方案/技术方案.md`、`doc/技术方案/客户端架构重构方案.md`

## 背景

项目从单一 Qt 桌面客户端演进为「桌面客户端 + 后端服务」，需要统一管理客户端与服务端的代码、文档和发布流程，同时保留按技术栈对比多个后端实现，cpp / java / go / ts，的分支空间。

## 决策

- 仓库采用 monorepo：`fgs-client/` 存放 Qt/C++ 桌面客户端，`fgs-service/` 存放当前 TypeScript 后端服务。
- 文档、CI/Release 工作流保留在仓库根目录，`doc/`、`.github/workflows/`；服务端相关发布暂不进入客户端 DMG/安装包流程。
- 客户端 CMake 工程整体迁入 `fgs-client/`，构建产物、打包脚本、安装脚本均以 `fgs-client/` 为根；CI/Release 通过 `working-directory: fgs-client` 调用。

## 备选方案

- **分仓，client repo + service repo，**：需要跨仓同步接口/文档，个人或小团队协作成本更高，暂不采用。
- **继续根目录混放**：构建脚本和服务端工程混在一起，边界不清，已放弃。

## 后果

- 根 README 需明确两部分入口；文档中历史 `src/...` 路径属于旧结构，当前目录以 `doc/技术方案/技术方案.md` 第 2 节为准。
- CI 需要分别对 `fgs-client`，CMake/Qt，和 `fgs-service`，Node/TypeScript，执行检查。
