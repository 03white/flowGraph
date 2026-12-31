import mysql, {
  type Pool,
  type PoolConnection,
  type ResultSetHeader,
  type RowDataPacket,
} from "mysql2/promise";
import { loadConfig, type MysqlConfig } from "../config/env.js";
import { logger } from "../logger/logger.js";

const dbLogger = logger.child("mysql");

let pool: Pool | null = null;

export function getMysqlPool(config: MysqlConfig = loadConfig().mysql): Pool {
  if (!pool) {
    pool = mysql.createPool({
      host: config.host,
      port: config.port,
      user: config.user,
      password: config.password,
      database: config.database,
      charset: config.charset,
      waitForConnections: true,
      connectionLimit: config.connectionLimit,
      queueLimit: 0,
      enableKeepAlive: true,
      allowPublicKeyRetrieval: config.allowPublicKeyRetrieval,
      timezone: "Z",
    });
    dbLogger.info("mysql pool created", {
      host: config.host,
      port: config.port,
      database: config.database,
      connectionLimit: config.connectionLimit,
    });
  }
  return pool;
}

/** 执行查询（SELECT），返回行数组 */
export async function mysqlQuery<T = RowDataPacket[]>(
  sql: string,
  params: unknown[] = [],
): Promise<T> {
  const [rows] = await getMysqlPool().query(sql, params);
  return rows as T;
}

/** 执行写入（INSERT/UPDATE/DELETE），返回 ResultSetHeader */
export async function mysqlExecute(
  sql: string,
  params: unknown[] = [],
): Promise<ResultSetHeader> {
  const [result] = await getMysqlPool().execute(sql, params as never[]);
  return result as ResultSetHeader;
}

/** 事务：回调内使用同一连接执行 SQL，异常自动回滚 */
export async function withMysqlTransaction<T>(
  handler: (connection: PoolConnection) => Promise<T>,
): Promise<T> {
  const connection = await getMysqlPool().getConnection();
  try {
    await connection.beginTransaction();
    const result = await handler(connection);
    await connection.commit();
    return result;
  } catch (err) {
    await connection.rollback();
    throw err;
  } finally {
    connection.release();
  }
}

export async function pingMysql(): Promise<boolean> {
  try {
    await getMysqlPool().query("SELECT 1");
    return true;
  } catch (err) {
    dbLogger.warn("mysql ping failed", {
      message: err instanceof Error ? err.message : String(err),
    });
    return false;
  }
}

export async function closeMysql(): Promise<void> {
  if (!pool) return;
  const current = pool;
  pool = null;
  await current.end();
}
