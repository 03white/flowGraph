import jwt, { type JwtPayload, type SignOptions } from "jsonwebtoken";
import { loadConfig, type JwtConfig } from "../config/env.js";
import { UnauthorizedError } from "../exception/business-exception.js";

export type TokenType = "access" | "refresh";

export interface AuthUser {
  id: string;
  username?: string;
  roles?: string[];
}

export interface TokenPayload extends JwtPayload {
  userId: string;
  username?: string;
  roles: string[];
  type: TokenType;
}

function buildPayload(user: AuthUser, type: TokenType): Omit<TokenPayload, "iat" | "exp"> {
  return {
    userId: user.id,
    ...(user.username ? { username: user.username } : {}),
    roles: user.roles ?? [],
    type,
  };
}

function sign(
  user: AuthUser,
  type: TokenType,
  expiresIn: string,
  config: JwtConfig,
): string {
  const options: SignOptions = {
    expiresIn: expiresIn as SignOptions["expiresIn"],
    issuer: config.issuer,
  };
  return jwt.sign(buildPayload(user, type), config.secret, options);
}

function verify(
  token: string,
  expectedType: TokenType,
  config: JwtConfig,
): TokenPayload {
  let decoded: string | JwtPayload;
  try {
    decoded = jwt.verify(token, config.secret, { issuer: config.issuer });
  } catch (err) {
    if (err instanceof jwt.TokenExpiredError) {
      throw new UnauthorizedError("登录已过期，请重新登录");
    }
    throw new UnauthorizedError("无效的访问令牌");
  }
  if (typeof decoded === "string" || decoded.type !== expectedType) {
    throw new UnauthorizedError("无效的访问令牌");
  }
  const payload = decoded as TokenPayload;
  if (!payload.userId || !Array.isArray(payload.roles)) {
    throw new UnauthorizedError("无效的访问令牌");
  }
  return payload;
}

export function signAccessToken(
  user: AuthUser,
  config: JwtConfig = loadConfig().auth,
): string {
  return sign(user, "access", config.accessExpiresIn, config);
}

export function signRefreshToken(
  user: AuthUser,
  config: JwtConfig = loadConfig().auth,
): string {
  return sign(user, "refresh", config.refreshExpiresIn, config);
}

export function verifyAccessToken(
  token: string,
  config: JwtConfig = loadConfig().auth,
): TokenPayload {
  return verify(token, "access", config);
}

export function verifyRefreshToken(
  token: string,
  config: JwtConfig = loadConfig().auth,
): TokenPayload {
  return verify(token, "refresh", config);
}
