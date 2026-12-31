export const AUTH_SCENE = {
  LOGIN: "login",
} as const;

export type AuthScene = (typeof AUTH_SCENE)[keyof typeof AUTH_SCENE];

export function isAuthScene(value: unknown): value is AuthScene {
  return value === AUTH_SCENE.LOGIN;
}
