import assert from "node:assert/strict";
import type { AddressInfo } from "node:net";
import { test } from "node:test";
import type { Server } from "node:http";
import express, { type Express } from "express";
import { authController } from "../src/auth/controller/auth.controller.js";
import { isDuplicateEntryError } from "../src/auth/dao/auth.dao.js";
import type { SysUserDO } from "../src/auth/domain/do/user.do.js";
import {
  parseEmailCodeDTO,
  parseLoginEmailDTO,
  parseRefreshTokenDTO,
} from "../src/auth/domain/dto/auth.dto.js";
import { USER_STATUS } from "../src/auth/domain/enums/user-status.enum.js";
import {
  createAuthService,
  type AuthRepository,
  type EmailCodeAdapter,
} from "../src/auth/service/auth.service.js";
import { UserErrorCode } from "../src/common/code/error-code.js";
import { loadConfig } from "../src/common/config/env.js";
import { AppException, BadRequestError } from "../src/common/exception/business-exception.js";
import { createOpenApiSpec } from "../src/common/docs/openapi.js";
import { errorHandler } from "../src/common/interceptor/errorHandler.js";
import { requestContext } from "../src/common/interceptor/requestContext.js";
import type { SendMailOptions, SendMailResult } from "../src/common/mail/mailer.js";

const TEST_JWT_SECRET = "auth-module-test-secret";
process.env.JWT_SECRET = TEST_JWT_SECRET;

interface ApiEnvelope<T = unknown> {
  code: number;
  level: string | null;
  ok: boolean;
  msg: string;
  data: T;
}

class MemoryAuthRepository implements AuthRepository {
  private readonly byId = new Map<string, SysUserDO>();
  private readonly emailToId = new Map<string, string>();

  async findByEmail(email: string): Promise<SysUserDO | null> {
    const id = this.emailToId.get(email);
    return id ? this.byId.get(id) ?? null : null;
  }

  async findById(id: string): Promise<SysUserDO | null> {
    return this.byId.get(id) ?? null;
  }

  async insert(data: SysUserDO): Promise<void> {
    if (this.emailToId.has(data.email)) {
      const err = new Error("duplicate email") as Error & { code?: string };
      err.code = "ER_DUP_ENTRY";
      throw err;
    }
    this.byId.set(data.id, data);
    this.emailToId.set(data.email, data.id);
  }

  async updateLastLogin(id: string, at: Date): Promise<void> {
    const user = this.byId.get(id);
    if (!user) return;
    user.lastLoginAt = at;
    user.updatedAt = at;
  }

  setStatus(email: string, status: number): void {
    const id = this.emailToId.get(email);
    const user = id ? this.byId.get(id) : undefined;
    if (user) user.status = status;
  }

  get count(): number {
    return this.byId.size;
  }
}

class FakeEmailCode implements EmailCodeAdapter {
  private readonly codes = new Map<string, string>();
  private readonly cooldowns = new Set<string>();
  createCalls = 0;
  clearCalls = 0;

  private key(scene: string, email: string): string {
    return `${scene}:${email}`;
  }

  async create(scene: string, email: string): Promise<string> {
    this.createCalls += 1;
    const key = this.key(scene, email);
    if (this.cooldowns.has(key)) {
      throw new AppException(UserErrorCode.VERIFY_CODE_TOO_FREQUENT);
    }
    const code = "123456";
    this.codes.set(key, code);
    this.cooldowns.add(key);
    return code;
  }

  async verify(scene: string, email: string, code: string, consume = true): Promise<void> {
    const key = this.key(scene, email);
    const expected = this.codes.get(key);
    if (!expected || expected !== code.trim()) {
      throw new AppException(UserErrorCode.VERIFY_CODE_INVALID);
    }
    if (consume) {
      this.codes.delete(key);
      this.cooldowns.delete(key);
    }
  }

  async clear(scene: string, email: string): Promise<void> {
    this.clearCalls += 1;
    const key = this.key(scene, email);
    this.codes.delete(key);
    this.cooldowns.delete(key);
  }

  hasCode(scene: string, email: string): boolean {
    return this.codes.has(this.key(scene, email));
  }
}

interface TestContext {
  app: Express;
  repo: MemoryAuthRepository;
  emailCode: FakeEmailCode;
  sentMails: SendMailOptions[];
  setFailMail: (fail: boolean) => void;
}

function createTestContext(options: {
  nodeEnv?: "development" | "production" | "test";
  mailEnabled?: boolean;
  failMail?: boolean;
} = {}): TestContext {
  const repo = new MemoryAuthRepository();
  const emailCode = new FakeEmailCode();
  const sentMails: SendMailOptions[] = [];
  let failMail = options.failMail ?? false;
  let idSeq = 0;

  const config = loadConfig({
    NODE_ENV: options.nodeEnv ?? "development",
    MAIL_ENABLED: options.mailEnabled ? "true" : "false",
    JWT_SECRET: "auth-module-test-secret",
    JWT_ACCESS_EXPIRES_IN: "2h",
  });

  const service = createAuthService({
    dao: repo,
    emailCode,
    sendMail: async (mail: SendMailOptions): Promise<SendMailResult> => {
      sentMails.push(mail);
      if (failMail) {
        failMail = false;
        throw new Error("smtp unavailable");
      }
      return {
        messageId: `mail-${sentMails.length}`,
        accepted: Array.isArray(mail.to) ? mail.to : [mail.to],
        rejected: [],
        skipped: false,
      };
    },
    config,
    now: () => new Date("2026-12-31T00:00:00.000Z"),
    randomId: () => `user-${++idSeq}`,
  });

  const app = express();
  app.use(requestContext);
  app.use(express.json());
  app.use("/api/v1/auth", authController(service));
  app.use(errorHandler);

  return {
    app,
    repo,
    emailCode,
    sentMails,
    setFailMail: (fail: boolean) => {
      failMail = fail;
    },
  };
}

async function withServer(app: Express, fn: (baseUrl: string) => Promise<void>): Promise<void> {
  const server: Server = app.listen(0);
  await new Promise<void>((resolve) => server.once("listening", resolve));
  const { port } = server.address() as AddressInfo;
  try {
    await fn(`http://127.0.0.1:${port}/api/v1/auth`);
  } finally {
    await new Promise<void>((resolve, reject) => {
      server.close((err) => (err ? reject(err) : resolve()));
    });
  }
}

async function postJson<T>(
  url: string,
  body: unknown,
  headers: Record<string, string> = {},
): Promise<{ status: number; body: ApiEnvelope<T> }> {
  const res = await fetch(url, {
    method: "POST",
    headers: { "Content-Type": "application/json", ...headers },
    body: JSON.stringify(body),
  });
  return { status: res.status, body: (await res.json()) as ApiEnvelope<T> };
}

interface LoginData {
  accessToken: string;
  refreshToken: string;
  tokenType: string;
  expiresIn: string;
  user: { id: string; email: string; nickname: string; roles: string[]; createdAt: string };
}

async function loginEmail(baseUrl: string, email: string): Promise<ApiEnvelope<LoginData>> {
  const codeRes = await postJson(baseUrl + "/email-code", { email });
  assert.equal(codeRes.status, 200);
  const loginRes = await postJson<LoginData>(baseUrl + "/login/email", { email, code: "123456" });
  assert.equal(loginRes.status, 200);
  return loginRes.body;
}

test("DTO 校验拒绝非法入参", () => {
  assert.throws(() => parseEmailCodeDTO({ email: "not-an-email" }), BadRequestError);
  assert.throws(() => parseEmailCodeDTO({ email: "a@b.com", scene: "reset" }), BadRequestError);
  assert.throws(() => parseEmailCodeDTO(null), BadRequestError);
  assert.throws(() => parseLoginEmailDTO({ email: "a@b.com", code: "123" }), BadRequestError);
  assert.throws(() => parseLoginEmailDTO({ email: "a@b.com", code: "abcdef" }), BadRequestError);
  assert.throws(() => parseRefreshTokenDTO({ refreshToken: "" }), BadRequestError);
  assert.throws(() => parseRefreshTokenDTO({ refreshToken: 123 }), BadRequestError);
  assert.deepEqual(parseEmailCodeDTO({ email: " User@Example.COM " }), {
    email: "user@example.com",
    scene: "login",
  });
});

test("重复键错误识别", () => {
  assert.equal(isDuplicateEntryError({ code: "ER_DUP_ENTRY" }), true);
  assert.equal(isDuplicateEntryError({ code: 1062 }), true);
  assert.equal(isDuplicateEntryError({ code: "ER_NO_REFERENCED_ROW" }), false);
  assert.equal(isDuplicateEntryError(null), false);
});

test("OpenAPI 包含 auth 接口", () => {
  const spec = createOpenApiSpec("/api/v1") as {
    paths: Record<string, unknown>;
    components: { securitySchemes: Record<string, unknown> };
  };
  assert.ok(spec.paths["/api/v1/auth/email-code"]);
  assert.ok(spec.paths["/api/v1/auth/login/email"]);
  assert.ok(spec.paths["/api/v1/auth/refresh"]);
  assert.ok(spec.paths["/api/v1/auth/me"]);
  assert.ok(spec.components.securitySchemes["bearerAuth"]);
});

test("开发环境发送验证码返回 devCode 并发送邮件，冷却内重复发送返回 30012", async () => {
  const ctx = createTestContext({ nodeEnv: "development", mailEnabled: false });
  await withServer(ctx.app, async (baseUrl) => {
    const first = await postJson<{
      email: string;
      expiresIn: number;
      cooldownSeconds: number;
      devCode?: string;
    }>(baseUrl + "/email-code", { email: "User@Example.COM" });

    assert.equal(first.status, 200);
    assert.equal(first.body.code, 0);
    assert.equal(first.body.data.email, "user@example.com");
    assert.equal(first.body.data.expiresIn, 300);
    assert.equal(first.body.data.cooldownSeconds, 60);
    assert.equal(first.body.data.devCode, "123456");
    assert.equal(ctx.sentMails.length, 1);
    assert.equal(ctx.sentMails[0]?.to, "user@example.com");
    assert.match(String(ctx.sentMails[0]?.text), /123456/);
    assert.equal(ctx.emailCode.hasCode("login", "user@example.com"), true);

    const duplicate = await postJson(baseUrl + "/email-code", { email: "user@example.com" });
    assert.equal(duplicate.status, 429);
    assert.equal(duplicate.body.code, 30012);
    assert.equal(ctx.emailCode.createCalls, 2);
  });
});

test("非开发环境不返回 devCode", async () => {
  const ctx = createTestContext({ nodeEnv: "test", mailEnabled: false });
  await withServer(ctx.app, async (baseUrl) => {
    const res = await postJson<{ devCode?: string }>(baseUrl + "/email-code", {
      email: "user@example.com",
    });
    assert.equal(res.status, 200);
    assert.equal("devCode" in res.body.data, false);
  });
});

test("邮件发送失败返回 10001 并清理验证码和冷却", async () => {
  const ctx = createTestContext({ nodeEnv: "development", mailEnabled: true, failMail: true });
  await withServer(ctx.app, async (baseUrl) => {
    const failed = await postJson(baseUrl + "/email-code", { email: "user@example.com" });
    assert.equal(failed.status, 500);
    assert.equal(failed.body.code, 10001);
    assert.equal(ctx.emailCode.clearCalls, 1);
    assert.equal(ctx.emailCode.hasCode("login", "user@example.com"), false);

    ctx.setFailMail(false);
    const retry = await postJson(baseUrl + "/email-code", { email: "user@example.com" });
    assert.equal(retry.status, 200);
    assert.equal(retry.body.code, 0);
  });
});

test("验证码登录首次自动创建用户，再次登录复用同一用户", async () => {
  const ctx = createTestContext();
  await withServer(ctx.app, async (baseUrl) => {
    const firstLogin = await loginEmail(baseUrl, "alice@example.com");
    const first = firstLogin.data;
    assert.equal(firstLogin.code, 0);
    assert.equal(first.tokenType, "Bearer");
    assert.equal(first.expiresIn, "2h");
    assert.ok(first.accessToken.length > 10);
    assert.ok(first.refreshToken.length > 10);
    assert.equal(first.user.email, "alice@example.com");
    assert.equal(first.user.nickname, "alice");
    assert.deepEqual(first.user.roles, ["user"]);
    assert.equal(ctx.repo.count, 1);

    const secondLogin = await loginEmail(baseUrl, "alice@example.com");
    assert.equal(secondLogin.data.user.id, first.user.id);
    assert.equal(ctx.repo.count, 1);
  });
});

test("验证码错误返回 30011 且不消费，正确登录后验证码不可复用", async () => {
  const ctx = createTestContext();
  await withServer(ctx.app, async (baseUrl) => {
    const sent = await postJson(baseUrl + "/email-code", { email: "bob@example.com" });
    assert.equal(sent.status, 200);
    assert.equal(ctx.emailCode.hasCode("login", "bob@example.com"), true);

    const wrong = await postJson(baseUrl + "/login/email", {
      email: "bob@example.com",
      code: "000000",
    });
    assert.equal(wrong.status, 400);
    assert.equal(wrong.body.code, 30011);
    assert.equal(ctx.emailCode.hasCode("login", "bob@example.com"), true);

    const ok = await postJson(baseUrl + "/login/email", {
      email: "bob@example.com",
      code: "123456",
    });
    assert.equal(ok.status, 200);

    const reused = await postJson(baseUrl + "/login/email", {
      email: "bob@example.com",
      code: "123456",
    });
    assert.equal(reused.status, 400);
    assert.equal(reused.body.code, 30011);
  });
});

test("禁用账号拒绝登录、刷新令牌与当前用户查询", async () => {
  const ctx = createTestContext();
  await withServer(ctx.app, async (baseUrl) => {
    const login = await loginEmail(baseUrl, "carol@example.com");
    const { accessToken, refreshToken } = login.data;
    ctx.repo.setStatus("carol@example.com", USER_STATUS.DISABLED);

    const codeRes = await postJson(baseUrl + "/email-code", { email: "carol@example.com" });
    assert.equal(codeRes.status, 200);

    const loginRes = await postJson(baseUrl + "/login/email", {
      email: "carol@example.com",
      code: "123456",
    });
    assert.equal(loginRes.status, 403);
    assert.equal(loginRes.body.code, 30008);

    const refreshRes = await postJson(baseUrl + "/refresh", { refreshToken });
    assert.equal(refreshRes.status, 403);
    assert.equal(refreshRes.body.code, 30008);

    const meRes = await fetch(baseUrl + "/me", {
      headers: { Authorization: `Bearer ${accessToken}` },
    });
    assert.equal(meRes.status, 403);
    const meBody = (await meRes.json()) as ApiEnvelope<unknown>;
    assert.equal(meBody.code, 30008);
  });
});

test("当前用户接口支持 Bearer 与 x-access-token，无令牌或无效令牌返回 401", async () => {
  const ctx = createTestContext();
  await withServer(ctx.app, async (baseUrl) => {
    const login = await loginEmail(baseUrl, "dave@example.com");
    const { accessToken } = login.data;

    const noToken = await fetch(baseUrl + "/me");
    assert.equal(noToken.status, 401);
    const noTokenBody = (await noToken.json()) as ApiEnvelope<unknown>;
    assert.equal(noTokenBody.code, 30007);

    const invalid = await fetch(baseUrl + "/me", {
      headers: { Authorization: "Bearer invalid-token" },
    });
    assert.equal(invalid.status, 401);

    const bearer = await fetch(baseUrl + "/me", {
      headers: { Authorization: `Bearer ${accessToken}` },
    });
    assert.equal(bearer.status, 200);
    const bearerBody = (await bearer.json()) as ApiEnvelope<{
      id: string;
      email: string;
      nickname: string;
      roles: string[];
    }>;
    assert.equal(bearerBody.code, 0);
    assert.equal(bearerBody.data.email, "dave@example.com");
    assert.equal(bearerBody.data.nickname, "dave");
    assert.deepEqual(bearerBody.data.roles, ["user"]);

    const headerToken = await fetch(baseUrl + "/me", {
      headers: { "x-access-token": accessToken },
    });
    assert.equal(headerToken.status, 200);
  });
});

test("刷新令牌成功，accessToken 与非法 refreshToken 不能用于刷新", async () => {
  const ctx = createTestContext();
  await withServer(ctx.app, async (baseUrl) => {
    const login = await loginEmail(baseUrl, "erin@example.com");
    const { accessToken, refreshToken } = login.data;

    const refreshed = await postJson<{
      accessToken: string;
      refreshToken: string;
      tokenType: string;
    }>(baseUrl + "/refresh", { refreshToken });
    assert.equal(refreshed.status, 200);
    assert.equal(refreshed.body.code, 0);
    assert.equal(refreshed.body.data.tokenType, "Bearer");
    assert.ok(refreshed.body.data.accessToken.length > 10);
    assert.ok(refreshed.body.data.refreshToken.length > 10);

    const withAccessToken = await postJson(baseUrl + "/refresh", { refreshToken: accessToken });
    assert.equal(withAccessToken.status, 401);
    assert.equal(withAccessToken.body.code, 30007);

    const invalid = await postJson(baseUrl + "/refresh", { refreshToken: "bad-token" });
    assert.equal(invalid.status, 401);
    assert.equal(invalid.body.code, 30007);
  });
});
