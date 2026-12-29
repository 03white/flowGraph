#include "ui/component/ai/AiService.h"

#include <QRandomGenerator>
#include <QTimer>

MockAiService::MockAiService(QObject *parent)
    : IAiService(parent)
{
    m_timer = new QTimer(this);
    m_timer->setInterval(28);
    connect(m_timer, &QTimer::timeout, this, &MockAiService::emitNextChunk);
}

void MockAiService::sendMessage(const QString &prompt)
{
    if (m_streaming)
        cancel();
    m_pending = buildReply(prompt);
    m_sent.clear();
    m_position = 0;
    m_streaming = true;
    emit started();
    m_timer->start();
}

void MockAiService::cancel()
{
    if (!m_streaming)
        return;
    m_timer->stop();
    m_streaming = false;
    emit finished(m_sent);
}

void MockAiService::emitNextChunk()
{
    if (!m_streaming || m_position >= m_pending.size()) {
        m_timer->stop();
        m_streaming = false;
        emit finished(m_sent);
        return;
    }
    const int remaining = m_pending.size() - m_position;
    const int step = qBound(1, 2 + int(QRandomGenerator::global()->bounded(5)), remaining);
    const QString delta = m_pending.mid(m_position, step);
    m_position += step;
    m_sent += delta;
    emit chunk(delta);
}

static QString trimPrompt(const QString &prompt)
{
    QString text = prompt.simplified();
    if (text.size() > 24)
        text = text.left(24) + QStringLiteral("…");
    return text;
}

QString MockAiService::buildReply(const QString &prompt) const
{
    if (prompt.contains(QStringLiteral("审批"))) {
        return QStringLiteral(
            "好的，下面是一份**审批流程**的设计建议：\n\n"
            "### 流程思路\n\n"
            "1. **发起申请**：填写申请单并提交\n"
            "2. **主管审批**：判断金额/事由是否在权限范围内\n"
            "3. **部门复核**（可选）：较大金额进入二级审批\n"
            "4. **备案归档**：审批通过后自动生成记录\n\n"
            "### 关键分支\n\n"
            "- 审批通过 → 进入备案归档\n"
            "- 审批驳回 → 退回申请人修改后重新提交\n"
            "- 超过 3 天未处理 → 提醒审批人\n\n"
            "> 提示：当前为本地 Mock 回复。接入真实模型后，可以直接生成可编辑的流程图节点并插入画布。\n\n"
            "```\n申请 → 审批 → (通过?) → 归档\n              ↘ (驳回) → 修改\n```");
    }
    if (prompt.contains(QStringLiteral("登录")) || prompt.contains(QStringLiteral("注册"))) {
        return QStringLiteral(
            "这是一个 **用户登录流程** 的梳理：\n\n"
            "### 主流程\n\n"
            "1. 用户输入账号与密码\n"
            "2. 校验表单是否为空\n"
            "3. 调用登录接口验证身份\n"
            "4. 登录成功 → 保存会话，进入首页\n\n"
            "### 异常分支\n\n"
            "- 账号或密码错误 → 提示错误，允许重试\n"
            "- 连续失败 5 次 → 触发限流/验证码\n"
            "- 网络异常 → 提示稍后重试并保留输入\n\n"
            "```text\n输入账号密码 -> 校验 -> 成功? -> 进入首页\n                      ↘ 失败 -> 提示重试\n```\n\n"
            "> 小建议：可以在流程图里为异常分支单独加一种颜色，便于评审时快速关注风险路径。");
    }
    if (prompt.contains(QStringLiteral("Markdown")) || prompt.contains(QStringLiteral("测试"))) {
        return QStringLiteral(
            "### Markdown 渲染测试\n\n"
            "支持 **粗体**、*斜体*、`行内代码` 与 [链接](https://example.com)。\n\n"
            "- 第一项\n- 第二项\n\n"
            "1. 有序步骤一\n2. 有序步骤二\n\n"
            "> 这是一段引用提示。\n\n"
            "```cpp\nint main() {\n    return 0;\n}\n```");
    }
    if (prompt.contains(QStringLiteral("优化")) || prompt.contains(QStringLiteral("布局"))) {
        return QStringLiteral(
            "可以按下面几个步骤来**优化流程图布局**：\n\n"
            "### 布局建议\n\n"
            "- 统一主流程方向（建议从上到下）\n"
            "- 判断节点只保留两条主分支，异常路径靠右\n"
            "- 同类节点对齐到同一列，保持间距一致\n"
            "- 连接线尽量使用正交折线，避免交叉\n\n"
            "> 在 FGS 中可以在「排列」页签对选中图形执行对齐、等间距分布与等宽/等高。");
    }
    return QStringLiteral(
        "收到：**%1**\n\n"
        "我先给你一个通用拆解思路：\n\n"
        "### 1. 明确目标\n\n"
        "用一句话写清楚流程的起点、终点和成功标准。\n\n"
        "### 2. 拆分步骤\n\n"
        "- 找出核心动作与决策点\n"
        "- 标记异常/回退分支\n"
        "- 标出负责角色或系统\n\n"
        "### 3. 画成流程图\n\n"
        "用 **开始/结束** 节点包裹主流程，判断节点用菱形，处理步骤用矩形，并保持从上到下的单一主方向。\n\n"
        "> 当前为本地 Mock 演示回复；后续接入真实 AI 服务后即可生成可编辑的流程图。")
        .arg(trimPrompt(prompt));
}
