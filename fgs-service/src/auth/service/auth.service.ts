import { randomUUID } from "node:crypto";
import { loadConfig, type AppConfig } from "../../common/config/env.js";
import {
  EMAIL_CODE_COOLDOWN_SECONDS,
  EMAIL_CODE_LENGTH,
  EMAIL_CODE_TTL_SECONDS,
  clearEmailVerificationCode,
  createEmailVerificationCode,
  verifyEmailVerificationCode,
} from "../../common/auth/email-code.js";
import {
  signAccessToken,
  signRefreshToken,
  verifyRefreshToken,
  type AuthUser,
} from "../../common/auth/jwt.js";
import { SystemErrorCode, UserErrorCode } from "../../common/code/error-code.js";
import { AppException, BusinessException, UnauthorizedError } from "../../common/exception/business-exception.js";
import { logger } from "../../common/logger/logger.js";
import { sendMail, type SendMailOptions, type SendMailResult } from "../../common/mail/mailer.js";
import { authDao, isDuplicateEntryError } from "../dao/auth.dao.js";
import type { SysUserDO } from "../domain/do/user.do.js";
import type {
  EmailCodeDTO,
  LoginEmailDTO,
  RefreshTokenDTO,
} from "../domain/dto/auth.dto.js";
import { USER_STATUS } from "../domain/enums/user-status.enum.js";
import type {
  EmailCodeVO,
  LoginVO,
  TokenVO,
  UserVO,
} from "../domain/vo/auth.vo.js";

const authLogger = logger.child("auth");

export interface AuthRepository {
  findByEmail(email: string): Promise<SysUserDO | null>;
  findById(id: string): Promise<SysUserDO | null>;
  insert(data: SysUserDO): Promise<void>;
  updateLastLogin(id: string, at: Date): Promise<void>;
}

export interface EmailCodeAdapter {
  create(scene: string, email: string, options?: {
    ttlSeconds?: number;
    cooldownSeconds?: number;
    length?: number;
  }): Promise<string>;
  verify(scene: string, email: string, code: string, consume?: boolean): Promise<void>;
  clear(scene: string, email: string): Promise<void>;
}

export interface AuthServiceDeps {
  dao: AuthRepository;
  emailCode: EmailCodeAdapter;
  sendMail: (options: SendMailOptions) => Promise<SendMailResult>;
  config: Pick<AppConfig, "nodeEnv" | "auth" | "mail">;
  now?: () => Date;
  randomId?: () => string;
}

export interface AuthService {
  sendEmailCode(dto: EmailCodeDTO): Promise<EmailCodeVO>;
  loginWithEmail(dto: LoginEmailDTO): Promise<LoginVO>;
  refreshToken(dto: RefreshTokenDTO): Promise<TokenVO>;
  getCurrentUser(userId: string): Promise<UserVO>;
}

function toUserVO(user: SysUserDO): UserVO {
  return {
    id: user.id,
    email: user.email,
    nickname: user.nickname,
    roles: [user.role],
    createdAt: user.createdAt.toISOString(),
  };
}

function toAuthUser(user: SysUserDO): AuthUser {
  return {
    id: user.id,
    username: user.email,
    roles: [user.role],
  };
}

function emailNickname(email: string): string {
  const prefix = email.split("@")[0]?.trim() || "user";
  return prefix.slice(0, 64);
}

function ensureUserActive(user: SysUserDO): void {
  if (user.status !== USER_STATUS.NORMAL) {
    throw new AppException(UserErrorCode.USER_DISABLED);
  }
}

export function createAuthService(deps: AuthServiceDeps): AuthService {
  const now = deps.now ?? (() => new Date());
  const randomId = deps.randomId ?? (() => randomUUID());

  async function findOrCreateUser(email: string): Promise<{ user: SysUserDO; created: boolean }> {
    const existing = await deps.dao.findByEmail(email);
    if (existing) return { user: existing, created: false };

    const timestamp = now();
    const createdUser: SysUserDO = {
      id: randomId(),
      email,
      nickname: emailNickname(email),
      passwordHash: null,
      role: "user",
      status: USER_STATUS.NORMAL,
      createdAt: timestamp,
      updatedAt: timestamp,
      lastLoginAt: timestamp,
    };
    try {
      await deps.dao.insert(createdUser);
      return { user: createdUser, created: true };
    } catch (err) {
      if (!isDuplicateEntryError(err)) throw err;
      const concurrent = await deps.dao.findByEmail(email);
      if (!concurrent) throw err;
      return { user: concurrent, created: false };
    }
  }

  return {
    async sendEmailCode(dto: EmailCodeDTO): Promise<EmailCodeVO> {
      const code = await deps.emailCode.create(dto.scene, dto.email, {
        ttlSeconds: EMAIL_CODE_TTL_SECONDS,
        cooldownSeconds: EMAIL_CODE_COOLDOWN_SECONDS,
        length: EMAIL_CODE_LENGTH,
      });

      try {
        await deps.sendMail({
          to: dto.email,
          subject: "FGS 登录验证码",
          text: `验证码：${code}，${Math.floor(EMAIL_CODE_TTL_SECONDS / 60)} 分钟内有效。如非本人操作请忽略。`,
        });
      } catch (err) {
        await deps.emailCode.clear(dto.scene, dto.email).catch(() => undefined);
        authLogger.error("send email code failed", {
          email: dto.email,
          message: err instanceof Error ? err.message : String(err),
        });
        throw new BusinessException(SystemErrorCode.SYSTEM_ERROR, "验证码邮件发送失败，请稍后重试");
      }

      const vo: EmailCodeVO = {
        email: dto.email,
        expiresIn: EMAIL_CODE_TTL_SECONDS,
        cooldownSeconds: EMAIL_CODE_COOLDOWN_SECONDS,
      };
      if (deps.config.nodeEnv === "development" && !deps.config.mail.enabled) {
        vo.devCode = code;
        authLogger.info("development email verification code", {
          email: dto.email,
          scene: dto.scene,
          code,
        });
      }
      return vo;
    },

    async loginWithEmail(dto: LoginEmailDTO): Promise<LoginVO> {
      await deps.emailCode.verify(dto.scene, dto.email, dto.code);

      const { user, created } = await findOrCreateUser(dto.email);
      ensureUserActive(user);

      const loginAt = now();
      if (!created) {
        await deps.dao.updateLastLogin(user.id, loginAt);
        user.lastLoginAt = loginAt;
        user.updatedAt = loginAt;
      }

      const authUser = toAuthUser(user);
      return {
        accessToken: signAccessToken(authUser, deps.config.auth),
        refreshToken: signRefreshToken(authUser, deps.config.auth),
        tokenType: "Bearer",
        expiresIn: deps.config.auth.accessExpiresIn,
        user: toUserVO(user),
      };
    },

    async refreshToken(dto: RefreshTokenDTO): Promise<TokenVO> {
      const payload = verifyRefreshToken(dto.refreshToken, deps.config.auth);
      const user = await deps.dao.findById(payload.userId);
      if (!user) throw new UnauthorizedError();
      ensureUserActive(user);

      const authUser = toAuthUser(user);
      return {
        accessToken: signAccessToken(authUser, deps.config.auth),
        refreshToken: signRefreshToken(authUser, deps.config.auth),
        tokenType: "Bearer",
      };
    },

    async getCurrentUser(userId: string): Promise<UserVO> {
      const user = await deps.dao.findById(userId);
      if (!user) throw new UnauthorizedError();
      ensureUserActive(user);
      return toUserVO(user);
    },
  };
}

export function createDefaultAuthService(config: AppConfig = loadConfig()): AuthService {
  return createAuthService({
    dao: authDao,
    emailCode: {
      create: createEmailVerificationCode,
      verify: verifyEmailVerificationCode,
      clear: clearEmailVerificationCode,
    },
    sendMail,
    config,
  });
}
