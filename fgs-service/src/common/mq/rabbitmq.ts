import { randomUUID } from "node:crypto";
import amqp from "amqplib";
import { loadConfig, type MqConfig } from "../config/env.js";
import { AppException } from "../exception/business-exception.js";
import { SystemErrorCode } from "../code/error-code.js";
import { logger } from "../logger/logger.js";

const mqLogger = logger.child("rabbitmq");

type MqConnection = Awaited<ReturnType<typeof amqp.connect>>;
type MqChannel = Awaited<ReturnType<MqConnection["createChannel"]>>;

let connection: MqConnection | null = null;
let channel: MqChannel | null = null;
let cachedUrl = "";

export interface PublishOptions {
  messageId?: string;
  headers?: Record<string, unknown>;
  expiration?: string;
}

export interface ConsumeMeta {
  messageId?: string;
  routingKey: string;
  headers: Record<string, unknown>;
  redelivered: boolean;
}

export type MqMessageHandler<T> = (
  payload: T,
  meta: ConsumeMeta,
) => Promise<void> | void;

async function ensureChannel(config: MqConfig): Promise<MqChannel> {
  if (!config.enabled) {
    throw new AppException(SystemErrorCode.SYSTEM_ERROR, "Message queue is disabled");
  }
  if (connection && cachedUrl !== config.url) {
    await closeMq();
  }
  if (!connection) {
    connection = await amqp.connect(config.url);
    cachedUrl = config.url;
    connection.on("error", (err) => {
      mqLogger.warn("mq connection error", { message: err.message });
    });
    connection.on("close", () => {
      mqLogger.warn("mq connection closed");
      connection = null;
      channel = null;
    });
    mqLogger.info("mq connected", { url: config.url });
  }
  if (!channel) {
    channel = await connection.createChannel();
    channel.on("error", (err) => {
      mqLogger.warn("mq channel error", { message: err.message });
    });
    await channel.assertExchange(config.exchange, config.exchangeType, { durable: true });
    mqLogger.info("mq exchange asserted", {
      exchange: config.exchange,
      type: config.exchangeType,
    });
  }
  return channel;
}

/** 发布 JSON 消息到交换机 */
export async function publishMessage<T>(
  routingKey: string,
  payload: T,
  options: PublishOptions = {},
): Promise<{ messageId: string }> {
  const config = loadConfig().mq;
  const activeChannel = await ensureChannel(config);
  const messageId = options.messageId ?? randomUUID();
  const published = activeChannel.publish(
    config.exchange,
    routingKey,
    Buffer.from(JSON.stringify(payload)),
    {
      persistent: true,
      contentType: "application/json",
      messageId,
      timestamp: Date.now(),
      expiration: options.expiration,
      headers: {
        "x-published-at": new Date().toISOString(),
        ...(options.headers ?? {}),
      },
    },
  );
  if (!published) {
    await new Promise<void>((resolve) => activeChannel.once("drain", () => resolve()));
  }
  mqLogger.info("message published", { routingKey, messageId });
  return { messageId };
}

/** 消费消息并自动 ack / nack（默认失败不重新入队，避免死循环） */
export async function consumeMessage<T>(
  queueName: string,
  routingKey: string,
  handler: MqMessageHandler<T>,
  options: { prefetch?: number; requeueOnError?: boolean } = {},
): Promise<{ queue: string; consumerTag: string }> {
  const config = loadConfig().mq;
  const activeChannel = await ensureChannel(config);
  const queue = `${config.queuePrefix}${queueName}`;
  await activeChannel.assertQueue(queue, { durable: true });
  await activeChannel.bindQueue(queue, config.exchange, routingKey);
  if (options.prefetch) {
    await activeChannel.prefetch(options.prefetch);
  }

  const { consumerTag } = await activeChannel.consume(queue, (raw) => {
    if (!raw) return;
    void (async () => {
      try {
        const payload = JSON.parse(raw.content.toString()) as T;
        await handler(payload, {
          messageId: raw.properties.messageId,
          routingKey: raw.fields.routingKey,
          headers: (raw.properties.headers as Record<string, unknown> | undefined) ?? {},
          redelivered: raw.fields.redelivered,
        });
        activeChannel.ack(raw);
      } catch (err) {
        mqLogger.error("consume message failed", {
          queue,
          messageId: raw.properties.messageId,
          message: err instanceof Error ? err.message : String(err),
        });
        activeChannel.nack(raw, false, options.requeueOnError ?? false);
      }
    })();
  });

  mqLogger.info("mq consumer started", { queue, routingKey, consumerTag });
  return { queue, consumerTag };
}

export async function closeMq(): Promise<void> {
  try {
    if (channel) {
      await channel.close();
    }
  } catch {
    // ignore close error
  } finally {
    channel = null;
  }
  try {
    if (connection) {
      await connection.close();
    }
  } catch {
    // ignore close error
  } finally {
    connection = null;
    cachedUrl = "";
  }
}
