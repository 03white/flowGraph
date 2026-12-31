import { existsSync } from "node:fs";
import { loadEnvFile } from "node:process";
import { createApp } from "./app.js";
import { closeRedis } from "./common/cache/redis.js";
import { loadConfig } from "./common/config/env.js";
import { SERVICE_NAME, SERVICE_VERSION } from "./common/constant/app.const.js";
import { closeMysql } from "./common/database/mysql.js";
import { logger } from "./common/logger/logger.js";
import { closeMail } from "./common/mail/mailer.js";
import { closeMq } from "./common/mq/rabbitmq.js";

if (existsSync(".env")) {
  loadEnvFile();
}

const config = loadConfig();
const app = createApp(config);
const startupLogger = logger.child("bootstrap");

const server = app.listen(config.port, config.host, () => {
  startupLogger.info(`${SERVICE_NAME} v${SERVICE_VERSION} started`, {
    url: `http://${config.host}:${config.port}${config.apiPrefix}`,
    docs: `http://${config.host}:${config.port}/swagger/`,
    nodeEnv: config.nodeEnv,
  });
});

let shuttingDown = false;

function shutdown(signal: string): void {
  if (shuttingDown) return;
  shuttingDown = true;
  startupLogger.info(`received ${signal}, shutting down...`);
  server.close((err) => {
    void (async () => {
      try {
        await Promise.allSettled([closeMysql(), closeRedis(), closeMq(), closeMail()]);
        if (err) {
          startupLogger.error("shutdown failed", { message: err.message });
          process.exit(1);
        }
        process.exit(0);
      } catch (closeErr) {
        startupLogger.error("close resources failed", {
          message: closeErr instanceof Error ? closeErr.message : String(closeErr),
        });
        process.exit(1);
      }
    })();
  });
}

process.on("SIGINT", () => shutdown("SIGINT"));
process.on("SIGTERM", () => shutdown("SIGTERM"));
