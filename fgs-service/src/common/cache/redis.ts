import { Redis } from "ioredis";
import { loadConfig, type RedisConfig } from "../config/env.js";
import { logger } from "../logger/logger.js";

const redisLogger = logger.child("redis");

let client: Redis | null = null;

export function getRedis(config: RedisConfig = loadConfig().redis): Redis {
  if (!client) {
    client = new Redis({
      host: config.host,
      port: config.port,
      password: config.password,
      db: config.db,
      keyPrefix: config.keyPrefix,
      connectTimeout: config.connectTimeoutMs,
      maxRetriesPerRequest: 2,
      retryStrategy: (times) => Math.min(times * 200, 2000),
    });
    client.on("error", (err) => {
      redisLogger.warn("redis connection error", { message: err.message });
    });
    redisLogger.info("redis client created", {
      host: config.host,
      port: config.port,
      db: config.db,
      keyPrefix: config.keyPrefix,
    });
  }
  return client;
}

export async function redisGet(key: string): Promise<string | null> {
  return getRedis().get(key);
}

export async function redisSet(key: string, value: string, ttlSeconds?: number): Promise<void> {
  const redis = getRedis();
  if (ttlSeconds && ttlSeconds > 0) {
    await redis.set(key, value, "EX", ttlSeconds);
  } else {
    await redis.set(key, value);
  }
}

/** SET key value EX ttl NX：不存在时写入，返回是否写入成功 */
export async function redisSetIfAbsent(
  key: string,
  value: string,
  ttlSeconds: number,
): Promise<boolean> {
  const result = await getRedis().set(key, value, "EX", ttlSeconds, "NX");
  return result === "OK";
}

export async function redisDel(...keys: string[]): Promise<number> {
  if (keys.length === 0) return 0;
  return getRedis().del(...keys);
}

export async function redisExists(key: string): Promise<boolean> {
  return (await getRedis().exists(key)) > 0;
}

export async function redisTtl(key: string): Promise<number> {
  return getRedis().ttl(key);
}

export async function pingRedis(): Promise<boolean> {
  try {
    const pong = await getRedis().ping();
    return pong === "PONG";
  } catch (err) {
    redisLogger.warn("redis ping failed", {
      message: err instanceof Error ? err.message : String(err),
    });
    return false;
  }
}

export async function closeRedis(): Promise<void> {
  if (!client) return;
  const current = client;
  client = null;
  try {
    await current.quit();
  } catch {
    current.disconnect();
  }
}
