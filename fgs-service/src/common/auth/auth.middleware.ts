import type { Request, RequestHandler } from "express";
import { REQUEST_HEADER } from "../constant/request.const.js";
import { updateRequestContext } from "../context/request-context.js";
import { ForbiddenError, UnauthorizedError } from "../exception/business-exception.js";
import { verifyAccessToken, type TokenPayload } from "./jwt.js";

declare module "express-serve-static-core" {
  interface Request {
    auth?: TokenPayload;
  }
}

export function extractAccessToken(req: Request): string | undefined {
  const headerToken = req.header(REQUEST_HEADER.ACCESS_TOKEN)?.trim();
  if (headerToken) return headerToken;

  const authorization = req.header("authorization")?.trim();
  if (authorization?.toLowerCase().startsWith("bearer ")) {
    return authorization.slice(7).trim() || undefined;
  }
  return undefined;
}

function authenticateRequest(req: Request): void {
  const token = extractAccessToken(req);
  if (!token) {
    throw new UnauthorizedError();
  }
  const payload = verifyAccessToken(token);
  req.auth = payload;
  updateRequestContext({
    userId: payload.userId,
    username: payload.username,
    roles: payload.roles,
  });
}

/** 登录校验中间件：从 x-access-token 或 Authorization: Bearer 提取并校验 JWT */
export const authenticate: RequestHandler = (req, _res, next) => {
  try {
    authenticateRequest(req);
    next();
  } catch (err) {
    next(err);
  }
};

/** 可选登录校验：未带 token 时匿名放行，带了 token 则校验 */
export const optionalAuthenticate: RequestHandler = (req, _res, next) => {
  try {
    if (extractAccessToken(req)) {
      authenticateRequest(req);
    }
    next();
  } catch (err) {
    next(err);
  }
};

/** 角色校验中间件：需挂在 authenticate 之后，满足任一角色即放行 */
export function requireRoles(...roles: string[]): RequestHandler {
  return (req, _res, next) => {
    if (!req.auth) {
      next(new UnauthorizedError());
      return;
    }
    if (roles.length > 0 && !roles.some((role) => req.auth?.roles.includes(role))) {
      next(new ForbiddenError());
      return;
    }
    next();
  };
}
