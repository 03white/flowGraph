import { Router } from "express";
import { authenticate } from "../../common/auth/auth.middleware.js";
import { ResponseDTO } from "../../common/domain/response.dto.js";
import { UnauthorizedError } from "../../common/exception/business-exception.js";
import { asyncHandler } from "../../common/interceptor/asyncHandler.js";
import {
  parseEmailCodeDTO,
  parseLoginEmailDTO,
  parseRefreshTokenDTO,
} from "../domain/dto/auth.dto.js";
import {
  createDefaultAuthService,
  type AuthService,
} from "../service/auth.service.js";

let defaultService: AuthService | null = null;

function resolveDefaultService(): AuthService {
  if (!defaultService) {
    defaultService = createDefaultAuthService();
  }
  return defaultService;
}

export function authController(service?: AuthService): Router {
  const getService = (): AuthService => service ?? resolveDefaultService();
  const router = Router();

  router.post(
    "/email-code",
    asyncHandler(async (req, res) => {
      const dto = parseEmailCodeDTO(req.body);
      res.json(ResponseDTO.ok(await getService().sendEmailCode(dto)));
    }),
  );

  router.post(
    "/login/email",
    asyncHandler(async (req, res) => {
      const dto = parseLoginEmailDTO(req.body);
      res.json(ResponseDTO.ok(await getService().loginWithEmail(dto)));
    }),
  );

  router.post(
    "/refresh",
    asyncHandler(async (req, res) => {
      const dto = parseRefreshTokenDTO(req.body);
      res.json(ResponseDTO.ok(await getService().refreshToken(dto)));
    }),
  );

  router.get(
    "/me",
    authenticate,
    asyncHandler(async (req, res) => {
      const userId = req.auth?.userId;
      if (!userId) throw new UnauthorizedError();
      res.json(ResponseDTO.ok(await getService().getCurrentUser(userId)));
    }),
  );

  return router;
}
