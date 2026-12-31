export const OK_CODE = 0;
export const OK_MSG = "success";

export const ErrorLevel = {
  SYSTEM: "system",
  USER: "user",
  UNEXPECTED: "unexpected",
} as const;

export type ErrorLevel = (typeof ErrorLevel)[keyof typeof ErrorLevel];

export interface ErrorCode {
  /** 业务错误码 */
  code: number;
  /** 默认错误提示 */
  msg: string;
  /** 错误归属层级：system / user / unexpected */
  level: ErrorLevel;
  /** 默认 HTTP 状态码 */
  httpStatus: number;
}

export const SystemErrorCode = {
  SYSTEM_ERROR: {
    code: 10001,
    msg: "系统似乎出现了点小问题",
    level: ErrorLevel.SYSTEM,
    httpStatus: 500,
  },
  NOT_FOUND: {
    code: 10002,
    msg: "请求的资源不存在",
    level: ErrorLevel.SYSTEM,
    httpStatus: 404,
  },
} as const satisfies Record<string, ErrorCode>;

export const UserErrorCode = {
  PARAM_ERROR: {
    code: 30001,
    msg: "参数错误",
    level: ErrorLevel.USER,
    httpStatus: 400,
  },
  DATA_NOT_EXIST: {
    code: 30002,
    msg: "数据不存在",
    level: ErrorLevel.USER,
    httpStatus: 404,
  },
  ALREADY_EXIST: {
    code: 30003,
    msg: "数据已存在",
    level: ErrorLevel.USER,
    httpStatus: 409,
  },
  REPEAT_SUBMIT: {
    code: 30004,
    msg: "请勿重复提交",
    level: ErrorLevel.USER,
    httpStatus: 429,
  },
  NO_PERMISSION: {
    code: 30005,
    msg: "您没有权限访问此资源",
    level: ErrorLevel.USER,
    httpStatus: 403,
  },
  DEVELOPING: {
    code: 30006,
    msg: "功能正在开发中，敬请期待",
    level: ErrorLevel.USER,
    httpStatus: 501,
  },
  LOGIN_STATE_INVALID: {
    code: 30007,
    msg: "您还未登录或登录已失效，请重新登录",
    level: ErrorLevel.USER,
    httpStatus: 401,
  },
  USER_DISABLED: {
    code: 30008,
    msg: "账号已被禁用",
    level: ErrorLevel.USER,
    httpStatus: 403,
  },
  VERIFY_CODE_INVALID: {
    code: 30011,
    msg: "验证码错误或已过期",
    level: ErrorLevel.USER,
    httpStatus: 400,
  },
  VERIFY_CODE_TOO_FREQUENT: {
    code: 30012,
    msg: "验证码发送过于频繁，请稍后再试",
    level: ErrorLevel.USER,
    httpStatus: 429,
  },
} as const satisfies Record<string, ErrorCode>;
