import assert from "node:assert/strict";
import { test } from "node:test";
import { SystemErrorCode, UserErrorCode } from "../src/common/code/error-code.js";
import { ResponseDTO } from "../src/common/domain/response.dto.js";
import { BadRequestError } from "../src/common/exception/business-exception.js";
import { buildPageResult, parsePageParam } from "../src/common/util/page.util.js";

test("ResponseDTO builds success and error envelopes", () => {
  const ok = ResponseDTO.ok({ id: 1 });
  assert.deepEqual({ ...ok }, {
    code: 0,
    level: null,
    ok: true,
    msg: "success",
    data: { id: 1 },
  });

  const err = ResponseDTO.error(UserErrorCode.PARAM_ERROR, "bad name");
  assert.equal(err.code, 30001);
  assert.equal(err.level, "user");
  assert.equal(err.ok, false);
  assert.equal(err.msg, "bad name");

  const sys = ResponseDTO.error(SystemErrorCode.SYSTEM_ERROR);
  assert.equal(sys.code, 10001);
  assert.equal(sys.level, "system");
});

test("AppException carries error code and default HTTP status", () => {
  const err = new BadRequestError("invalid", { field: "name" });
  assert.equal(err.errorCode.code, 30001);
  assert.equal(err.httpStatus, 400);
  assert.equal(err.message, "invalid");
  assert.deepEqual(err.details, { field: "name" });
});

test("page utilities parse params and build page result", () => {
  const param = parsePageParam({ pageNum: "2", pageSize: "5" });
  assert.deepEqual(param, { pageNum: 2, pageSize: 5 });

  const result = buildPageResult(["a", "b"], 12, param);
  assert.deepEqual(result, {
    pageNum: 2,
    pageSize: 5,
    total: 12,
    pages: 3,
    list: ["a", "b"],
    emptyFlag: false,
  });

  const empty = buildPageResult([], 0, { pageNum: 1, pageSize: 10 });
  assert.equal(empty.pages, 0);
  assert.equal(empty.emptyFlag, true);

  assert.throws(() => parsePageParam({ pageSize: "1000" }), BadRequestError);
  assert.throws(() => parsePageParam({ pageNum: "0" }), BadRequestError);
});
