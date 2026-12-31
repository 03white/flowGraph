import assert from "node:assert/strict";
import type { AddressInfo } from "node:net";
import { after, before, test } from "node:test";
import type { Server } from "node:http";
import { createApp } from "../src/app.js";
import { loadConfig } from "../src/common/config/env.js";

interface ApiResponse<T> {
  code: number;
  level: string | null;
  ok: boolean;
  msg: string;
  data: T;
}

let server: Server;
let baseUrl: string;

before(async () => {
  const app = createApp(loadConfig({ NODE_ENV: "test", PORT: "0", API_PREFIX: "/api/v1" }));
  server = app.listen(0);
  await new Promise<void>((resolve) => server.once("listening", resolve));
  const { port } = server.address() as AddressInfo;
  baseUrl = `http://127.0.0.1:${port}/api/v1`;
});

after(async () => {
  await new Promise<void>((resolve, reject) => {
    server.close((err) => (err ? reject(err) : resolve()));
  });
});

test("sample CRUD lifecycle", async () => {
  // 初始分页
  const pageRes = await fetch(`${baseUrl}/sample/page?pageNum=1&pageSize=2`);
  assert.equal(pageRes.status, 200);
  const pageBody = (await pageRes.json()) as ApiResponse<{
    list: Array<{ id: string; sexLabel: string }>;
    total: number;
    pages: number;
    emptyFlag: boolean;
    pageNum: number;
    pageSize: number;
  }>;
  assert.equal(pageBody.code, 0);
  const page = pageBody.data;
  assert.equal(page.pageNum, 1);
  assert.equal(page.pageSize, 2);
  assert.equal(page.total, 3);
  assert.equal(page.pages, 2);
  assert.equal(page.emptyFlag, false);
  assert.equal(page.list.length, 2);
  assert.ok(page.list[0]?.sexLabel);

  // 条件查询
  const filterRes = await fetch(`${baseUrl}/sample/page?name=%E5%BC%A0`);
  const filteredBody = (await filterRes.json()) as ApiResponse<{
    list: Array<{ name: string }>;
    total: number;
  }>;
  assert.equal(filteredBody.data.total, 1);
  assert.equal(filteredBody.data.list[0]?.name, "张三");

  // 新增
  const createRes = await fetch(`${baseUrl}/sample`, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ name: "赵六", sex: "1", age: 30 }),
  });
  assert.equal(createRes.status, 201);
  const createdBody = (await createRes.json()) as ApiResponse<{
    id: string;
    name: string;
    sexLabel: string;
    age: number;
  }>;
  const created = createdBody.data;
  assert.equal(createdBody.code, 0);
  assert.equal(created.name, "赵六");
  assert.equal(created.sexLabel, "男");
  assert.equal(created.age, 30);
  assert.ok(created.id);

  // 详情
  const detailRes = await fetch(`${baseUrl}/sample/${created.id}`);
  assert.equal(detailRes.status, 200);
  const detailBody = (await detailRes.json()) as ApiResponse<{ name: string }>;
  assert.equal(detailBody.data.name, "赵六");

  // 更新
  const updateRes = await fetch(`${baseUrl}/sample/${created.id}`, {
    method: "PUT",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ age: 31 }),
  });
  assert.equal(updateRes.status, 200);
  const updatedBody = (await updateRes.json()) as ApiResponse<{ age: number; name: string }>;
  assert.equal(updatedBody.data.age, 31);
  assert.equal(updatedBody.data.name, "赵六");

  // 删除
  const deleteRes = await fetch(`${baseUrl}/sample/${created.id}`, { method: "DELETE" });
  assert.equal(deleteRes.status, 204);

  // 删除后查询 404
  const goneRes = await fetch(`${baseUrl}/sample/${created.id}`);
  assert.equal(goneRes.status, 404);
  const gone = (await goneRes.json()) as ApiResponse<{ requestId: string }>;
  assert.equal(gone.code, 30002);
  assert.equal(gone.ok, false);
  assert.ok(gone.data.requestId);
});

test("sample validation errors return 400", async () => {
  const res = await fetch(`${baseUrl}/sample`, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ name: "", sex: "9", age: -1 }),
  });
  assert.equal(res.status, 400);
  const body = (await res.json()) as ApiResponse<{ details?: { field?: string } }>;
  assert.equal(body.code, 30001);
  assert.equal(body.ok, false);
  assert.equal(body.msg, "name is required");

  const badPage = await fetch(`${baseUrl}/sample/page?pageSize=1000`);
  assert.equal(badPage.status, 400);
});

test("invalid JSON body returns unified 400 response", async () => {
  const res = await fetch(`${baseUrl}/sample`, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: "{invalid",
  });
  assert.equal(res.status, 400);
  const body = (await res.json()) as ApiResponse<unknown>;
  assert.equal(body.code, 30001);
  assert.equal(body.msg, "参数JSON格式错误");
});
