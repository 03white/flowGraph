import express, { type Express } from "express";
import swaggerUi from "swagger-ui-express";
import { loadConfig, type AppConfig } from "./common/config/env.js";
import { createOpenApiSpec } from "./common/docs/openapi.js";
import { cors } from "./common/interceptor/cors.js";
import { errorHandler } from "./common/interceptor/errorHandler.js";
import { notFound } from "./common/interceptor/notFound.js";
import { requestContext } from "./common/interceptor/requestContext.js";
import { requestLogger } from "./common/interceptor/requestLogger.js";
import { healthController } from "./health/controller/health.controller.js";
import { createApiRouter } from "./routes.js";

export function createApp(config: AppConfig = loadConfig()): Express {
  const app = express();
  const apiPrefix = config.apiPrefix || "/api/v1";
  const openApiSpec = createOpenApiSpec(apiPrefix);

  app.disable("x-powered-by");
  app.use(requestContext);
  app.use(requestLogger(config.nodeEnv !== "test"));
  app.use(cors(config.corsOrigin));
  app.use(express.json({ limit: config.bodyLimit }));

  // Swagger / OpenAPI 文档
  app.get("/api-docs.json", (_req, res) => {
    res.json(openApiSpec);
  });
  app.use(
    "/swagger",
    swaggerUi.serve,
    swaggerUi.setup(openApiSpec, {
      customSiteTitle: "FGS Service API Docs",
    }),
  );

  // 探活接口不挂 API 前缀，便于负载均衡/容器健康检查直接访问
  app.use("/health", healthController());
  app.use(apiPrefix, createApiRouter());

  app.use(notFound);
  app.use(errorHandler);

  return app;
}
