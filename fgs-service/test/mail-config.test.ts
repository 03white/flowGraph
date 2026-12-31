import assert from "node:assert/strict";
import { test } from "node:test";
import { loadConfig } from "../src/common/config/env.js";
import { sendMail } from "../src/common/mail/mailer.js";
import { isEmail } from "../src/common/util/validator.util.js";
import { closeMysql } from "../src/common/database/mysql.js";
import { closeRedis } from "../src/common/cache/redis.js";
import { closeMq } from "../src/common/mq/rabbitmq.js";

test("loadConfig parses middleware defaults and overrides", () => {
  const defaults = loadConfig({ NODE_ENV: "test" });
  assert.equal(defaults.mysql.port, 3306);
  assert.equal(defaults.mysql.database, "fgs");
  assert.equal(defaults.redis.port, 6379);
  assert.equal(defaults.redis.keyPrefix, "fgs:");
  assert.equal(defaults.mq.enabled, true);
  assert.equal(defaults.mq.exchange, "fgs.events");
  assert.equal(defaults.mail.enabled, false);
  assert.equal(defaults.auth.issuer, "fgs-service");

  const custom = loadConfig({
    NODE_ENV: "development",
    DB_HOST: "db.local",
    DB_PORT: "3307",
    DB_NAME: "flowgraph",
    REDIS_HOST: "redis.local",
    REDIS_PASSWORD: "secret",
    REDIS_DB: "2",
    MQ_ENABLED: "false",
    MAIL_ENABLED: "true",
    MAIL_HOST: "smtp.local",
    MAIL_PORT: "465",
    MAIL_SECURE: "true",
    JWT_SECRET: "custom-secret",
    JWT_ACCESS_EXPIRES_IN: "30m",
  });
  assert.equal(custom.mysql.host, "db.local");
  assert.equal(custom.mysql.port, 3307);
  assert.equal(custom.redis.password, "secret");
  assert.equal(custom.redis.db, 2);
  assert.equal(custom.mq.enabled, false);
  assert.equal(custom.mail.enabled, true);
  assert.equal(custom.mail.port, 465);
  assert.equal(custom.mail.secure, true);
  assert.equal(custom.auth.secret, "custom-secret");
  assert.equal(custom.auth.accessExpiresIn, "30m");
});

test("production requires JWT_SECRET", () => {
  assert.throws(() => loadConfig({ NODE_ENV: "production" }), /JWT_SECRET/);
  assert.doesNotThrow(() =>
    loadConfig({ NODE_ENV: "production", JWT_SECRET: "prod-secret" }),
  );
});

test("email validator", () => {
  assert.equal(isEmail("user@example.com"), true);
  assert.equal(isEmail("not-an-email"), false);
  assert.equal(isEmail(" a@b.c "), true);
});

test("disabled mail transport skips sending", async () => {
  const result = await sendMail({
    to: "user@example.com",
    subject: "Verification code",
    text: "123456",
  });
  assert.equal(result.skipped, true);
  assert.equal(result.messageId, "disabled");
});

test("closing unused middleware clients is safe", async () => {
  await closeMysql();
  await closeRedis();
  await closeMq();
});
