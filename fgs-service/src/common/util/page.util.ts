import { PAGINATION_CONST } from "../constant/request.const.js";
import type { PageParam } from "../domain/page.param.js";
import type { PageResult } from "../domain/page.result.js";
import { BadRequestError } from "../exception/business-exception.js";

export interface ParsePageOptions {
  defaultPageNum?: number;
  defaultPageSize?: number;
  maxPageSize?: number;
}

function parsePositiveInt(value: unknown, field: string, fallback?: number): number {
  if (value === undefined || value === null || value === "") {
    if (fallback !== undefined) return fallback;
    throw new BadRequestError(`${field} is required`, { field });
  }
  const num = Number(value);
  if (!Number.isInteger(num) || num <= 0) {
    throw new BadRequestError(`${field} must be a positive integer`, { field, value });
  }
  return num;
}

export function parsePageParam(
  query: Record<string, unknown>,
  options: ParsePageOptions = {},
): PageParam {
  const defaultPageNum = options.defaultPageNum ?? PAGINATION_CONST.DEFAULT_PAGE_NUM;
  const defaultPageSize = options.defaultPageSize ?? PAGINATION_CONST.DEFAULT_PAGE_SIZE;
  const maxPageSize = options.maxPageSize ?? PAGINATION_CONST.MAX_PAGE_SIZE;

  const pageNum = parsePositiveInt(query.pageNum, "pageNum", defaultPageNum);
  const pageSize = parsePositiveInt(query.pageSize, "pageSize", defaultPageSize);
  if (pageSize > maxPageSize) {
    throw new BadRequestError(`pageSize must be at most ${maxPageSize}`, {
      field: "pageSize",
    });
  }
  return { pageNum, pageSize };
}

export function buildPageResult<T>(
  list: T[],
  total: number,
  param: Pick<PageParam, "pageNum" | "pageSize">,
): PageResult<T> {
  const pages = total === 0 ? 0 : Math.ceil(total / param.pageSize);
  return {
    pageNum: param.pageNum,
    pageSize: param.pageSize,
    total,
    pages,
    list,
    emptyFlag: list.length === 0,
  };
}
