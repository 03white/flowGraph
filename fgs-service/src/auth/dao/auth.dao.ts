import type { RowDataPacket } from "mysql2/promise";
import { mysqlExecute, mysqlQuery } from "../../common/database/mysql.js";
import type { SysUserDO } from "../domain/do/user.do.js";

interface SysUserRow extends RowDataPacket {
  id: string;
  email: string;
  nickname: string;
  password_hash: string | null;
  role: string;
  status: number;
  created_at: Date | string;
  updated_at: Date | string;
  last_login_at: Date | string | null;
}

function toDate(value: Date | string): Date {
  return value instanceof Date ? value : new Date(value);
}

function toDO(row: SysUserRow): SysUserDO {
  return {
    id: row.id,
    email: row.email,
    nickname: row.nickname,
    passwordHash: row.password_hash,
    role: row.role,
    status: row.status,
    createdAt: toDate(row.created_at),
    updatedAt: toDate(row.updated_at),
    lastLoginAt: row.last_login_at ? toDate(row.last_login_at) : null,
  };
}

export function isDuplicateEntryError(err: unknown): boolean {
  if (!err || typeof err !== "object") return false;
  const code = (err as { code?: unknown }).code;
  return code === "ER_DUP_ENTRY" || code === 1062;
}

export const authDao = {
  async findByEmail(email: string): Promise<SysUserDO | null> {
    const rows = await mysqlQuery<SysUserRow[]>(
      "SELECT id, email, nickname, password_hash, role, status, created_at, updated_at, last_login_at FROM sys_user WHERE email = ? LIMIT 1",
      [email],
    );
    return rows[0] ? toDO(rows[0]) : null;
  },

  async findById(id: string): Promise<SysUserDO | null> {
    const rows = await mysqlQuery<SysUserRow[]>(
      "SELECT id, email, nickname, password_hash, role, status, created_at, updated_at, last_login_at FROM sys_user WHERE id = ? LIMIT 1",
      [id],
    );
    return rows[0] ? toDO(rows[0]) : null;
  },

  async insert(data: SysUserDO): Promise<void> {
    await mysqlExecute(
      "INSERT INTO sys_user (id, email, nickname, password_hash, role, status, created_at, updated_at, last_login_at) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)",
      [
        data.id,
        data.email,
        data.nickname,
        data.passwordHash,
        data.role,
        data.status,
        data.createdAt,
        data.updatedAt,
        data.lastLoginAt,
      ],
    );
  },

  async updateLastLogin(id: string, at: Date): Promise<void> {
    await mysqlExecute(
      "UPDATE sys_user SET last_login_at = ?, updated_at = ? WHERE id = ?",
      [at, at, id],
    );
  },
};
