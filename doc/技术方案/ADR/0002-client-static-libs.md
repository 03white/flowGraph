# 0002. 客户端拆分为 fgs-core / fgs-app 静态库与独立测试目标

> 状态：已接受
> 日期：2026-12-31
> 关联文档：`doc/技术方案/客户端架构重构方案.md`

## 背景

客户端原有 2.7 万行代码全部编译进单个 `FGS` 可执行目标，核心逻辑无法脱离 Qt Widgets 做单测；`MainWindow.cpp` 4745 行、`Canvas.cpp` 4381 行，职责混杂；UI 直接读写 QSettings 与网络。

## 决策

- CMake 拆分为四个目标：
  - `fgs-core`，STATIC：`core/ + command/ + io/ + render/`，只链接 `Qt6::Gui` / `Qt6::PrintSupport`，可选 `Qt6::Svg`。
  - `fgs-app`，STATIC：`app/AppSettings + net/ + services/ + storage/ + ai/`，只链接 `fgs-core` 与 `Qt6::Network`，不依赖 Widgets。
  - `FGS`，可执行：`ui/ + main.cpp + app/CliRunner + resources`，链接 `fgs-app`、`fgs-core`、Qt Widgets。
  - `fgs-tests`，可执行测试：`src/tests/CoreSmokeTest.cpp`，仅链接 `fgs-core`，接入 CTest。
- 暂不引入动态库，dll/so/dylib。

## 备选方案

- **全量动态库化**：跨平台部署、签名、Qt 元对象/资源跨库与 ABI 管理成本高，当前单客户端分发收益低。
- **仅目录分层不拆库**：无法用链接器约束依赖方向，也已放弃。

## 后果

- 部署仍是单可执行文件，打包/签名/安装脚本无需额外处理运行时库。
- `fgs-core` / `fgs-app` 作为编译期边界，违反依赖方向会直接构建失败。
- 未来如出现插件化需求，导入/导出器、图形包，再单独设计 Qt 插件或独立动态库，不顺带动态化整个客户端。
