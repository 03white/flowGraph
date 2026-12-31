import { AsyncLocalStorage } from "node:async_hooks";

/** 请求级上下文（对应 Java 侧 ThreadLocal / RequestContextHolder） */
export interface RequestContextData {
  requestId: string;
  method?: string;
  path?: string;
  ip?: string;
  userAgent?: string;
  userId?: string;
  username?: string;
  roles?: string[];
}

const storage = new AsyncLocalStorage<RequestContextData>();

export function runWithRequestContext<T>(data: RequestContextData, handler: () => T): T {
  return storage.run({ ...data }, handler);
}

export function getRequestContext(): RequestContextData | undefined {
  return storage.getStore();
}

export function updateRequestContext(patch: Partial<RequestContextData>): void {
  const current = storage.getStore();
  if (!current) return;
  Object.assign(current, patch);
}

export function getRequestId(): string | undefined {
  return storage.getStore()?.requestId;
}

export function getRequestUserId(): string | undefined {
  return storage.getStore()?.userId;
}

export function setRequestUserId(userId: string): void {
  updateRequestContext({ userId });
}
