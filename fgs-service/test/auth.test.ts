import assert from "node:assert/strict";
import type { AddressInfo } from "node:net";
import { after, before, test } from "node:test";
import type { Server } from "node:http";
import express from "express";
import jwt from "jsonwebtoken";
import { loadConfig, type JwtConfig } from "../src/common/config/env.js";
import {
  hashPassword,
  verifyPassword,
} from "../src/common/auth/password.js";
import {
  signAccessToken,
  signRefreshToken,
  verifyAccessToken,
  verifyRefreshToken,
} from "../src/common/auth/jwt.js";
import {
  authenticate,
  requireRoles,
} from "../src/common/auth/auth.middleware.js";
import { errorHandler } from "../src/common/interceptor/errorHandler.js";
import { ResponseDTO } from "../src/common/domain/response.dto.js";
import { generateNumericCode } from "../src/common/auth/email-code.js";

let server: Server;
let baseUrl: string;

before(async () => {
  const app = express();
  app.get("/private", authenticate, (req, res) => {
    res.json(ResponseDTO.ok({ userId: req.auth?.userId, roles: req.auth?.roles }));
  });
  app.get("/admin", authenticate, requireRoles("admin"), (req, res) => {
    res.json(ResponseDTO.ok({ userId: req.auth?.userId }));
  });
  app.use(errorHandler);
  server = app.listen(0);
  await new Promise<void>((resolve) => server.once("listening", resolve));
  const { port } = server.address() as AddressInfo;
  baseUrl = `http://127.0.0.1:${port}`;
});

after(async () => {
  await new Promise<void>((resolve, reject) => {
    server.close((err) => (err ? reject(err) : resolve()));
  });
});

test("password hashing and verification", async () => {
  const hash = await hashPassword("Passw0rd!");
  assert.notEqual(hash, "Passw0rd!");
  assert.equal(await verifyPassword("Passw0rd!", hash), true);
  assert.equal(await verifyPassword("wrong", hash), false);
});

test("JWT sign and verify access/refresh tokens", () => {
  const config: JwtConfig = loadConfig({ NODE_ENV: "test" }).auth;
  const access = signAccessToken(
    { id: "u1", username: "alice", roles: ["user"] },
    config,
  );
  const accessPayload = verifyAccessToken(access, config);
  assert.equal(accessPayload.userId, "u1");
  assert.equal(accessPayload.username, "alice");
  assert.deepEqual(accessPayload.roles, ["user"]);
  assert.equal(accessPayload.type, "access");

  const refresh = signRefreshToken({ id: "u1" }, config);
  const refreshPayload = verifyRefreshToken(refresh, config);
  assert.equal(refreshPayload.type, "refresh");

  assert.throws(() => verifyAccessToken(refresh, config));
  const expired = jwt.sign(
    { userId: "u1", roles: [], type: "access" },
    config.secret,
    { expiresIn: -1, issuer: config.issuer },
  );
  assert.throws(() => verifyAccessToken(expired, config));
});

test("auth middleware accepts header token and enforces roles", async () => {
  const token = signAccessToken({
    id: "u1",
    username: "alice",
    roles: ["user"],
  });

  const noToken = await fetch(`${baseUrl}/private`);
  assert.equal(noToken.status, 401);
  const noTokenBody = (await noToken.json()) as { code: number; ok: boolean };
  assert.equal(noTokenBody.code, 30007);
  assert.equal(noTokenBody.ok, false);

  const bearer = await fetch(`${baseUrl}/private`, {
    headers: { Authorization: `Bearer ${token}` },
  });
  assert.equal(bearer.status, 200);
  const bearerBody = (await bearer.json()) as {
    data: { userId: string; roles: string[] };
  };
  assert.equal(bearerBody.data.userId, "u1");
  assert.deepEqual(bearerBody.data.roles, ["user"]);

  const accessHeader = await fetch(`${baseUrl}/private`, {
    headers: { "x-access-token": token },
  });
  assert.equal(accessHeader.status, 200);

  const forbidden = await fetch(`${baseUrl}/admin`, {
    headers: { "x-access-token": token },
  });
  assert.equal(forbidden.status, 403);
  const forbiddenBody = (await forbidden.json()) as { code: number };
  assert.equal(forbiddenBody.code, 30005);

  const adminToken = signAccessToken({ id: "u2", roles: ["admin"] });
  const allowed = await fetch(`${baseUrl}/admin`, {
    headers: { "x-access-token": adminToken },
  });
  assert.equal(allowed.status, 200);
});

test("verification code generator returns requested length", () => {
  const code = generateNumericCode(6);
  assert.match(code, /^\d{6}$/);
  assert.equal(generateNumericCode(4).length, 4);
});
