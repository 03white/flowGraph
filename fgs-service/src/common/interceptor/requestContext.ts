import { randomUUID } from "node:crypto";
import type { RequestHandler } from "express";
import { REQUEST_HEADER } from "../constant/request.const.js";
import { runWithRequestContext } from "../context/request-context.js";

export const requestContext: RequestHandler = (req, res, next) => {
  const incoming = req.header(REQUEST_HEADER.REQUEST_ID)?.trim();
  const requestId = incoming || randomUUID();
  res.locals.requestId = requestId;
  res.setHeader(REQUEST_HEADER.REQUEST_ID, requestId);

  runWithRequestContext(
    {
      requestId,
      method: req.method,
      path: req.originalUrl,
      ip: req.ip,
      userAgent: req.header(REQUEST_HEADER.USER_AGENT),
    },
    () => next(),
  );
};

export function getRequestIdFromResponse(res: { locals: Record<string, unknown> }): string {
  return (res.locals.requestId as string | undefined) ?? "";
}
