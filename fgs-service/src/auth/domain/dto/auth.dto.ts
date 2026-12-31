import { BadRequestError } from "../../../common/exception/business-exception.js";
import { isEmail } from "../../../common/util/validator.util.js";
import { AUTH_SCENE, isAuthScene, type AuthScene } from "../enums/auth-scene.enum.js";

export interface EmailCodeDTO {
  email: string;
  scene: AuthScene;
}

export interface LoginEmailDTO {
  email: string;
  code: string;
  scene: AuthScene;
}

export interface RefreshTokenDTO {
  refreshToken: string;
}

const MAX_EMAIL_LENGTH = 128;
const CODE_PATTERN = /^\d{6}$/;

function ensureObject(body: unknown): Record<string, unknown> {
  if (!body || typeof body !== "object" || Array.isArray(body)) {
    throw new BadRequestError("request body must be an object");
  }
  return body as Record<string, unknown>;
}

function parseEmail(value: unknown): string {
  if (value === undefined || value === null || value === "") {
    throw new BadRequestError("email is required", { field: "email" });
  }
  if (typeof value !== "string") {
    throw new BadRequestError("email must be a string", { field: "email" });
  }
  const email = value.trim().toLowerCase();
  if (email.length > MAX_EMAIL_LENGTH) {
    throw new BadRequestError(`email must be at most ${MAX_EMAIL_LENGTH} characters`, {
      field: "email",
    });
  }
  if (!isEmail(email)) {
    throw new BadRequestError("email format is invalid", { field: "email" });
  }
  return email;
}

function parseScene(value: unknown): AuthScene {
  if (value === undefined || value === null || value === "") {
    return AUTH_SCENE.LOGIN;
  }
  if (!isAuthScene(value)) {
    throw new BadRequestError("scene must be login", { field: "scene", value });
  }
  return value;
}

function parseCode(value: unknown): string {
  if (value === undefined || value === null || value === "") {
    throw new BadRequestError("code is required", { field: "code" });
  }
  if (typeof value !== "string") {
    throw new BadRequestError("code must be a string", { field: "code" });
  }
  const code = value.trim();
  if (!CODE_PATTERN.test(code)) {
    throw new BadRequestError("code must be 6 digits", { field: "code" });
  }
  return code;
}

function parseRefreshToken(value: unknown): string {
  if (value === undefined || value === null || value === "") {
    throw new BadRequestError("refreshToken is required", { field: "refreshToken" });
  }
  if (typeof value !== "string") {
    throw new BadRequestError("refreshToken must be a string", { field: "refreshToken" });
  }
  const token = value.trim();
  if (!token) {
    throw new BadRequestError("refreshToken is required", { field: "refreshToken" });
  }
  if (token.length > 4096) {
    throw new BadRequestError("refreshToken is too long", { field: "refreshToken" });
  }
  return token;
}

export function parseEmailCodeDTO(body: unknown): EmailCodeDTO {
  const input = ensureObject(body);
  return {
    email: parseEmail(input.email),
    scene: parseScene(input.scene),
  };
}

export function parseLoginEmailDTO(body: unknown): LoginEmailDTO {
  const input = ensureObject(body);
  return {
    email: parseEmail(input.email),
    code: parseCode(input.code),
    scene: parseScene(input.scene),
  };
}

export function parseRefreshTokenDTO(body: unknown): RefreshTokenDTO {
  const input = ensureObject(body);
  return { refreshToken: parseRefreshToken(input.refreshToken) };
}
