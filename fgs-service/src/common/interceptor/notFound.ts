import type { RequestHandler } from "express";
import { NotFoundError } from "../exception/business-exception.js";

export const notFound: RequestHandler = (req, _res, next) => {
  next(new NotFoundError(`Route not found: ${req.method} ${req.path}`));
};
