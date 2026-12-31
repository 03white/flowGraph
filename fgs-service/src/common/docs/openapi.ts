import { SERVICE_NAME, SERVICE_VERSION } from "../constant/app.const.js";

function responseSchema(dataSchema: unknown) {
  return {
    type: "object",
    properties: {
      code: { type: "integer", example: 0 },
      level: { type: "string", nullable: true, example: null },
      ok: { type: "boolean", example: true },
      msg: { type: "string", example: "success" },
      data: dataSchema,
    },
    required: ["code", "level", "ok", "msg", "data"],
  };
}

const errorResponseSchema = {
  type: "object",
  properties: {
    code: { type: "integer", example: 30001 },
    level: { type: "string", nullable: true, example: "user" },
    ok: { type: "boolean", example: false },
    msg: { type: "string", example: "参数错误" },
    data: {
      type: "object",
      nullable: true,
      properties: {
        requestId: { type: "string" },
        details: { type: "object", nullable: true },
      },
    },
  },
  required: ["code", "level", "ok", "msg", "data"],
};

function errorResponses(...codes: string[]) {
  return Object.fromEntries(
    codes.map((status) => [
      status,
      {
        description: "请求失败",
        content: {
          "application/json": {
            schema: { $ref: "#/components/schemas/ErrorResponse" },
          },
        },
      },
    ]),
  );
}

export function createOpenApiSpec(apiPrefix = "/api/v1"): Record<string, unknown> {
  const sampleBase = `${apiPrefix}/sample`;
  const okResponse = (description: string, dataSchema: unknown) => ({
    description,
    content: {
      "application/json": {
        schema: responseSchema(dataSchema),
      },
    },
  });

  return {
    openapi: "3.0.3",
    info: {
      title: "FGS Service API",
      version: SERVICE_VERSION,
      description: `${SERVICE_NAME} 后端接口文档（OpenAPI 3.0）`,
    },
    servers: [{ url: "/", description: "当前服务" }],
    tags: [
      { name: "health", description: "健康检查" },
      { name: "sample", description: "示例模块（CRUD）" },
      { name: "auth", description: "登录鉴权" },
    ],
    paths: {
      "/health": {
        get: {
          tags: ["health"],
          summary: "健康检查（不带 API 前缀）",
          parameters: [
            {
              name: "detail",
              in: "query",
              required: false,
              schema: { type: "boolean" },
              description: "为 true 时返回 uptimeSeconds",
            },
          ],
          responses: {
            "200": okResponse("服务正常", { $ref: "#/components/schemas/HealthVO" }),
          },
        },
      },
      [`${apiPrefix}/health`]: {
        get: {
          tags: ["health"],
          summary: "健康检查（带 API 前缀）",
          parameters: [
            {
              name: "detail",
              in: "query",
              required: false,
              schema: { type: "boolean" },
            },
          ],
          responses: {
            "200": okResponse("服务正常", { $ref: "#/components/schemas/HealthVO" }),
          },
        },
      },
      [`${sampleBase}/page`]: {
        get: {
          tags: ["sample"],
          summary: "分页查询",
          parameters: [
            {
              name: "pageNum",
              in: "query",
              required: false,
              schema: { type: "integer", minimum: 1, default: 1 },
            },
            {
              name: "pageSize",
              in: "query",
              required: false,
              schema: { type: "integer", minimum: 1, maximum: 100, default: 10 },
            },
            {
              name: "name",
              in: "query",
              required: false,
              schema: { type: "string", maxLength: 50 },
              description: "姓名模糊匹配",
            },
            {
              name: "sex",
              in: "query",
              required: false,
              schema: { type: "string", enum: ["0", "1", "2"] },
              description: "0 未知 / 1 男 / 2 女",
            },
          ],
          responses: {
            "200": okResponse("分页结果", { $ref: "#/components/schemas/SamplePageVO" }),
            ...errorResponses("400"),
          },
        },
      },
      [`${sampleBase}/{id}`]: {
        get: {
          tags: ["sample"],
          summary: "查询详情",
          parameters: [{ $ref: "#/components/parameters/IdPath" }],
          responses: {
            "200": okResponse("示例详情", { $ref: "#/components/schemas/SampleVO" }),
            ...errorResponses("404"),
          },
        },
        put: {
          tags: ["sample"],
          summary: "更新示例",
          parameters: [{ $ref: "#/components/parameters/IdPath" }],
          requestBody: {
            required: true,
            content: {
              "application/json": {
                schema: { $ref: "#/components/schemas/SampleUpdateDTO" },
              },
            },
          },
          responses: {
            "200": okResponse("更新后的示例", { $ref: "#/components/schemas/SampleVO" }),
            ...errorResponses("400", "404"),
          },
        },
        delete: {
          tags: ["sample"],
          summary: "删除示例",
          parameters: [{ $ref: "#/components/parameters/IdPath" }],
          responses: {
            "204": { description: "删除成功" },
            ...errorResponses("404"),
          },
        },
      },
      [sampleBase]: {
        post: {
          tags: ["sample"],
          summary: "新增示例",
          requestBody: {
            required: true,
            content: {
              "application/json": {
                schema: { $ref: "#/components/schemas/SampleCreateDTO" },
              },
            },
          },
          responses: {
            "201": okResponse("创建后的示例", { $ref: "#/components/schemas/SampleVO" }),
            ...errorResponses("400"),
          },
        },
      },
      [`${apiPrefix}/auth/email-code`]: {
        post: {
          tags: ["auth"],
          summary: "发送邮箱验证码",
          requestBody: {
            required: true,
            content: {
              "application/json": {
                schema: { $ref: "#/components/schemas/AuthEmailCodeDTO" },
              },
            },
          },
          responses: {
            "200": okResponse("验证码已发送", { $ref: "#/components/schemas/AuthEmailCodeVO" }),
            ...errorResponses("400", "429", "500"),
          },
        },
      },
      [`${apiPrefix}/auth/login/email`]: {
        post: {
          tags: ["auth"],
          summary: "邮箱验证码登录",
          description: "首次登录自动创建用户，返回 accessToken、refreshToken 与用户信息",
          requestBody: {
            required: true,
            content: {
              "application/json": {
                schema: { $ref: "#/components/schemas/AuthLoginEmailDTO" },
              },
            },
          },
          responses: {
            "200": okResponse("登录成功", { $ref: "#/components/schemas/AuthLoginVO" }),
            ...errorResponses("400", "403"),
          },
        },
      },
      [`${apiPrefix}/auth/refresh`]: {
        post: {
          tags: ["auth"],
          summary: "刷新令牌",
          requestBody: {
            required: true,
            content: {
              "application/json": {
                schema: { $ref: "#/components/schemas/AuthRefreshDTO" },
              },
            },
          },
          responses: {
            "200": okResponse("刷新成功", { $ref: "#/components/schemas/AuthTokenVO" }),
            ...errorResponses("400", "401", "403"),
          },
        },
      },
      [`${apiPrefix}/auth/me`]: {
        get: {
          tags: ["auth"],
          summary: "当前登录用户信息",
          security: [{ bearerAuth: [] }, { accessTokenHeader: [] }],
          responses: {
            "200": okResponse("当前用户信息", { $ref: "#/components/schemas/AuthUserVO" }),
            ...errorResponses("401", "403"),
          },
        },
      },
    },
        components: {
      securitySchemes: {
        bearerAuth: {
          type: "http",
          scheme: "bearer",
          bearerFormat: "JWT",
        },
        accessTokenHeader: {
          type: "apiKey",
          in: "header",
          name: "x-access-token",
        },
      },
      parameters: {
        IdPath: {
          name: "id",
          in: "path",
          required: true,
          schema: { type: "string" },
          description: "示例 id",
        },
      },
      schemas: {
        HealthVO: {
          type: "object",
          properties: {
            status: { type: "string", example: "ok" },
            service: { type: "string", example: SERVICE_NAME },
            version: { type: "string", example: SERVICE_VERSION },
            timestamp: { type: "string", format: "date-time" },
            uptimeSeconds: { type: "integer", example: 12 },
          },
          required: ["status", "service", "version", "timestamp"],
        },
        SampleVO: {
          type: "object",
          properties: {
            id: { type: "string", example: "sample-1" },
            name: { type: "string", example: "张三" },
            sex: { type: "string", enum: ["0", "1", "2"], example: "1" },
            sexLabel: { type: "string", example: "男" },
            age: { type: "integer", example: 28 },
            createBy: { type: "string", example: "system" },
            createTime: { type: "string", format: "date-time" },
            updateBy: { type: "string", example: "system" },
            updateTime: { type: "string", format: "date-time" },
          },
          required: [
            "id",
            "name",
            "sex",
            "sexLabel",
            "age",
            "createBy",
            "createTime",
            "updateBy",
            "updateTime",
          ],
        },
        SamplePageVO: {
          type: "object",
          properties: {
            pageNum: { type: "integer", example: 1 },
            pageSize: { type: "integer", example: 10 },
            total: { type: "integer", example: 3 },
            pages: { type: "integer", example: 1 },
            emptyFlag: { type: "boolean", example: false },
            list: {
              type: "array",
              items: { $ref: "#/components/schemas/SampleVO" },
            },
          },
          required: ["pageNum", "pageSize", "total", "pages", "emptyFlag", "list"],
        },
        SampleCreateDTO: {
          type: "object",
          properties: {
            name: { type: "string", maxLength: 50, example: "赵六" },
            sex: { type: "string", enum: ["0", "1", "2"], example: "1" },
            age: { type: "integer", minimum: 0, maximum: 150, example: 30 },
          },
          required: ["name", "sex", "age"],
        },
        SampleUpdateDTO: {
          type: "object",
          minProperties: 1,
          properties: {
            name: { type: "string", maxLength: 50 },
            sex: { type: "string", enum: ["0", "1", "2"] },
            age: { type: "integer", minimum: 0, maximum: 150 },
          },
        },
        AuthEmailCodeDTO: {
          type: "object",
          properties: {
            email: { type: "string", format: "email", maxLength: 128, example: "user@example.com" },
            scene: { type: "string", enum: ["login"], default: "login" },
          },
          required: ["email"],
        },
        AuthLoginEmailDTO: {
          type: "object",
          properties: {
            email: { type: "string", format: "email", maxLength: 128, example: "user@example.com" },
            code: { type: "string", pattern: "^\\d{6}$", example: "123456" },
            scene: { type: "string", enum: ["login"], default: "login" },
          },
          required: ["email", "code"],
        },
        AuthRefreshDTO: {
          type: "object",
          properties: {
            refreshToken: { type: "string", example: "eyJ..." },
          },
          required: ["refreshToken"],
        },
        AuthEmailCodeVO: {
          type: "object",
          properties: {
            email: { type: "string", example: "user@example.com" },
            expiresIn: { type: "integer", example: 300 },
            cooldownSeconds: { type: "integer", example: 60 },
            devCode: { type: "string", example: "123456" },
          },
          required: ["email", "expiresIn", "cooldownSeconds"],
        },
        AuthUserVO: {
          type: "object",
          properties: {
            id: { type: "string", example: "uuid" },
            email: { type: "string", example: "user@example.com" },
            nickname: { type: "string", example: "user" },
            roles: { type: "array", items: { type: "string" }, example: ["user"] },
            createdAt: { type: "string", format: "date-time" },
          },
          required: ["id", "email", "nickname", "roles", "createdAt"],
        },
        AuthTokenVO: {
          type: "object",
          properties: {
            accessToken: { type: "string", example: "eyJ..." },
            refreshToken: { type: "string", example: "eyJ..." },
            tokenType: { type: "string", enum: ["Bearer"], example: "Bearer" },
          },
          required: ["accessToken", "refreshToken", "tokenType"],
        },
        AuthLoginVO: {
          type: "object",
          properties: {
            accessToken: { type: "string", example: "eyJ..." },
            refreshToken: { type: "string", example: "eyJ..." },
            tokenType: { type: "string", enum: ["Bearer"], example: "Bearer" },
            expiresIn: { type: "string", example: "2h" },
            user: { $ref: "#/components/schemas/AuthUserVO" },
          },
          required: ["accessToken", "refreshToken", "tokenType", "expiresIn", "user"],
        },
        ErrorResponse: errorResponseSchema,
      },
    },
  };
}
