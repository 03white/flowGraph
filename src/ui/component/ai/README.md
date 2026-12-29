# AI 助手组件（`src/ui/component/ai/`）

内嵌在首页右侧的 AI 助手页面：左侧历史对话 + 右侧聊天区（Markdown 消息、流式 Mock 回复）。

| 文件 | 职责 |
|---|---|
| `AiTypes.h` | `ai::Message` / `ai::Conversation` 数据结构 |
| `AiHistoryStore.h/.cpp` | 本地历史会话 JSON 存储（`AppDataLocation/ai/conversations.json`） |
| `AiMarkdown.h/.cpp` | 轻量 Markdown → HTML（标题/粗体/斜体/行内代码/代码块/列表/引用/分隔线/链接） |
| `AiService.h/.cpp` | `IAiService` 抽象接口 + `MockAiService` 本地流式模拟实现 |
| `AiAssistantPanel.h/.cpp` | 内嵌页面主体：历史列表、消息气泡、输入区、流式状态管理 |

## 当前范围（第一版）

- 仅 UI + 本地历史 + Mock 流式回复，不接真实网络/大模型服务；
- 入口：首页左侧「AI 助手」导航（内嵌页面）；顶部「AI」页签暂未接入；
- 支持：新建对话、历史对话切换 / 重命名 / 删除 / 清空、标题栏左侧图标动画折叠/展开历史栏（184px ↔ 0px，聊天区同步挤压占满）、Markdown 渲染、灰色消息气泡、流式输出、停止、复制 AI 回复、Enter 发送 / Shift+Enter 换行、底部 附件/语音/发送 图标按钮；
- 历史数据保存在 `QStandardPaths::AppDataLocation + "/ai/conversations.json"`；
- 后续接入真实 AI 服务时实现 `IAiService` 并替换 `AiAssistantPanel` 中注入的 `m_service` 即可。
