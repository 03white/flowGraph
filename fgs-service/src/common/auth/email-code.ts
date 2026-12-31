import { randomInt, timingSafeEqual } from "node:crypto";
import { redisDel, redisGet, redisSet, redisSetIfAbsent } from "../cache/redis.js";
import { UserErrorCode } from "../code/error-code.js";
import { AppException } from "../exception/business-exception.js";

function codeKey(scene: string, email: string): string {
  return `auth:email-code:${scene}:${email.trim().toLowerCase()}`;
}

function cooldownKey(scene: string, email: string): string {
  return `${codeKey(scene, email)}:cooldown`;
}

export const EMAIL_CODE_TTL_SECONDS = 300;
export const EMAIL_CODE_COOLDOWN_SECONDS = 60;
export const EMAIL_CODE_LENGTH = 6;

export interface EmailCodeOptions {
  /** 验证码有效期（秒），默认 300 */
  ttlSeconds?: number;
  /** 发送冷却时间（秒），默认 60 */
  cooldownSeconds?: number;
  /** 验证码位数，默认 6 */
  length?: number;
}

export function generateNumericCode(length = 6): string {
  const safeLength = Math.min(Math.max(Math.trunc(length), 4), 8);
  const max = 10 ** safeLength;
  return randomInt(0, max).toString().padStart(safeLength, "0");
}

/**
 * 生成并保存邮箱验证码（Redis），带发送冷却限制。
 * 返回验证码，由调用方通过邮件发送给用户。
 */
export async function createEmailVerificationCode(
  scene: string,
  email: string,
  options: EmailCodeOptions = {},
): Promise<string> {
  const ttlSeconds = options.ttlSeconds ?? EMAIL_CODE_TTL_SECONDS;
  const cooldownSeconds = options.cooldownSeconds ?? EMAIL_CODE_COOLDOWN_SECONDS;
  const acquired = await redisSetIfAbsent(cooldownKey(scene, email), "1", cooldownSeconds);
  if (!acquired) {
    throw new AppException(UserErrorCode.VERIFY_CODE_TOO_FREQUENT);
  }
  const code = generateNumericCode(options.length ?? EMAIL_CODE_LENGTH);
  await redisSet(codeKey(scene, email), code, ttlSeconds);
  return code;
}

export async function clearEmailVerificationCode(scene: string, email: string): Promise<void> {
  await redisDel(codeKey(scene, email), cooldownKey(scene, email));
}

function safeEquals(a: string, b: string): boolean {
  const bufferA = Buffer.from(a);
  const bufferB = Buffer.from(b);
  if (bufferA.length !== bufferB.length) return false;
  return timingSafeEqual(bufferA, bufferB);
}

/**
 * 校验邮箱验证码，成功后默认消费掉（删除验证码与冷却标记）。
 */
export async function verifyEmailVerificationCode(
  scene: string,
  email: string,
  input: string,
  consume = true,
): Promise<void> {
  const key = codeKey(scene, email);
  const expected = await redisGet(key);
  if (!expected || !safeEquals(expected, input.trim())) {
    throw new AppException(UserErrorCode.VERIFY_CODE_INVALID);
  }
  if (consume) {
    await redisDel(key, cooldownKey(scene, email));
  }
}
