import type { RequestHandler } from "express";
import { redisSetIfAbsent } from "../cache/redis.js";
import { UserErrorCode } from "../code/error-code.js";
import { getRequestContext } from "../context/request-context.js";
import { AppException } from "../exception/business-exception.js";

export interface RepeatSubmitOptions {
  /** 防重窗口（秒），默认 3 */
  windowSeconds?: number;
  /** 业务前缀，同前缀同用户同请求视为重复 */
  keyPrefix?: string;
}

/** 防重复提交中间件（基于 Redis SET NX EX），参考 01start RepeatSubmit */
export function repeatSubmit(options: RepeatSubmitOptions = {}): RequestHandler {
  const windowSeconds = options.windowSeconds ?? 3;
  const keyPrefix = options.keyPrefix ?? "submit";

  return (req, _res, next) => {
    const context = getRequestContext();
    const identity = context?.userId ?? req.ip ?? "anonymous";
    const key = `repeat:${keyPrefix}:${identity}:${req.method}:${req.originalUrl}`;
    redisSetIfAbsent(key, "1", windowSeconds)
      .then((acquired) => {
        if (!acquired) {
          next(new AppException(UserErrorCode.REPEAT_SUBMIT));
          return;
        }
        next();
      })
      .catch(next);
  };
}
