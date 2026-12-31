import {
  SystemErrorCode,
  UserErrorCode,
  type ErrorCode,
} from "../code/error-code.js";

/**
 * 业务/HTTP 异常基类（参考 01start BusinessException）
 * 由全局异常拦截器统一转换为 ResponseDTO
 */
export class AppException extends Error {
  readonly httpStatus: number;

  constructor(
    readonly errorCode: ErrorCode,
    message?: string,
    readonly details?: unknown,
    httpStatus?: number,
  ) {
    super(message ?? errorCode.msg);
    this.name = new.target.name;
    this.httpStatus = httpStatus ?? errorCode.httpStatus;
  }
}

export class BusinessException extends AppException {
  constructor(errorCode: ErrorCode = SystemErrorCode.SYSTEM_ERROR, message?: string) {
    super(errorCode, message);
  }
}

export class BadRequestError extends AppException {
  constructor(message: string = UserErrorCode.PARAM_ERROR.msg, details?: unknown) {
    super(UserErrorCode.PARAM_ERROR, message, details);
  }
}

export class NotFoundError extends AppException {
  constructor(message: string = UserErrorCode.DATA_NOT_EXIST.msg) {
    super(UserErrorCode.DATA_NOT_EXIST, message);
  }
}

export class UnauthorizedError extends AppException {
  constructor(message: string = UserErrorCode.LOGIN_STATE_INVALID.msg) {
    super(UserErrorCode.LOGIN_STATE_INVALID, message);
  }
}

export class ForbiddenError extends AppException {
  constructor(message: string = UserErrorCode.NO_PERMISSION.msg) {
    super(UserErrorCode.NO_PERMISSION, message);
  }
}

export class ConflictError extends AppException {
  constructor(message: string = UserErrorCode.ALREADY_EXIST.msg) {
    super(UserErrorCode.ALREADY_EXIST, message);
  }
}
