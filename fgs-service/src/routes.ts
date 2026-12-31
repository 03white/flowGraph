import { Router } from "express";
import { authController } from "./auth/controller/auth.controller.js";
import { healthController } from "./health/controller/health.controller.js";
import { sampleController } from "./sample/controller/sample.controller.js";

export function createApiRouter(): Router {
  const router = Router();

  router.use("/health", healthController());
  router.use("/sample", sampleController());
  router.use("/auth", authController());
  // 后续业务模块在此挂载，例如：
  // router.use("/documents", documentController());
  // router.use("/ai", aiController());

  return router;
}
