#pragma once

#include <QObject>
#include <QString>

class QTimer;

// AI 服务抽象：后续接真实网络服务时只需实现该接口并替换注入的实例。
class IAiService : public QObject
{
    Q_OBJECT

public:
    explicit IAiService(QObject *parent = nullptr) : QObject(parent) {}
    ~IAiService() override = default;

    virtual void sendMessage(const QString &prompt) = 0;
    virtual void cancel() = 0;
    virtual bool isStreaming() const = 0;

signals:
    void started();
    void chunk(const QString &delta);
    void finished(const QString &fullText);
    void failed(const QString &error);
};

// 本地 Mock 实现：基于关键词返回结构化 Markdown 内容，并模拟逐字流式输出。
class MockAiService : public IAiService
{
    Q_OBJECT

public:
    explicit MockAiService(QObject *parent = nullptr);

    void sendMessage(const QString &prompt) override;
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
