import type { RequestHandler } from "express";
import { logger } from "../logger/logger.js";

const httpLogger = logger.child("http");

export function requestLogger(enabled = true): RequestHandler {
  return (req, res, next) => {
    if (!enabled) {
      next();
      return;
    }
    const start = process.hrtime.bigint();
    res.on("finish", () => {
      const durationMs = Number(process.hrtime.bigint() - start) / 1_000_000;
      const meta = {
        method: req.method,
        path: req.originalUrl,
        status: res.statusCode,
        durationMs: Math.round(durationMs * 100) / 100,
      };
      if (res.statusCode >= 500) {
        httpLogger.error("request completed", meta);
      } else if (res.statusCode >= 400) {
        httpLogger.warn("request completed", meta);
      } else {
        httpLogger.info("request completed", meta);
      }
    });
    next();
  };
}
