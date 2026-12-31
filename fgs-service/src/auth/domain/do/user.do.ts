import type { UserStatus } from "../enums/user-status.enum.js";

/** 对应 sys_user 表的数据对象 */
export interface SysUserDO {
  id: string;
  email: string;
  nickname: string;
  passwordHash: string | null;
  role: string;
  status: UserStatus | number;
  createdAt: Date;
  updatedAt: Date;
  lastLoginAt: Date | null;
}
