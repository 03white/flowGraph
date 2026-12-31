export type NodeEnv = "development" | "production" | "test";
export type LogLevel = "debug" | "info" | "warn" | "error";

export interface JwtConfig {
  secret: string;
  accessExpiresIn: string;
  refreshExpiresIn: string;
  issuer: string;
}

export interface MysqlConfig {
  host: string;
  port: number;
  user: string;
  password: string;
  database: string;
  connectionLimit: number;
  charset: string;
  allowPublicKeyRetrieval: boolean;
}

export interface RedisConfig {
  host: string;
  port: number;
  password?: string;
  db: number;
  keyPrefix: string;
  connectTimeoutMs: number;
}

export interface MqConfig {
  enabled: boolean;
  url: string;
  exchange: string;
  exchangeType: "topic" | "direct" | "fanout";
  queuePrefix: string;
}

export interface MailConfig {
  enabled: boolean;
  host: string;
  port: number;
  secure: boolean;
  user: string;
  password: string;
  from: string;
}

export interface AppConfig {
  nodeEnv: NodeEnv;
  host: string;
  port: number;
  apiPrefix: string;
  corsOrigin: string;
  bodyLimit: string;
  logLevel: LogLevel;
  auth: JwtConfig;
  mysql: MysqlConfig;
  redis: RedisConfig;
  mq: MqConfig;
  mail: MailConfig;
}

function parsePort(raw: string | undefined, fallback: number): number {
  if (!raw) return fallback;
  const port = Number(raw);
  if (!Number.isInteger(port) || port < 0 || port > 65535) {
    throw new Error(`Invalid PORT: ${raw}`);
  }
  return port;
}

function parseIntInRange(
  raw: string | undefined,
  fallback: number,
  name: string,
  min: number,
  max: number,
): number {
  if (!raw) return fallback;
  const value = Number(raw);
  if (!Number.isInteger(value) || value < min || value > max) {
    throw new Error(`Invalid ${name}: ${raw}`);
  }
  return value;
}

function parseBool(raw: string | undefined, fallback: boolean): boolean {
  if (!raw) return fallback;
  const normalized = raw.trim().toLowerCase();
  if (["1", "true", "yes", "on"].includes(normalized)) return true;
  if (["0", "false", "no", "off"].includes(normalized)) return false;
  throw new Error(`Invalid boolean value: ${raw}`);
}

function parseNodeEnv(raw: string | undefined): NodeEnv {
  if (raw === "production" || raw === "test" || raw === "development") {
    return raw;
  }
  return "development";
}

function parseLogLevel(raw: string | undefined): LogLevel {
  if (raw === "debug" || raw === "info" || raw === "warn" || raw === "error") {
    return raw;
  }
  return "info";
}

function normalizePrefix(raw: string | undefined): string {
  const prefix = (raw ?? "/api/v1").trim();
  if (!prefix || prefix === "/") return "";
  const withLeadingSlash = prefix.startsWith("/") ? prefix : `/${prefix}`;
  return withLeadingSlash.replace(/\/+$/, "");
}

function parseExchangeType(raw: string | undefined): MqConfig["exchangeType"] {
  if (raw === "direct" || raw === "fanout") return raw;
  return "topic";
}

export function loadConfig(env: NodeJS.ProcessEnv = process.env): AppConfig {
  const nodeEnv = parseNodeEnv(env.NODE_ENV);
  const rawJwtSecret = env.JWT_SECRET?.trim();
  if (nodeEnv === "production" && !rawJwtSecret) {
    throw new Error("JWT_SECRET is required in production");
  }

  return {
    nodeEnv,
    host: env.HOST?.trim() || "0.0.0.0",
    port: parsePort(env.PORT, 3000),
    apiPrefix: normalizePrefix(env.API_PREFIX),
    corsOrigin: env.CORS_ORIGIN?.trim() || "*",
    bodyLimit: env.BODY_LIMIT?.trim() || "1mb",
    logLevel: parseLogLevel(env.LOG_LEVEL),
    auth: {
      secret: rawJwtSecret || "fgs-dev-secret-change-me",
      accessExpiresIn: env.JWT_ACCESS_EXPIRES_IN?.trim() || "2h",
      refreshExpiresIn: env.JWT_REFRESH_EXPIRES_IN?.trim() || "7d",
      issuer: env.JWT_ISSUER?.trim() || "fgs-service",
    },
    mysql: {
      host: env.DB_HOST?.trim() || "127.0.0.1",
      port: parseIntInRange(env.DB_PORT, 3306, "DB_PORT", 0, 65535),
      user: env.DB_USER?.trim() || "root",
      password: env.DB_PASSWORD ?? "",
      database: env.DB_NAME?.trim() || "fgs",
      connectionLimit: parseIntInRange(env.DB_POOL_SIZE, 10, "DB_POOL_SIZE", 1, 1000),
      charset: env.DB_CHARSET?.trim() || "utf8mb4",
      allowPublicKeyRetrieval: parseBool(env.DB_ALLOW_PUBLIC_KEY_RETRIEVAL, false),
    },
    redis: {
      host: env.REDIS_HOST?.trim() || "127.0.0.1",
      port: parseIntInRange(env.REDIS_PORT, 6379, "REDIS_PORT", 0, 65535),
      password: env.REDIS_PASSWORD?.trim() || undefined,
      db: parseIntInRange(env.REDIS_DB, 0, "REDIS_DB", 0, 64),
      keyPrefix: env.REDIS_KEY_PREFIX?.trim() || "fgs:",
      connectTimeoutMs: parseIntInRange(env.REDIS_CONNECT_TIMEOUT_MS, 5000, "REDIS_CONNECT_TIMEOUT_MS", 100, 60000),
    },
    mq: {
      enabled: parseBool(env.MQ_ENABLED, true),
      url: env.MQ_URL?.trim() || "amqp://guest:guest@127.0.0.1:5672",
      exchange: env.MQ_EXCHANGE?.trim() || "fgs.events",
      exchangeType: parseExchangeType(env.MQ_EXCHANGE_TYPE?.trim()),
      queuePrefix: env.MQ_QUEUE_PREFIX?.trim() || "fgs.",
    },
    mail: {
      enabled: parseBool(env.MAIL_ENABLED, false),
      host: env.MAIL_HOST?.trim() || "127.0.0.1",
      port: parseIntInRange(env.MAIL_PORT, 1025, "MAIL_PORT", 0, 65535),
      secure: parseBool(env.MAIL_SECURE, false),
      user: env.MAIL_USER?.trim() || "",
      password: env.MAIL_PASSWORD ?? "",
      from: env.MAIL_FROM?.trim() || "FGS <no-reply@fgs.local>",
    },
  };
}
