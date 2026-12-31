# AI 助手组件，`src/ui/component/ai/`

内嵌在首页右侧的 AI 助手页面：左侧历史对话 + 右侧聊天区，Markdown 消息、真实 AI 流式回复、生成可编辑流程图并插入画布；文档视图右侧 AI 抽屉为「当前画布 AI 助手」，可直接绘制/修改当前画布。

| 文件 | 职责 |
|---|---|
| `src/service/ai/AiTypes.h` | `ai::Message` / `ai::Conversation` 数据结构，以及 `ai::ChatTurn` / `ai::AiConfig` |
| `src/service/ai/AiHistoryStore.h/.cpp` | 本地历史会话 JSON 存储，`AppDataLocation/ai/conversations.json` |
| `src/ui/component/ai/AiMarkdown.h/.cpp` | 轻量 Markdown → HTML，标题/粗体/斜体/行内代码/代码块/列表/引用/分隔线/链接 |
| `src/service/ai/AiService.h/.cpp` | `IAiService` 抽象接口、`MockAiService`、`OpenAiCompatibleService`，真实 OpenAI 兼容接口，SSE 流式；支持画布模式系统提示词与画布上下文，与配置读写 |
| `src/ui/view/AiAssistantPage.h/.cpp` | 纯 UI 页面：历史列表、消息气泡、输入区、流式状态、AI 服务设置、流程图插入卡片；抽屉模式会话仅存内存、显示画布操作示例 |
| `src/app/controllers/AiController.h/.cpp` | AI 业务控制器：配置、历史存储、会话管理、发送请求、流式状态与响应解析 |
| `src/core/Flowchart.h/.cpp` | 流程图 JSON 解析、自动分层排版、回复去代码块，供 AI 面板与画布共用 |
| `src/core/AiActions.h/.cpp` | 画布指令协议，add_shape/update_shape/delete/add_connector/update_connector/clear，解析、去代码块、名称归一化与破坏性操作评估，供 AI 面板、主窗口与画布共用 |

## 当前能力

- **AI 服务**：默认通过 OpenAI 兼容 `/chat/completions` 接口直连，支持 SSE 流式输出、非流式 JSON 回退、错误提示与 120s 超时；内置预设 DeepSeek / 讯飞星火 / 通义千问 / OpenAI / Ollama 本地，也可自定义接口地址、API Key 与模型。
- **配置**：右上角设置按钮打开「AI 服务设置」，配置通过 `AppSettings` 保存在本机，`ai/baseUrl`、`ai/apiKey`、`ai/model`；读取时支持环境变量 `FGS_AI_BASE_URL` / `FGS_AI_API_KEY` / `FGS_AI_MODEL` 覆盖。API Key 当前仅保存在本机，后续接入后端后由服务端保管。
- **流程图生成**：系统提示词要求模型在用户要求生成/绘制流程图时返回约定 JSON；客户端解析后自动分层排版，支持 TB/LR、决策分支与回退环路，映射为开始/结束圆角矩形、处理矩形、判断菱形、输入输出平行四边形、文档、数据库圆柱等图元，连线带条件标签与正交路由。
- **插入画布**：首页模式下聊天回复中的有效流程图会显示摘要卡片与「插入到画布」按钮；点击新建文档标签、按内容自适应页面尺寸并插入，支持撤销/重做，图元与连线保持可编辑。
- **画布 AI 自由绘图，抽屉模式，**：打开抽屉后，发送消息时把当前画布序列化为 JSON 上下文，页面、图形、连线，并切换画布提示词；模型返回 `actions` 计划，任意图形样式/位置/文字/颜色/连线路由与线型箭头/增删/清空，时由 `MainWindow::applyAiDrawingToCurrentCanvas()` 直接在当前画布执行并播放绘制动画，所有操作合并为一次撤销/重做；非计划回复若含流程图 JSON 则回退按流程图插入当前页。对 `clear` 或命中已有图元的 `delete` 等破坏性操作，执行前弹出 `Dialog::confirm` 二次确认，取消不改动画布。
- **入口**：首页左侧「AI 助手」导航；顶部「AI」页签「AI 生成流程图」按钮在文档视图从画布右侧平滑弹出 AI 抽屉，320px 宽、位于工具栏下方与属性面板同高，`AiAssistantPage(controller, parent, true)` 抽屉模式，带关闭按钮，与属性面板互斥。抽屉不显示历史侧栏、不读写磁盘历史，会话仅保存在内存中并在切换文档时重置；首页与抽屉共享最新 AI 配置，`reloadHistory()`。
- 支持：新建对话、历史对话切换 / 重命名 / 删除 / 清空、历史栏折叠/展开动画、Markdown 渲染、灰色消息气泡、流式输出、停止、复制 AI 回复、Enter 发送 / Shift+Enter 换行。

## 历史数据

- 首页模式会话保存在 `QStandardPaths::AppDataLocation + "/ai/conversations.json"`，流程图 JSON 随助手消息正文一并保存，重新打开历史对话时仍可看到「插入到画布」卡片；
- 画布 AI 抽屉会话仅保存在内存中，不落盘。
