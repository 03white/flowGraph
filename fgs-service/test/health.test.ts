import assert from "node:assert/strict";
import type { AddressInfo } from "node:net";
import { after, before, test } from "node:test";
import type { Server } from "node:http";
import { createApp } from "../src/app.js";
import { loadConfig } from "../src/common/config/env.js";

let server: Server;
let baseUrl: string;

before(async () => {
  const app = createApp(loadConfig({ NODE_ENV: "test", PORT: "0", API_PREFIX: "/api/v1" }));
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

test("GET /health returns ok", async () => {
  const res = await fetch(`${baseUrl}/health`);
  assert.equal(res.status, 200);
  const body = (await res.json()) as {
    code: number;
    ok: boolean;
    msg: string;
    data: { status: string; service: string };
  };
  assert.equal(body.code, 0);
  assert.equal(body.ok, true);
  assert.equal(body.msg, "success");
  assert.equal(body.data.status, "ok");
  assert.equal(body.data.service, "fgs-service");
  assert.ok(res.headers.get("x-request-id"));
});

test("GET /api/v1/health returns ok", async () => {
  const res = await fetch(`${baseUrl}/api/v1/health`);
  assert.equal(res.status, 200);
  const body = (await res.json()) as { code: number; data: { status: string } };
  assert.equal(body.code, 0);
  assert.equal(body.data.status, "ok");
});

test("GET /health?detail=true returns uptime", async () => {
  const res = await fetch(`${baseUrl}/health?detail=true`);
  assert.equal(res.status, 200);
  const body = (await res.json()) as { data: { uptimeSeconds?: number } };
  assert.equal(typeof body.data.uptimeSeconds, "number");
});

test("OpenAPI spec and Swagger UI are served", async () => {
  const specRes = await fetch(`${baseUrl}/api-docs.json`);
  assert.equal(specRes.status, 200);
  const spec = (await specRes.json()) as {
    openapi: string;
    paths: Record<string, unknown>;
  };
  assert.equal(spec.openapi, "3.0.3");
  assert.ok(spec.paths["/health"]);
  assert.ok(spec.paths["/api/v1/sample/page"]);
  assert.ok(spec.paths["/api/v1/sample/{id}"]);

  const uiRes = await fetch(`${baseUrl}/swagger/`);
  assert.equal(uiRes.status, 200);
  const html = await uiRes.text();
  assert.match(html, /swagger-ui/i);
});

test("unknown route returns structured 404", async () => {
  const res = await fetch(`${baseUrl}/api/v1/missing`);
  assert.equal(res.status, 404);
  const body = (await res.json()) as {
    code: number;
    ok: boolean;
    level: string;
    data: { requestId: string };
  };
  assert.equal(body.code, 30002);
  assert.equal(body.ok, false);
  assert.equal(body.level, "user");
  assert.ok(body.data.requestId);
});
