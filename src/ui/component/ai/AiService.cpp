#include "ui/component/ai/AiService.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QSettings>
#include <QTimer>
#include <QUrl>

MockAiService::MockAiService(QObject *parent)
    : IAiService(parent)
{
    m_timer = new QTimer(this);
    m_timer->setInterval(28);
    connect(m_timer, &QTimer::timeout, this, &MockAiService::emitNextChunk);
}

void MockAiService::sendMessage(const QString &prompt, const QVector<ai::ChatTurn> &history)
{
    Q_UNUSED(history)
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

namespace {

const char *kDefaultBaseUrl = "https://api.deepseek.com/v1";
const char *kDefaultModel = "deepseek-chat";

QString localEndpointError(const ai::AiConfig &config)
{
    const QString base = config.baseUrl.trimmed();
    if (base.isEmpty())
        return QStringLiteral("请填写 API 接口地址（Base URL）");
    const QUrl url(base);
    if (!url.isValid() || url.scheme().isEmpty()
        || (url.scheme() != QLatin1String("http") && url.scheme() != QLatin1String("https"))) {
        return QStringLiteral("接口地址需以 http:// 或 https:// 开头");
    }
    if (config.model.trimmed().isEmpty())
        return QStringLiteral("请填写模型名称");
    const QString host = url.host().toLower();
    const bool local = host == QLatin1String("localhost") || host == QLatin1String("127.0.0.1")
                       || host == QLatin1String("::1");
    if (config.apiKey.trimmed().isEmpty() && !local)
        return QStringLiteral("请填写 API Key（本地 Ollama 服务可留空）");
    return QString();
}

} // namespace

namespace ai {

AiConfig loadConfig()
{
    QSettings settings;
    AiConfig config;
    config.baseUrl = settings.value(QStringLiteral("ai/baseUrl"),
                                    QString::fromLatin1(kDefaultBaseUrl)).toString().trimmed();
    config.model = settings.value(QStringLiteral("ai/model"),
                                  QString::fromLatin1(kDefaultModel)).toString().trimmed();
    config.apiKey = settings.value(QStringLiteral("ai/apiKey")).toString().trimmed();

    const QString envBase = QString::fromUtf8(qgetenv("FGS_AI_BASE_URL")).trimmed();
    const QString envKey = QString::fromUtf8(qgetenv("FGS_AI_API_KEY")).trimmed();
    const QString envModel = QString::fromUtf8(qgetenv("FGS_AI_MODEL")).trimmed();
    if (!envBase.isEmpty())
        config.baseUrl = envBase;
    if (!envKey.isEmpty())
        config.apiKey = envKey;
    if (!envModel.isEmpty())
        config.model = envModel;
    return config;
}

void saveConfig(const AiConfig &config)
{
    QSettings settings;
    settings.setValue(QStringLiteral("ai/baseUrl"), config.baseUrl.trimmed());
    settings.setValue(QStringLiteral("ai/apiKey"), config.apiKey.trimmed());
    settings.setValue(QStringLiteral("ai/model"), config.model.trimmed());
}

QString configError(const AiConfig &config)
{
    return localEndpointError(config);
}

bool isConfigUsable(const AiConfig &config)
{
    return localEndpointError(config).isEmpty();
}

} // namespace ai

OpenAiCompatibleService::OpenAiCompatibleService(QObject *parent)
    : IAiService(parent)
{
    m_manager = new QNetworkAccessManager(this);
    m_timeout = new QTimer(this);
    m_timeout->setSingleShot(true);
    connect(m_timeout, &QTimer::timeout, this, [this] {
        if (!m_streaming || !m_reply)
            return;
        m_timeoutReason = QStringLiteral("请求超时（120 秒），请检查网络或接口地址");
        m_reply->abort();
    });
}

void OpenAiCompatibleService::setConfig(const ai::AiConfig &config)
{
    m_config = config;
}

bool OpenAiCompatibleService::isConfigured() const
{
    return ai::isConfigUsable(m_config);
}

QString OpenAiCompatibleService::buildChatCompletionsUrl(const QString &baseUrl)
{
    QString base = baseUrl.trimmed();
    while (base.endsWith(QLatin1Char('/')))
        base.chop(1);
    if (base.endsWith(QLatin1String("/chat/completions")))
        return base;
    if (base.endsWith(QLatin1String("/v1")))
        return base + QStringLiteral("/chat/completions");
    return base + QStringLiteral("/chat/completions");
}

QString OpenAiCompatibleService::systemPrompt()
{
    return QStringLiteral(
        "你是 FGS（FlowGraph Studio）内置的 AI 流程图助手。请始终用简洁中文回答。\n"
        "当用户要求生成、绘制、设计、画一个流程图/流程/审批流/业务流时，必须先用 1-2 句说明思路，"
        "然后输出且只输出一个 ```json 代码块，格式严格如下：\n"
        "{\n"
        "  \"title\": \"流程标题\",\n"
        "  \"direction\": \"TB\",\n"
        "  \"nodes\": [\n"
        "    {\"id\": \"start\", \"label\": \"开始\", \"type\": \"start\"},\n"
        "    {\"id\": \"submit\", \"label\": \"提交申请\", \"type\": \"process\"},\n"
        "    {\"id\": \"check\", \"label\": \"审批是否通过？\", \"type\": \"decision\"},\n"
        "    {\"id\": \"end\", \"label\": \"结束\", \"type\": \"end\"}\n"
        "  ],\n"
        "  \"edges\": [\n"
        "    {\"from\": \"start\", \"to\": \"submit\"},\n"
        "    {\"from\": \"submit\", \"to\": \"check\"},\n"
        "    {\"from\": \"check\", \"to\": \"end\", \"label\": \"通过\"},\n"
        "    {\"from\": \"check\", \"to\": \"submit\", \"label\": \"驳回\"}\n"
        "  ]\n"
        "}\n"
        "规则：\n"
        "1. nodes 为 3-30 个节点；id 用唯一英文短标识；label 简洁中文（建议 10 字以内）；"
        "type 只能取 start、end、process、decision、io、document、database、ellipse 之一。\n"
        "2. direction 可选 TB（从上到下）或 LR（从左到右）。\n"
        "3. decision 判断节点至少有两条出边，请在 edges 的 label 中写明分支条件（如 通过/驳回）。\n"
        "4. 不要输出 x/y 坐标，由 FGS 客户端自动排版；不要使用 Mermaid 等其它格式。\n"
        "5. 只有当用户要求生成/绘制流程图时才输出 JSON 代码块；若用户只是询问建议、优化或解释，正常回答即可。");
}

QString OpenAiCompatibleService::canvasSystemPrompt(const QString &contextJson)
{
    QString prompt = QStringLiteral(
        "你是 FGS（FlowGraph Studio）的画布 AI 助手，只对当前打开的文档画布进行操作。"
        "你可以像画图工具一样自由绘制任意图形（圆/椭圆、矩形、圆角矩形、菱形、三角形、五边形、六边形、星形、平行四边形、文档、圆柱、箭头、直线、文本等），"
        "自由修改图形位置/尺寸/文字/颜色/边框/字号，增删图形，增删连接线并修改连接线的路径形态、线型、线宽、箭头、颜色、标签，也可以清空画布。\n"
        "当用户要求绘制或修改画布时，先用 1-2 句简短说明，然后输出且只输出一个 ```json 代码块，格式严格如下：\n"
        "{\n"
        "  \"title\": \"本次操作标题\",\n"
        "  \"actions\": [\n"
        "    {\"op\": \"add_shape\", \"id\": \"c1\", \"shape\": \"ellipse\", \"label\": \"圆\", \"x\": 400, \"y\": 250, \"width\": 160, \"height\": 160, \"fill\": \"#FFFFFF\", \"stroke\": \"#3668D8\", \"lineWidth\": 2, \"textColor\": \"#1F2329\", \"fontSize\": 14},\n"
        "    {\"op\": \"add_shape\", \"id\": \"r1\", \"shape\": \"roundrect\", \"label\": \"处理步骤\"},\n"
        "    {\"op\": \"add_connector\", \"id\": \"e1\", \"from\": \"c1\", \"to\": \"r1\", \"label\": \"下一步\", \"route\": \"curve\", \"lineStyle\": \"dashed\", \"lineWidth\": 2, \"startArrow\": \"none\", \"endArrow\": \"solid\", \"stroke\": \"#4E5969\"},\n"
        "    {\"op\": \"update_shape\", \"id\": \"已有图形ID\", \"label\": \"新文字\", \"fill\": \"#FFF2CC\", \"stroke\": \"#F0A020\", \"lineWidth\": 2, \"x\": 100, \"y\": 200, \"width\": 180, \"height\": 80, \"fontSize\": 16},\n"
        "    {\"op\": \"update_connector\", \"id\": \"已有连线ID\", \"route\": \"curve\", \"lineStyle\": \"dashed\", \"lineWidth\": 2, \"startArrow\": \"solid\", \"endArrow\": \"solid\", \"label\": \"条件\", \"stroke\": \"#E8503A\"},\n"
        "    {\"op\": \"delete\", \"id\": \"已有图形或连线ID\"},\n"
        "    {\"op\": \"clear\"}\n"
        "  ]\n"
        "}\n"
        "规则：\n"
        "1. op 只能取 add_shape、update_shape、add_connector、update_connector、delete、clear。\n"
        "2. shape 可取 rect、roundrect、ellipse（圆/椭圆）、diamond、triangle、pentagon、hexagon、star、parallelogram、document、cylinder、arrow、line、text；"
        "用户说“画一个圆”用 ellipse 且 width=height。\n"
        "3. x/y 为左上角坐标，width/height 为宽高，可省略；省略时客户端会自动摆放。画多个新图形时通常可省略坐标。\n"
        "4. route 可取 straight、orthogonal、curve；lineStyle 可取 solid、dashed、dotted、dashdot；arrow 可取 none、solid、hollow、dot；颜色用 #RRGGBB。\n"
        "5. 引用已有图形/连接线时必须使用下方画布上下文 JSON 中对应的 id；本次新增的图形 id 可自定义并在 add_connector 中引用。\n"
        "6. 用户如果只是询问建议、解释或闲聊，不需要输出 JSON，直接简洁回答即可；不要生成 Mermaid 等其它格式。\n"
        "当前画布内容（JSON）：\n");
    prompt += contextJson.trimmed().isEmpty() ? QStringLiteral("（当前画布为空）") : contextJson.trimmed();
    return prompt;
}

void OpenAiCompatibleService::setCanvasMode(bool enabled)
{
    m_canvasMode = enabled;
}

void OpenAiCompatibleService::setCanvasContext(const QString &contextJson)
{
    m_canvasContext = contextJson;
}

void OpenAiCompatibleService::sendMessage(const QString &prompt, const QVector<ai::ChatTurn> &history)
{
    if (m_streaming)
        cancel();

    m_buffer.clear();
    m_rawBody.clear();
    m_fullText.clear();
    m_timeoutReason.clear();
    m_cancelled = false;
    m_sawSse = false;

    const QString configError = localEndpointError(m_config);
    if (!configError.isEmpty()) {
        emit failed(configError);
        return;
    }

    m_streaming = true;
    emit started();

    QJsonObject body;
    body.insert(QStringLiteral("model"), m_config.model.trimmed());
    body.insert(QStringLiteral("stream"), true);
    body.insert(QStringLiteral("temperature"), 0.3);

    QJsonArray messages;
    QJsonObject systemMessage;
    systemMessage.insert(QStringLiteral("role"), QStringLiteral("system"));
    systemMessage.insert(QStringLiteral("content"),
                         m_canvasMode ? canvasSystemPrompt(m_canvasContext) : systemPrompt());
    messages.append(systemMessage);
    const int historyStart = qMax(0, history.size() - 12);
    for (int i = historyStart; i < history.size(); ++i) {
        const ai::ChatTurn &turn = history.at(i);
        if (turn.content.trimmed().isEmpty())
            continue;
        QJsonObject item;
        item.insert(QStringLiteral("role"),
                    turn.role == QLatin1String("assistant") ? QStringLiteral("assistant")
                                                           : QStringLiteral("user"));
        item.insert(QStringLiteral("content"), turn.content);
        messages.append(item);
    }
    QJsonObject userMessage;
    userMessage.insert(QStringLiteral("role"), QStringLiteral("user"));
    userMessage.insert(QStringLiteral("content"), prompt);
    messages.append(userMessage);
    body.insert(QStringLiteral("messages"), messages);

    const QUrl url(buildChatCompletionsUrl(m_config.baseUrl));
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader,
                      QStringLiteral("application/json; charset=utf-8"));
    request.setRawHeader("Accept", "text/event-stream");
    request.setRawHeader("User-Agent", "FGS/1.5.0");
    if (!m_config.apiKey.trimmed().isEmpty()) {
        request.setRawHeader(
            "Authorization",
            QByteArray("Bearer ") + m_config.apiKey.trimmed().toUtf8());
    }

    m_reply = m_manager->post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(m_reply, &QNetworkReply::readyRead, this,
            [this, reply = m_reply] { onReplyReadyRead(reply); });
    connect(m_reply, &QNetworkReply::finished, this,
            [this, reply = m_reply] { onReplyFinished(reply); });
    m_timeout->start(120000);
}

void OpenAiCompatibleService::cancel()
{
    if (!m_streaming)
        return;
    m_cancelled = true;
    m_timeout->stop();
    if (m_reply) {
        m_reply->abort();
    } else {
        m_streaming = false;
        emit finished(m_fullText);
    }
}

void OpenAiCompatibleService::resetReply()
{
    m_timeout->stop();
    if (m_reply) {
        m_reply->disconnect(this);
        m_reply->deleteLater();
        m_reply = nullptr;
    }
}

bool OpenAiCompatibleService::parseWholeResponse(const QByteArray &body, QString *error)
{
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error)
            *error = QStringLiteral("接口返回的不是有效 JSON：%1").arg(parseError.errorString());
        return false;
    }
    const QJsonObject root = doc.object();
    const QJsonObject errorObject = root.value(QStringLiteral("error")).toObject();
    if (!errorObject.isEmpty()) {
        if (error)
            *error = errorObject.value(QStringLiteral("message")).toString(
                QStringLiteral("接口返回错误"));
        return false;
    }
    const QJsonArray choices = root.value(QStringLiteral("choices")).toArray();
    if (choices.isEmpty()) {
        if (error)
            *error = QStringLiteral("接口响应缺少 choices");
        return false;
    }
    const QJsonObject choice = choices.first().toObject();
    const QJsonObject message = choice.value(QStringLiteral("message")).toObject();
    QString content = message.value(QStringLiteral("content")).toString();
    if (content.isEmpty())
        content = choice.value(QStringLiteral("text")).toString();
    if (content.isEmpty()) {
        if (error)
            *error = QStringLiteral("AI 返回内容为空");
        return false;
    }
    if (m_fullText.isEmpty()) {
        m_fullText = content;
        emit chunk(content);
    }
    return true;
}

bool OpenAiCompatibleService::processSseBuffer(bool finalChunk)
{
    while (true) {
        const int newline = m_buffer.indexOf('\n');
        if (newline < 0)
            break;
        QByteArray line = m_buffer.left(newline);
        m_buffer.remove(0, newline + 1);
        if (line.endsWith('\r'))
            line.chop(1);
        if (!line.startsWith("data:"))
            continue;
        const QByteArray data = line.mid(5).trimmed();
        if (data.isEmpty() || data == "[DONE]")
            continue;
        m_sawSse = true;
        QJsonParseError parseError;
        const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
        if (parseError.error != QJsonParseError::NoError || !doc.isObject())
            continue;
        const QJsonObject root = doc.object();
        const QJsonObject errorObject = root.value(QStringLiteral("error")).toObject();
        if (!errorObject.isEmpty()) {
            m_timeoutReason = errorObject.value(QStringLiteral("message")).toString(
                QStringLiteral("AI 服务返回错误"));
            return false;
        }
        const QJsonArray choices = root.value(QStringLiteral("choices")).toArray();
        if (choices.isEmpty())
            continue;
        const QJsonObject choice = choices.first().toObject();
        const QJsonObject delta = choice.value(QStringLiteral("delta")).toObject();
        QString text = delta.value(QStringLiteral("content")).toString();
        if (text.isEmpty())
            text = choice.value(QStringLiteral("message")).toObject()
                       .value(QStringLiteral("content")).toString();
        if (!text.isEmpty()) {
            m_fullText += text;
            emit chunk(text);
        }
    }
    if (finalChunk && !m_buffer.trimmed().isEmpty()) {
        const QByteArray remainder = m_buffer.trimmed();
        m_buffer.clear();
        if (remainder.startsWith("data:")) {
            // 补一次无换行的尾行
            m_buffer = remainder + '\n';
            return processSseBuffer(false);
        }
    }
    return true;
}

void OpenAiCompatibleService::onReplyReadyRead(QNetworkReply *reply)
{
    if (!m_reply || reply != m_reply || !m_streaming)
        return;
    const QByteArray data = reply->readAll();
    m_rawBody += data;
    m_buffer += data;
    processSseBuffer(false);
}

void OpenAiCompatibleService::onReplyFinished(QNetworkReply *reply)
{
    if (!m_reply || reply != m_reply)
        return;
    const QByteArray tail = reply->readAll();
    if (!tail.isEmpty()) {
        m_rawBody += tail;
        m_buffer += tail;
    }
    processSseBuffer(true);

    const bool cancelled = m_cancelled;
    const QString timeoutReason = m_timeoutReason;
    const QNetworkReply::NetworkError networkError = reply->error();
    const int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QString errorString = reply->errorString();

    if (cancelled) {
        resetReply();
        m_streaming = false;
        emit finished(m_fullText);
        return;
    }

    if (!timeoutReason.isEmpty()) {
        finishWithError(timeoutReason);
        return;
    }

    if (networkError != QNetworkReply::NoError || statusCode >= 400) {
        QString errorMessage;
        const QJsonDocument doc = QJsonDocument::fromJson(m_rawBody);
        if (doc.isObject()) {
            const QJsonObject root = doc.object();
            const QJsonObject errObj = root.value(QStringLiteral("error")).toObject();
            errorMessage = errObj.value(QStringLiteral("message")).toString();
            if (errorMessage.isEmpty())
                errorMessage = root.value(QStringLiteral("message")).toString();
        }
        if (errorMessage.isEmpty()) {
            const QString raw = QString::fromUtf8(m_rawBody).trimmed();
            if (!raw.isEmpty() && !raw.startsWith(QLatin1Char('<')))
                errorMessage = raw.left(240);
        }
        if (errorMessage.isEmpty())
            errorMessage = errorString;
        const QString prefix = statusCode > 0
            ? QStringLiteral("请求失败（HTTP %1）：").arg(statusCode)
            : QStringLiteral("网络请求失败：");
        finishWithError(prefix + errorMessage);
        return;
    }

    if (!m_sawSse && m_fullText.isEmpty()) {
        QString parseError;
        if (!parseWholeResponse(m_rawBody, &parseError)) {
            finishWithError(parseError);
            return;
        }
    }

    if (m_fullText.isEmpty()) {
        finishWithError(QStringLiteral("AI 返回内容为空"));
        return;
    }

    resetReply();
    m_streaming = false;
    emit finished(m_fullText);
}

void OpenAiCompatibleService::finishWithError(const QString &error)
{
    resetReply();
    m_streaming = false;
    emit failed(error);
}
