import { BadRequestError } from "../../../common/exception/business-exception.js";
import type { PageParam } from "../../../common/domain/page.param.js";
import { parsePageParam } from "../../../common/util/page.util.js";
import { isSampleSex, type SampleSex } from "../enums/sample-sex.enum.js";

export interface SampleQueryDTO extends PageParam {
  name?: string;
  sex?: SampleSex;
}

export interface SampleCreateDTO {
  name: string;
  sex: SampleSex;
  age: number;
}

export interface SampleUpdateDTO {
  name?: string;
  sex?: SampleSex;
  age?: number;
}

const MAX_NAME_LENGTH = 50;

function parseName(value: unknown, required: boolean): string | undefined {
  if (value === undefined || value === null || value === "") {
    if (required) {
      throw new BadRequestError("name is required", { field: "name" });
    }
    return undefined;
  }
  if (typeof value !== "string" || !value.trim()) {
    throw new BadRequestError("name must be a non-empty string", { field: "name" });
  }
  const name = value.trim();
  if (name.length > MAX_NAME_LENGTH) {
    throw new BadRequestError(`name must be at most ${MAX_NAME_LENGTH} characters`, {
      field: "name",
    });
  }
  return name;
}

function parseSex(value: unknown, required: boolean): SampleSex | undefined {
  if (value === undefined || value === null || value === "") {
    if (required) {
      throw new BadRequestError("sex is required", { field: "sex" });
    }
    return undefined;
  }
  if (!isSampleSex(value)) {
    throw new BadRequestError("sex must be one of 0 (未知), 1 (男), 2 (女)", {
      field: "sex",
      value,
    });
  }
  return value;
}

function parseAge(value: unknown, required: boolean): number | undefined {
  if (value === undefined || value === null || value === "") {
    if (required) {
      throw new BadRequestError("age is required", { field: "age" });
    }
    return undefined;
  }
  const age = Number(value);
  if (!Number.isInteger(age) || age < 0 || age > 150) {
    throw new BadRequestError("age must be an integer between 0 and 150", {
      field: "age",
      value,
    });
  }
  return age;
}

export function parseSampleQueryDTO(query: Record<string, unknown>): SampleQueryDTO {
  const page = parsePageParam(query);
  const name = parseName(query.name, false);
  const sex = parseSex(query.sex, false);
  return {
    ...page,
    ...(name !== undefined ? { name } : {}),
    ...(sex !== undefined ? { sex } : {}),
  };
}

export function parseSampleCreateDTO(body: unknown): SampleCreateDTO {
  if (!body || typeof body !== "object" || Array.isArray(body)) {
    throw new BadRequestError("request body must be an object");
  }
  const input = body as Record<string, unknown>;
  const name = parseName(input.name, true) as string;
  const sex = parseSex(input.sex, true) as SampleSex;
  const age = parseAge(input.age, true) as number;
  return { name, sex, age };
}

export function parseSampleUpdateDTO(body: unknown): SampleUpdateDTO {
  if (!body || typeof body !== "object" || Array.isArray(body)) {
    throw new BadRequestError("request body must be an object");
  }
  const input = body as Record<string, unknown>;
  const name = parseName(input.name, false);
  const sex = parseSex(input.sex, false);
  const age = parseAge(input.age, false);
  if (name === undefined && sex === undefined && age === undefined) {
    throw new BadRequestError("at least one of name, sex, age is required");
  }
  return {
    ...(name !== undefined ? { name } : {}),
    ...(sex !== undefined ? { sex } : {}),
    ...(age !== undefined ? { age } : {}),
  };
}
