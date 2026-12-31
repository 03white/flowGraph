export const REQUEST_HEADER = {
  REQUEST_ID: "x-request-id",
  ACCESS_TOKEN: "x-access-token",
  USER_AGENT: "user-agent",
} as const;

export const PAGINATION_CONST = {
  DEFAULT_PAGE_NUM: 1,
  DEFAULT_PAGE_SIZE: 10,
  MAX_PAGE_SIZE: 100,
  MAX_SORT_ITEMS: 10,
} as const;
