import type { NextFunction, Request, RequestHandler, Response } from "express";

/** 包装 async 控制器，将 Promise 拒绝统一交给全局异常拦截器 */
export function asyncHandler(
  handler: (req: Request, res: Response, next: NextFunction) => Promise<unknown>,
): RequestHandler {
  return (req, res, next) => {
    void Promise.resolve(handler(req, res, next)).catch(next);
  };
}
