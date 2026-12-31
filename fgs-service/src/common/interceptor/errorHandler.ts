import type { ErrorRequestHandler } from "express";
import { SystemErrorCode, UserErrorCode } from "../code/error-code.js";
import { getRequestId } from "../context/request-context.js";
import { ResponseDTO } from "../domain/response.dto.js";
import { AppException } from "../exception/business-exception.js";
import { logger } from "../logger/logger.js";
import { getRequestIdFromResponse } from "./requestContext.js";

const errLogger = logger.child("errorHandler");

export const errorHandler: ErrorRequestHandler = (err, req, res, _next) => {
  const requestId = getRequestId() ?? getRequestIdFromResponse(res);
  const isAppException = err instanceof AppException;

  // 请求体 JSON 解析错误
  if (err instanceof SyntaxError && "status" in err && (err as { status?: number }).status === 400) {
    const body = ResponseDTO.error(UserErrorCode.PARAM_ERROR, "参数JSON格式错误", { requestId });
    res.status(400).json(body);
    return;
  }

  if (isAppException) {
    const body = ResponseDTO.error(err.errorCode, err.message, {
      requestId,
      ...(err.details !== undefined ? { details: err.details } : {}),
    });
    if (err.httpStatus >= 500) {
      errLogger.error(`${req.method} ${req.originalUrl}`, { message: err.message, stack: err.stack });
    }
    res.status(err.httpStatus).json(body);
    return;
  }

  errLogger.error(`${req.method} ${req.originalUrl} unhandled error`, {
    message: err instanceof Error ? err.message : String(err),
    stack: err instanceof Error ? err.stack : undefined,
  });
  const body = ResponseDTO.error(SystemErrorCode.SYSTEM_ERROR, undefined, { requestId });
  res.status(SystemErrorCode.SYSTEM_ERROR.httpStatus).json(body);
};
