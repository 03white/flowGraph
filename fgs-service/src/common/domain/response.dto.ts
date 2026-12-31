import { OK_CODE, OK_MSG, type ErrorCode } from "../code/error-code.js";

/**
 * 统一响应体（参考 01start ResponseDTO）
 * 成功：code = 0, ok = true, msg = "success", data = 业务数据
 * 失败：code = 错误码, ok = false, level = 错误层级, msg = 错误信息, data = 附加数据
 */
export class ResponseDTO<T = unknown> {
  readonly code: number;
  readonly level: string | null;
  readonly ok: boolean;
  readonly msg: string;
  readonly data: T | null;

  private constructor(
    code: number,
    level: string | null,
    ok: boolean,
    msg: string,
    data: T | null,
  ) {
    this.code = code;
    this.level = level;
    this.ok = ok;
    this.msg = msg;
    this.data = data;
  }

  static ok(): ResponseDTO<null>;
  static ok<T>(data: T, msg?: string): ResponseDTO<T>;
  static ok<T>(data: T | null = null, msg: string = OK_MSG): ResponseDTO<T> {
    return new ResponseDTO(OK_CODE, null, true, msg, data);
  }

  static okMsg<T = null>(msg: string): ResponseDTO<T> {
    return new ResponseDTO<T>(OK_CODE, null, true, msg, null);
  }

  static error<T = unknown>(
    errorCode: ErrorCode,
    msg?: string,
    data: T | null = null,
  ): ResponseDTO<T> {
    return new ResponseDTO(errorCode.code, errorCode.level, false, msg ?? errorCode.msg, data);
  }

  static errorData<T>(errorCode: ErrorCode, data: T, msg?: string): ResponseDTO<T> {
    return new ResponseDTO(errorCode.code, errorCode.level, false, msg ?? errorCode.msg, data);
  }
}
