# FGS 流程图

FGS，FlowGraph Studio，采用 `client` / `service` 分层架构：

- **`fgs-client/`**：桌面客户端，基于 Qt 6 + QPainter 手写绘制的流程图软件，不使用 QGraphicsView 框架
- **`fgs-service/`**：后端服务，TypeScript + Node.js + Express，详见 `fgs-service/README.md`

文档：

- 需求文档：`doc/需求分析/需求分析.md`
- 技术方案：`doc/技术方案/技术方案.md`
- 文档总索引：`doc/README.md`
- 客户端架构重构方案：`doc/技术方案/客户端架构重构方案.md`
- 客户端分层重构方案：`doc/技术方案/客户端分层重构方案.md`
- 后端服务说明：`fgs-service/README.md`

## 目录结构

```
fgs-client/                 桌面客户端 Qt 6 / C++17
  CMakeLists.txt            客户端构建入口 目标：fgs-core / fgs-app / FGS / fgs-tests
  src/main.cpp              入口 字体、参数、启动；selftest 在 app/CliRunner
  src/app/                  应用层：ClientContext、controllers/LoginController、AiController、SettingsController、DocumentController、CliRunner
  src/core                  几何、视口变换、数据模型、图形定义、AI 流程图排版与画布指令协议
  src/command               撤销重做命令栈
  src/io                    文件读写与 PNG / PDF / SVG 导出
  src/render                渲染公共代码
  src/common/               基础设施：http 客户端与拦截器、auth 会话、settings 设置封装
  src/service/              业务服务：auth 登录鉴权、ai 对话与历史存储
  src/ui/theme/             主题色与通用尺寸常量
  src/ui/view               页面 MainWindow 主窗口、HomePage 首页、LoginPage 登录页、AiAssistantPage AI 页面
  src/ui/component/ai       AiMarkdown 纯 UI 渲染组件
  src/ui/component/editor   Canvas 画布 按职责拆分为多文件、PropertyPanel 属性面板
  src/ui/component/button/container/icon/popup/tab/widget/window  通用 UI 组件
  src/tests/                核心库冒烟测试 fgs-tests
  resources/icons/ui        SVG 线性/填充图标 自动着色
  resources/icons/app       应用图标源与各平台产物
  resources/styles/app.qss  客户端全局 QSS 样式 通过 qrc 资源加载
  scripts/                  构建与打包脚本
  installer/                Windows 安装脚本
fgs-service/                后端服务 TypeScript / Node.js / Express
  src/index.ts              进程入口 .env 加载、监听、优雅退出
  src/app.ts                Express 应用装配
  src/common/               公共层：错误码、ResponseDTO、PageParam/PageResult、请求上下文、日志、拦截器、鉴权、缓存、数据库、MQ、邮件、Swagger 文档、工具
  src/routes.ts             业务模块 controller 统一挂载
  src/health/               健康检查模块
  src/auth/                 登录鉴权模块：邮箱验证码登录、刷新令牌、当前用户
  src/sample/               示例业务模块 controller / service / dao / domain{vo,dto,do,enums}
  sql/001_auth.sql          sys_user 用户表建表脚本
  test/                     接口测试
doc/                        需求、技术方案与发布文档
```

## 客户端构建

依赖：Qt 6.4+、CMake 3.25+，支持 CMakePresets.json v6、C++17 编译器、Ninja，Ninja 类预设。macOS 标题栏与标签融合需要使用 Qt 6.9+，CI/Release 使用 Qt 6.9.0。

以下构建命令在 `fgs-client/` 目录下执行，先 `cd fgs-client`。构建统一通过 `fgs-client/CMakePresets.json` 选择「平台 · 编译器套件」，产物输出到 `fgs-client/build/<configure-preset>/`：

| 平台 | configure preset | 生成器 / 编译器 | Qt 来源 |
|---|---|---|---|
| Windows | `windows-msvc-vs2022` | Visual Studio 17 2022 / MSVC x64 | 官方 Qt，`QT_DIR` / `QT_ROOT_DIR` / `CMAKE_PREFIX_PATH` |
| Windows | `windows-msvc-vs2026` | Visual Studio 18 2026 / MSVC x64 | 同上 |
| Windows | `windows-msvc-ninja` | Ninja Multi-Config / MSVC x64，需 Developer PowerShell | 同上 |
| macOS | `macos-clang-ninja` | Ninja Multi-Config / AppleClang arm64 | 官方 Qt，`QT_DIR` / `QT_ROOT_DIR` / `CMAKE_PREFIX_PATH` |
| macOS | `macos-clang-vcpkg` | Ninja Multi-Config / AppleClang arm64 | vcpkg 静态 Qt，`VCPKG_ROOT`，triplet `arm64-osx` |

每个 configure preset 都有对应的 build preset，`<configure-preset>-release` / `-debug`，`macos-clang-vcpkg` 仅 Release，同名 workflow preset 可一步完成配置 + 构建。

Qt 路径通过环境变量传入：`QT_DIR`，或 CI 的 `QT_ROOT_DIR`，或标准 `CMAKE_PREFIX_PATH`；也可追加 `-DCMAKE_PREFIX_PATH=...` 覆盖。

```bash
cd fgs-client
cmake --list-presets                  # 查看当前平台可用预设
```

**Windows，MSVC，官方 Qt 安装包，**

```bat
cd fgs-client
set QT_DIR=C:\Qt\6.9.0\msvc2022_64
cmake --preset windows-msvc-vs2022            :: 或本机 VS2026：windows-msvc-vs2026
cmake --build --preset windows-msvc-vs2022-release
:: 一步完成：
cmake --workflow --preset windows-msvc-vs2022-release

build\windows-msvc-vs2022\Release\FGS.exe
```

> Windows 构建后会自动执行 `windeployqt` 把 Qt 运行库/插件部署到 exe 同目录，可直接运行或在 VS 中调试；不需要时可设 `-DFLOWGRAPH_DEPLOY_QT=OFF` 关闭。

**macOS，Apple Silicon，**

官方 Qt，CI 同款：

```bash
cd fgs-client
export QT_DIR=/path/to/Qt/6.x/macos
cmake --preset macos-clang-ninja
cmake --build --preset macos-clang-ninja-release -j
open build/macos-clang-ninja/Release/FGS.app
```

vcpkg 静态 Qt，本机开发用，`$HOME/vcpkg`，仅 Release 库：

```bash
cd fgs-client
export VCPKG_ROOT=$HOME/vcpkg
cmake --workflow --preset macos-clang-vcpkg-release
# 运行
open build/macos-clang-vcpkg/Release/FGS.app
# 无 GUI 环境下可截图验证渲染
./build/macos-clang-vcpkg/Release/FGS.app/Contents/MacOS/FGS --screenshot /tmp/fg.png
```

> 静态 Qt 只有 Release 库，`macos-clang-vcpkg` 仅提供 Release。
> M4 的 SVG 导出/导入需要 `vcpkg install qt-svg`，当前未安装，CMake 中暂未链接。
> 需要个人化预设时新建 `CMakeUserPresets.json`，已在 `.gitignore` 中忽略。

## 服务端运行，fgs-service

依赖 Node.js 20.12+。默认监听 `http://0.0.0.0:3000`，业务 API 前缀 `/api/v1`，探活接口 `GET /health`，Swagger 文档 `GET /swagger/`，OpenAPI JSON：`/api-docs.json`。

```bash
cd fgs-service
npm install
cp .env.example .env
npm run dev        # 开发热重载
npm test           # 接口测试
npm run build && npm start
```

更多约定见 `fgs-service/README.md`。

## 发布与安装包，fgs-client

- 当前版本：**v1.7.0**，2026-12-31，版本说明见 `doc/发布/v1.7.0-ReleaseNotes.md`
- 发布文档：`doc/发布/发布文档.md`，v1.7.0，Windows x64 + macOS Apple Silicon
- 应用图标：`fgs-client/resources/icons/app/`，以 `flowgraph-icon.svg` 为设计源，含 1024/512/256 PNG、`FGS.icns`、`FGS.ico`
- macOS 打包：在 `fgs-client/` 下执行 `scripts/package_macos.sh [--preset <build-preset>] [--skip-build]`，构建 → ad-hoc 签名 → 生成 `fgs-client/dist/FGS-1.7.0-macOS-arm64.dmg`
- Windows：在 `fgs-client/` 下执行 `scripts/build_windows.bat [build-preset]`，按预设构建并 windeployqt 部署到 `build\deploy`，默认 `windows-msvc-vs2022-release`，→ Inno Setup 编译 `installer/windows/FGS.iss`

## 当前进度

| 里程碑 | 状态 |
|---|---|
| M0 工程骨架、主界面、页面画布、网格、缩放/平移 | 已完成 |
| M1 图元体系、选择/变换、层级、右键菜单 | 已完成 |
| M2 连接线，4 锚点吸附 | 已完成 |
| M3 文本渲染与就地编辑 | 已完成 |
| M4 撤销栈、文件读写、PNG/SVG/PDF、多页面 | 已完成 |
| M5 对齐分布、辅助线、美化、双平台打包 | 已完成，P1 范围 |
| UI / 信息架构 / 登录页 / AI 助手 / 无限画布，UX-01～UX-85，v1.6.0 | 已完成；AI 已接入真实 OpenAI 兼容接口与自由操作画布；支持循环动画、GIF 导出、无限画布自由平移、可调/可折叠流式图形面板、丝滑抽屉切换、彩色实心标签图标与首页文件表格 |
| 客户端分层重构、网络层、登录服务接入，v1.7.0 | 已完成，拆分 fgs-client 与 fgs-service，静态库化，HttpClient 与洋葱拦截器，邮箱验证码登录，AI 页面与控制器拆分，文档体系与 Docker |

> 说明：本文件中 `v1.1`～`v1.66` 等为 UX 功能迭代编号，对应需求编号 UX-01～UX-85；对外发布版本号以 `CMakeLists.txt` 与 `doc/发布/v1.x.x-ReleaseNotes.md` 为准，当前 **v1.7.0**。

## 已实现的交互，M0

- 滚轮上下滚动、Shift+滚轮左右滚动
- Ctrl+滚轮以鼠标位置为中心缩放，10% ~ 400%
- 按住空格或鼠标中键拖动平移画布
- Ctrl+0 实际大小、Ctrl+9 适应窗口、Ctrl+ +/- 缩放
- 页面菜单 / 属性面板可切换 A3/A4/A5、背景色、网格显示

## 已实现的交互，M1

- 左侧图形库点击任一图形 → 在画布上拖拽绘制，单击则按默认尺寸放置
- 单击选中、Ctrl+单击加选/减选、空白处拖拽框选、Ctrl+A 全选
- 拖动移动，网格吸附 5px 阈值，按住 Alt 临时关闭
- 8 个控制点缩放、顶部圆点旋转，15° 吸附，Alt 关闭
- 方向键微调 1px、Shift+方向键 10px
- Delete/Backspace 删除，Ctrl+C/X/V/D 复制/剪切/粘贴/复用
- 右键菜单：复制、剪切、粘贴、复用、删除
- 排列页：上移/下移/置顶/置底
- 状态栏实时显示图形数与选中数量

## 已实现的交互，M2

- 工具栏"连线"进入连线模式：从图形拖到另一个图形，松开自动吸附到最近的 4 边中点锚点
- 拖动过程中悬停图形会高亮 4 个锚点，最近的一个实心显示
- 连接线端点绑定图元 + 锚点，图形移动/缩放/旋转时自动跟随
- 单击连接线可选中，蓝色高亮 + 两端圆点，Delete 删除
- 工具栏"线宽 / 线型 / 起点 / 终点"作用于选中的连接线，同时作为新建连接线的默认值
- 删除图形时，挂在它上面的连接线一并删除
- 起点不在图形上、或终点落在空白处时自动取消创建

## 已实现的交互，M3

- 双击图形，或选中后按 F2，进入就地编辑，浮层 QTextEdit 支持中文输入法
- Enter 完成，Ctrl+Enter 换行，Esc 取消，点击别处自动提交
- 文字用 QTextDocument 排版：自动换行、超出裁剪、水平/垂直居中或左右对齐
- 工具栏字体、字号、加粗、斜体、下划线、字体颜色、对齐作用于选中图形，并作为新图形的默认样式
- 选中图形时工具栏自动回显它的文字样式
- 状态栏字数实时统计

## 已实现的交互，M4-1 撤销重做

- Ctrl+Z 撤销、Ctrl+Y / Ctrl+Shift+Z 重做，工具栏按钮随栈状态自动启用/禁用
- 覆盖：添加图形/连接线、删除，含级联的连接线、移动、缩放、旋转、方向键微调、
  文字修改、文字样式、连接线样式、层级调整、粘贴/复用
- 50 步上限；连续方向键微调自动合并为一步；新操作会清空重做栈

## 已实现的交互，M4-2 文件读写

- 工具栏「新建 / 打开 / 保存」，快捷键 Ctrl+N / Ctrl+O / Ctrl+S
- `.fg` 为 JSON 格式：页面设置 + 图元，几何/旋转/样式/文字，+ 连接线，端点锚点/样式/箭头
- `QSaveFile` 原子写入，保存失败不会破坏原文件
- 打开时校验格式与版本，损坏文件/版本过新会提示且不影响当前文档
- 标题栏显示文件名与未保存标记 `*`，关闭/新建/打开前提示保存
- 未知图形类型跳过，不因个别元素损坏导致整个文件打不开

## 已实现的交互，M4-3 导出

- 导出页工具栏：导出 PNG / 导出 PDF / 导出 SVG / 导出 GIF「动图」
- PNG：可选 1x / 2x / 3x 倍率、可选是否包含背景色
- PDF：矢量输出，页面尺寸与页面设置一致，1px = 0.75pt，文字可选中
- SVG：手写生成，不依赖 QtSvg，图形/连接线/文字为原生 SVG 元素
  `<desc>` 内嵌完整 JSON，重新打开可无损还原为可编辑文档
- 外部 SVG：尽力解析 rect / circle / ellipse / line / text 基本元素
- 打开对话框可选 `.fg` 或 `.svg`

## 已实现的交互，M4-4 多页面

- 底部页签条显示全部页面，点击切换；右侧 `+` 新建页面，继承当前页设置
- 页签双击重命名；右键菜单：新建页面 / 重命名 / 复制页面 / 左移 / 右移 / 删除
- 删除至少保留 1 页；新增与删除页面可撤销/重做，跨页面撤销有效
- 复制页面为深拷贝，图元、连接线、文字、样式全部复制，名称自动去重
- `.fg` 升级为 v2，`pages` 数组 + `activePage`，兼容读取 v1 单页文件
- PDF 导出按页面逐页输出；PNG/SVG 导出当前页

## 已实现的交互，M5

- 排列页：左/右/水平居中/顶端/底端/垂直居中 对齐，以选区包围盒为基准
- 水平/垂直等间距分布，要求 ≥3 个图形，间隙相等
- 等宽 / 等高，以选区中第一个图形为基准
- 智能辅助线：拖动时左/中/右、上/中/下 吸附到其他图元的对应线，阈值 5px，显示蓝色虚线参考线；按住 Alt 临时关闭
- 一键美化：「简约 / 商务 / 手绘」三套主题，作用于选中的图形，未选中时作用于整页；可撤销
- 打包脚本：`scripts/build_macos.sh`，vcpkg 静态 Qt，产物自带运行时、`scripts/build_windows.bat`，官方 Qt + windeployqt

## 补齐项，按需求对照后继续完善

- **属性面板**：右侧面板实时显示页面/图形/连接线属性；支持位置尺寸、旋转、填充/描边/线宽/线型/圆角/阴影、文字、层级、组合、锁定/隐藏；多选可批量修改样式；无选中时显示页面属性，背景、尺寸、横纵向、网格与吸附、显示全部隐藏图元
- **颜色选择**：系统色板 + 最近使用 + Hex 输入 + 无填充，透明
- **工具栏**：无选中时属性按钮置灰；支持显示/隐藏并持久化；字体/线条颜色、线宽/线型、路径类型，直线/折线/曲线、箭头样式
- **窗口**：首启默认按工作区自适应，70% 宽 × 80% 高，上限 960×700，最小 800×560，并居中，位置/尺寸/最大化状态记忆并多屏校验；标题栏多文档标签，Windows，/内容区顶部标签条，macOS；macOS 透明标题栏保留原生红绿灯；Windows 使用 DWM 原生圆角与阴影 + 矢量自绘最小化/最大化/关闭按钮
- **页面设置**：A3/A4/A5 预设 + 自定义宽高，100~10000px，+ 横向/纵向切换；网格间距；修改页面设置/页面重命名/页面顺序均支持撤销；页面页签显示序号；每页独立记忆视口缩放与滚动位置
- **图形库**：支持拖拽到画布，落点即左上角、分类折叠、搜索、最近使用持久化、更多图形展开
- **连接线进阶**：直线 / 正交折线 / 曲线；折线中段拖动调整拐点；选中连接线可编辑标签文字及背景色；标签与路径随文件/SVG 保存
- **选择/复制**：复制/粘贴/复用会一并复制图形之间的内部连线并重映射 ID；锁定图元不可移动/编辑/删除
- **SVG**：外部 SVG 支持 viewBox、transform、rect，含圆角、circle、ellipse、line、text、polyline、polygon、path，M/L/H/V/C/S/Q/T/Z，解析；导出支持折线/曲线路径与连接线标签
- **P2 补齐**：组合/取消组合，选中组合内任一图形即选中整组、锁定与隐藏、画布标尺与可拖动参考线、文本自动缩小适配、PNG 导出范围，当前页/全部页/全部页纵合并长图、PDF 导出当前页/全部页、复制为图片、最近打开文件列表、每 60 秒自动保存与启动恢复、内置模板，业务流程图/审批流/系统架构图，及将当前页保存为模板
- **体验优化 v1.1，UX-01～UX-03，**：悬停图形显示 4 个锚点、靠近锚点光标变十字；选中框虚线；从锚点直接拖出连接线，默认正交折线路由，端口 stub + 拐点选择 + 避开源/目标包围盒，拖动实时预览，靠近目标锚点自动吸附；旧 `.fg` 未写 route 的连接线仍按直线兼容
- **界面体验优化 v1.2，UX-04～UX-06，**：工具栏投影减淡为柔和底部投影；内容区改为 QGridLayout，工具栏卡片左对齐图形库面板、右对齐画布列，窄窗口按当前页横向滚动；右侧属性/网格/适应窗口三按钮改为 38×102px 竖向紧凑悬浮工具条，固定贴画布可视区域右上角，内缩 12px，不再占满整列高度
- **界面体验优化 v1.3，UX-07～UX-09，**：工具栏溢出隐藏横向滚动条，改为左右小箭头平滑翻页，到边界置灰；属性面板改为右侧滑出抽屉，默认收起，画布右缘固定 12px 边距，点击属性按钮 200ms 动画滑出并挤压画布左移，抽屉内卡片宽 288px；顶部“开始/排列/页面”页签选中指示条 200ms 平滑滑动
- **界面体验优化 v1.4，UX-10～UX-12，**：画布页面纸张阴影减淡为 7 层低透明度柔和投影；新增 CanvasBoard 圆角边框画板，圆角 11px + 1px 浅色边框，左贴图形库、底贴状态栏、上距工具栏约 8px、右侧距窗口边框 12px，圆角遮罩裁剪画布/页签；状态栏缩放滑块已选进度显示为蓝色 #3668D8
- **跨平台体验优化 v1.5，UX-13～UX-15，**：统一平台字体，Windows Microsoft YaHei UI / macOS PingFang SC，与手绘文字像素对齐、抗锯齿，修复 Windows 页签文字锯齿；Windows 标题栏最小化/最大化/关闭按钮改为 1px 矢量自绘，悬停/按下/还原图标/关闭红底白字；恢复上次窗口时按所在屏幕校验并保持最大化状态
- **界面体验与信息架构 v1.6，UX-16～UX-19，**：首启默认窗口按工作区比例自适应，宽 70%、高 80%，上限 960×700，最小 800×560；页面页签移至底部状态栏左侧，画布纵向回收页签行；标题栏多文档标签，Windows 内嵌标题栏、macOS 置内容区顶部，支持未保存标记/关闭/拖动排序/右键菜单/Ctrl+W；新增启动首页，新建空白 A4 横向/纵向/A3 横向、打开文件、最近文件、内置模板与我的模板
- **视觉与布局 v1.7，UX-20～UX-21，**：新增公共组件 `ContextMenu` 统一所有右键小菜单板，圆角白卡、圆角悬停项、柔和分隔线；统一美化文档标签页、页面标签页与滑动块，滚动条滑块、缩放滑块；内容区改为三列网格，属性抽屉展开/收起只挤压画布列，顶部 Ribbon 工具栏宽度保持不变；后续组件目录重构为 `src/ui/component/{ai,button,container,editor,icon,popup,tab,widget,window}` + `src/ui/view`
- **视觉统一 v1.8，UX-22～UX-25，**：移除画布顶部/左侧标尺刻度；图形库与属性面板圆角统一缩小为 6px、属性面板底色改为与图形库一致的浅灰 `#F5F5F5` 并统一美化数值/文本/下拉/复选/按钮输入控件；工具栏压缩高度，64→46、按钮 28px、面板圆角 8px 更紧凑，工具栏与悬浮工具条图标统一替换为线性 SVG 图标，正常/悬停/激活蓝/禁用灰自动着色
- **布局微调 v1.9，UX-26，**：属性面板卡片与抽屉宽度由 288px 收窄为 240px，面板内输入控件最小宽度与内边距同步收紧，展开动画目标宽度保持一致
- **视觉升级 v1.10，UX-27～UX-28，**：首页改造为「左侧导航，品牌/新建/打开/最近/模板/我的模板，+ 右侧搜索与内容区」工作台风格，支持搜索过滤、空态插画、模板卡片与我的模板；标题栏文档标签改为无边框 Chrome 粘着式，hover 微亮、选中纯白且底部与内容区无缝贴合，移除标题栏底部分隔线
- **细节打磨 v1.11，UX-29，**：文档标签 hover/选中底部两角外扩粘着脚、`+ 新建` 紧跟最右标签；首页导航预留导入/我的收藏/我的云文件/协作/回收站占位入口并修复切换崩溃；首页显示底部状态栏；顶部「开始/排列/页面」标签更小更紧凑
- **系统集成 v1.12，UX-30，**：Windows 新增系统托盘，托盘图标 + 圆角右键菜单：显示主窗口/隐藏到托盘/新建文档/首页/关闭按钮最小化到托盘/退出；单击/双击图标恢复窗口；关闭默认隐藏到托盘并首次气泡提示；托盘退出时逐个确认未保存文档
- **标签优化 v1.13，UX-31～UX-33，**：Chrome 式融合标签页——去掉标题栏左上角应用图标、首页标签占最左；非选中标签透明融入标题栏、hover 提亮；选中标签纯白且底部与内容区无缝融合并带底部两角外扩粘着脚；标签略降高度、更宽；首页/文档/新建/下拉/关闭全部 SVG 图标；「＋ 新建流程图 ▾」紧跟最右标签；首页为无留白直通布局，左右面板贴窗口边缘并延伸到底部，首页不显示状态栏
- **统一对话框 v1.15，UX-34，**：新增公共组件 `component/Dialog`，圆角卡片 + 投影 + 可拖动标题栏 + SVG 图标徽标 + 统一主次按钮/输入控件样式，提供 info/success/warning/error/confirm/askSave/inputText 静态方法与自定义内容布局；替换全部 QMessageBox/QInputDialog 及自定义页面尺寸、导出 PNG/PDF 等临时 QDialog
- **统一工具栏 & 状态栏 v1.16～v1.30，UX-35～UX-49，**：工具栏下拉按钮统一封装为 `DropdownButton`，旋转指示、语义固定标签，状态栏按参考重排页面列表/缩放/统计，新建标签/选中白底融合，应用图标重新设计为蓝紫渐变玻璃质感流程图标志
- **FGS 更名与窗口融合 v1.31～v1.37，UX-50～UX-56，**：产品统一更名为 **FGS，FlowGraph Studio，**；macOS 使用 Qt 6.9 `ExpandedClientAreaHint` 将红绿灯与文档标签融合为同一行并隐藏原生标题文字，标签高度收紧至 32px；AI 助手页面去容器化、历史栏折叠与输入区下沉动画
- **首页导航动效 v1.38～v1.43，UX-57～UX-62，**：首页导航选中时背景保持浅灰、文字不变，图标从线性轮廓交叉淡入对应填充态蓝色图标，新增 `*-fill.svg` 与 `ai-assistant-fill.svg`，叠加 220ms 弹起动画，AI 星芒额外 22° 轻旋转
- **细节修复 v1.44～v1.46，UX-63～UX-65，**：按钮圆角收紧、首页搜索框裁切修复、进入/退出全屏标签让位动画与原生通知监听避免重叠、macOS 标题栏空白区域拖动窗口修复；登录页改为紧凑双栏 760×450 卡片，窗口进入登录收拢至 820×560，左侧流程图动画，右侧账号密码/邮箱/扫码/微信QQ 四种演示方式
- **登录页白底 v1.47，UX-66，**：登录页整体改为纯白背景，左侧流程图动画改为白底 + 浅灰点阵 + 蓝色节点高亮/流光粒子
- **AI 真实生成流程图 v1.48，UX-67，/ 画布右侧 AI 抽屉 v1.49～v1.50，UX-68～UX-69，/ 首页对话列居中收窄 v1.51～v1.52，UX-70～UX-71，**：AI 助手接入 OpenAI 兼容接口，DeepSeek / 讯飞星火 / 通义千问 / OpenAI / Ollama，SSE 流式，支持设置弹窗配置 Base URL / API Key / 模型并通过本机 QSettings 保存；模型返回流程图 JSON 后客户端自动分层排版，聊天区显示节点/连线摘要卡片，点击「插入到画布」新建文档并插入可编辑节点与带条件标签连线，支持撤销/重做与页面自适应；顶部 AI 页签「AI 生成流程图」按钮在文档视图从画布右侧平滑弹出 AI 对话框抽屉，320px 宽、位于工具栏下方与属性面板同高，与属性面板一致可关闭/互斥；从抽屉插入直接落在当前页，已有内容时排列在下方；首页 AI 助手消息与输入框收窄为居中 760px 对话列，两侧留白最小 160px、输入框加高至 94px；本地验证可用环境变量 `FGS_AI_BASE_URL` / `FGS_AI_API_KEY` / `FGS_AI_MODEL` 配置
- **画布 AI 自由绘图 v1.53～v1.56，UX-72～UX-75，**：右侧 AI 抽屉升级为「当前画布 AI 助手」——发送消息时把当前画布序列化为上下文 JSON，页面/图形/连线，并切换画布系统提示词，模型可返回 `add_shape / update_shape / delete / add_connector / update_connector / clear` 画布操作计划，任意图形、位置尺寸、文字颜色、连线路径/线型/箭头/标签等，客户端解析后直接在当前画布执行并播放 420ms 绘制揭示动画，全部子操作通过 `CompositeCommand` 合并为一次撤销/重做；抽屉会话仅保存在内存中、不读写全局历史，切换文档时自动重置；对 `clear` 或命中已有图元的 `delete` 等破坏性操作执行前弹出「确认 AI 画布操作」二次确认，取消则不修改画布，继续执行后仍可撤销；空白画布 AI 绘制自动适配页面为至少 760×620 并居中，绘制动画期间不显示蓝色选框/端点手柄
- **画布循环动画 v1.57，UX-76，**：画布右上角悬浮工具条在属性/网格/适应窗口之后新增「流程图循环动画」开关图标，`anim.svg`；开启后当前画布进入循环动画，1.8s 周期：连接线沿起点→终点方向循环流动两个实心绿色粒子，按连接线序号错峰、两端渐入渐出、大小随线宽；仅影响画布绘制，不修改文档数据、不标脏、不进入撤销栈、不影响导出；切换文档时旧画布停止动画并按按钮状态同步新画布
- **GIF 动图导出 v1.58，UX-77，**：导出页签新增「导出 GIF」按钮，`anim.svg`，支持倍率 1x/2x/3x，将当前页面的循环动画导出为 GIF89a 无限循环动图，30 帧 × 60ms = 1.8s，绿色粒子沿连接线流动；内置中位切分 256 色调色板与 LZW 编码，不依赖外部库，成功/失败有统一状态栏与错误弹窗提示
- **Windows 视觉与配色精调 v1.59，UX-78，**：Windows 标题栏高度统一为 32px 并为文档标签栏添加底部对齐，修复「新建流程图」按钮与首页/文档标签高度不一致问题；`DocTabBar` 改为精确自绘图标与文字并移除 `min-width: 76px`，首页标签按实际内容紧凑对称排布，左右 10px、图标与文字间距 5px；Windows 最小化/最大化/关闭按钮改为无间距 `34×32` 紧凑排布并启用 Windows 11 柔和淡灰 DWM 边框，`#D0D4DC`；画布背景加深至 `#DCE0E6`，纸张边框 `#CBD0D8`、画板边框 `#D5D9E0`，右侧 AI 抽屉卡片与内部容器统一为与属性面板一致的 `#F5F5F5`；Windows 切换 `Fusion` 样式基底并启用 `PreferNoHinting` + `PreferAntialias`，工具栏补齐 `SmoothPixmapTransform` 与 `TextAntialiasing`、溢出时为左右翻页箭头预留 `22px` 边距不遮挡「撤销」按钮、Windows 字体下拉默认显示「微软雅黑」并对超宽标签右省略；新增 `--ai` 开发截图参数
- **画布与图形面板圆角收紧及画布中性灰调优 v1.60，UX-79，**：`CanvasBoard` 画布四个圆角由 `11px` 收小至 `4px`；`Card` 新增 `setCornerRadii()` 分角圆角能力，左侧图形面板右上与右下角圆角由 `10px` 收小至 `4px` 与画布齐平，左上、左下角保持 `10px`；画布背景由偏蓝暗灰 `#DCE0E6` 调整为更纯净明亮的中性灰 `#E5E5E5`，纸张边框 `#D8D8D8`、画板边框 `#DCDCDC`，与 `#FFFFFF / #F5F5F5 / #EEEEEE` 同色系自然衔接
- **无限画布与页面自由平移 v1.61，UX-80，**：画布取消固定页面边界限制，改由自由视口偏移 `m_viewOffset` 驱动，`view = world * zoom + m_viewOffset`，任意缩放比例下中间页面均可自由向任意方向无限移动，不再在小缩放下被锁死在屏幕中央；支持空格+左键拖动、鼠标中键拖动、鼠标右键拖动，移动 ≥4px 切换为抓手平移，原地单击仍弹右键菜单、滚轮/Shift+滚轮及触控板双指自由平移；滚动条随内容、视口与探索范围动态双向扩展，Ctrl+滚轮在任意缩放比例下均精准锚定光标缩放；Ctrl+9 / 适应窗口一键将页面重新居中；每页独立记忆缩放与自由偏移位置
- **首标签错位修复与图形面板可调宽度 v1.62，UX-81，**：修复 Windows 下从首页新建第一个文档标签后，因 `QTabBar` 异步扩宽及 QSS 外边距触发内部 `scrollOffset` 偏移导致新标签顶替首页位置、右侧空出一块区域的问题，改为 `syncTabsWidth()` 同步更新宽度并按是否溢出自动启停滚动按钮、移除标签外边距；左侧图形面板右侧新增 `6px` 拖动手柄，支持左右拖动实时调整面板宽度，`176px～480px`，受窗口宽度自动限幅，双击恢复默认 `300px`，`QSettings` 持久化记忆
- **图形面板真流式布局与画布滚动条配色统一 v1.63，UX-82，**：`ShapePalette` 移除固定网格 `QGridLayout`，改用原生流式布局，`hasHeightForWidth` / `heightForWidth` + `doLayout`，最小宽度仅单格 `40px`，面板拉窄或拉宽时图标实时顺滑折行/回流、下方分组标题动态联动且过滤结果无空洞；画布 `EditorCanvas` 及横向/纵向滚动条轨道与交汇角统一设为与画布完全一致的纯中性灰 `#E5E5E5`，滑块 `#BEBEBE`，悬停 `#9E9E9E`，消除画布底边与右边的浅色条带割裂感
- **图形面板折叠至图标列与工具栏配色统一 v1.64，UX-83，**：图形面板内容区宽度支持拖小至 `0`，向左侧拖动宽 `< 120px` 自动吸附折叠，仅保留左侧 `44px` 三个图标按钮列并隐藏中间分隔线，最大化画布空间；折叠状态下点击左侧「模板 / 图形 / 风格」任一图标按钮或双击/向右拖动分隔手柄即可自动重新展开至上次宽度；顶部工具栏 `RibbonPanel` 背景色调整为与图形面板一致的 `#F7F8FA`，同步调整翻页箭头底色
- **画布无缝贴合、标签栏降高与 AI 抽屉丝滑联动 v1.65，UX-84，**：画布背景与滚动条区统一调整为 `rgb(230,230,230)`，`#E6E6E6`；图形面板拖动调宽手柄改为悬浮覆盖在接缝上，图形面板右缘与画布左缘直角 0 间隙无缝贴合；顶部「开始」标签栏高度由 `42px` 收紧至 `31px`；属性面板与 AI 对话框改为单一动画同帧联动切换，右侧总宽 `240 ↔ 320` 连续平滑过渡无闪跳，贝塞尔缓动整卡滑入/滑出并消除动画冗余重算；AI 对话框顶部文本替换为渐变艺术字 `ai.svg` 图标
- **状态栏画布序号、标签栏融合、图形面板平滑收起与首页文件表格 v1.66，UX-85，**：底部状态栏画布页签与页面列表统一显示「画布1」「画布2」；顶部「开始」标签区域背景色统一为与工具栏外围一致的 `#EEEEEE` 消除水平分割感；消除图形面板向左拖动收起时的 `176px～120px` 死区与内容重排卡顿，支持连续平滑拖至 `44px` 并在松手后平滑吸附折叠或回弹；重绘彩色实心标签页图标，`tab-home.svg` / `tab-document.svg`；首页「最近打开」改版为四列无框文件表格，文件名 / 文件类型 / 拥有者 / 修改时间，与「7天内 / 1个月内 / 更早」时间分组
- **尚未实现**：真实登录鉴权与注册/找回密码、AI 服务后端代理与密钥托管、云文件/协作/回收站/导入/收藏后端、富文本混排、LaTeX 公式渲染、Visio/draw.io 外部格式互通

## 自测

```bash
# 以官方 Qt 预设为例 本机构建目录为 build/macos-clang-ninja/Release
./build/macos-clang-ninja/Release/FGS.app/Contents/MacOS/FGS --selftest   # 159 项交互自测
./build/macos-clang-vcpkg/Release/FGS.app/Contents/MacOS/FGS --demo --screenshot /tmp/fg.png
```
