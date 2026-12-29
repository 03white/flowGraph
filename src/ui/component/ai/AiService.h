#pragma once

#include "ui/component/ai/AiTypes.h"

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QVector>

class QNetworkAccessManager;
class QNetworkReply;
class QTimer;

// AI 服务抽象：Mock 与真实 OpenAI 兼容服务都实现该接口。
class IAiService : public QObject
{
    Q_OBJECT

public:
    explicit IAiService(QObject *parent = nullptr) : QObject(parent) {}
    ~IAiService() override = default;

    virtual void sendMessage(const QString &prompt,
                             const QVector<ai::ChatTurn> &history = QVector<ai::ChatTurn>()) = 0;
    virtual void cancel() = 0;
    virtual bool isStreaming() const = 0;

signals:
    void started();
    void chunk(const QString &delta);
    void finished(const QString &fullText);
    void failed(const QString &error);
};

// 本地 Mock 实现：用于无网络/无密钥环境下的界面演示与回归。
class MockAiService : public IAiService
{
    Q_OBJECT

public:
    explicit MockAiService(QObject *parent = nullptr);

    void sendMessage(const QString &prompt,
                     const QVector<ai::ChatTurn> &history = QVector<ai::ChatTurn>()) override;
    void cancel() override;
    bool isStreaming() const override { return m_streaming; }

private:
    QString buildReply(const QString &prompt) const;
    void emitNextChunk();

    QTimer *m_timer = nullptr;
    QString m_pending;
    QString m_sent;
    int m_position = 0;
    bool m_streaming = false;
};

// 真实 AI 服务：OpenAI 兼容的 /chat/completions 接口（支持 SSE 流式输出）。
// 适用于 DeepSeek、讯飞星火、通义千问、OpenAI、Ollama 等兼容端点。
class OpenAiCompatibleService : public IAiService
{
    Q_OBJECT

public:
    explicit OpenAiCompatibleService(QObject *parent = nullptr);

    void setConfig(const ai::AiConfig &config);
    ai::AiConfig config() const { return m_config; }
    bool isConfigured() const;

    void sendMessage(const QString &prompt,
                     const QVector<ai::ChatTurn> &history = QVector<ai::ChatTurn>()) override;
    void cancel() override;
    bool isStreaming() const override { return m_streaming; }

    static QString buildChatCompletionsUrl(const QString &baseUrl);
    static QString systemPrompt();
    static QString canvasSystemPrompt(const QString &contextJson);

    // 画布模式：系统提示词改为自由画布编辑指令，并把当前画布内容作为上下文带入
    void setCanvasMode(bool enabled);
    void setCanvasContext(const QString &contextJson);
    bool canvasMode() const { return m_canvasMode; }

private:
    void onReplyReadyRead(QNetworkReply *reply);
    void onReplyFinished(QNetworkReply *reply);
    bool processSseBuffer(bool finalChunk);
    bool parseWholeResponse(const QByteArray &body, QString *error);
    void finishWithError(const QString &error);
    void resetReply();

    QNetworkAccessManager *m_manager = nullptr;
    QNetworkReply *m_reply = nullptr;
    QTimer *m_timeout = nullptr;
    ai::AiConfig m_config;
    QByteArray m_buffer;
    QByteArray m_rawBody;
    QString m_fullText;
    QString m_timeoutReason;
    bool m_streaming = false;
    bool m_cancelled = false;
    bool m_sawSse = false;
    bool m_canvasMode = false;
    QString m_canvasContext;
};

namespace ai {

// 读取/保存 AI 配置（QSettings 键 ai/baseUrl、ai/apiKey、ai/model；环境变量 FGS_AI_* 可覆盖读取值）。
AiConfig loadConfig();
void saveConfig(const AiConfig &config);
QString configError(const AiConfig &config);
bool isConfigUsable(const AiConfig &config);

} // namespace ai
