import { randomUUID } from "node:crypto";
import type { PageResult } from "../../common/domain/page.result.js";
import { NotFoundError } from "../../common/exception/business-exception.js";
import { buildPageResult } from "../../common/util/page.util.js";
import { sampleDao } from "../dao/sample.dao.js";
import type { SampleDO } from "../domain/do/sample.do.js";
import type {
  SampleCreateDTO,
  SampleQueryDTO,
  SampleUpdateDTO,
} from "../domain/dto/sample.dto.js";
import { SAMPLE_SEX_LABELS } from "../domain/enums/sample-sex.enum.js";
import type { SampleVO } from "../domain/vo/sample.vo.js";

const DEFAULT_OPERATOR = "anonymous";

function toVO(data: SampleDO): SampleVO {
  return {
    id: data.id,
    name: data.name,
    sex: data.sex,
    sexLabel: SAMPLE_SEX_LABELS[data.sex],
    age: data.age,
    createBy: data.createBy,
    createTime: data.createTime.toISOString(),
    updateBy: data.updateBy,
    updateTime: data.updateTime.toISOString(),
  };
}

export function getSampleById(id: string): SampleVO {
  const data = sampleDao.findById(id);
  if (!data) {
    throw new NotFoundError(`Sample not found: ${id}`);
  }
  return toVO(data);
}

export function getSamplePage(query: SampleQueryDTO): PageResult<SampleVO> {
  const { list, total } = sampleDao.findPage(query);
  return buildPageResult(list.map(toVO), total, query);
}

export function createSample(dto: SampleCreateDTO, operator = DEFAULT_OPERATOR): SampleVO {
  const now = new Date();
  const data: SampleDO = {
    id: randomUUID(),
    name: dto.name,
    sex: dto.sex,
    age: dto.age,
    createBy: operator,
    createTime: now,
    updateBy: operator,
    updateTime: now,
  };
  sampleDao.insert(data);
  return toVO(data);
}

export function updateSample(
  id: string,
  dto: SampleUpdateDTO,
  operator = DEFAULT_OPERATOR,
): SampleVO {
  const existing = sampleDao.findById(id);
  if (!existing) {
    throw new NotFoundError(`Sample not found: ${id}`);
  }
  const updated: SampleDO = {
    ...existing,
    ...(dto.name !== undefined ? { name: dto.name } : {}),
    ...(dto.sex !== undefined ? { sex: dto.sex } : {}),
    ...(dto.age !== undefined ? { age: dto.age } : {}),
    updateBy: operator,
    updateTime: new Date(),
  };
  sampleDao.update(updated);
  return toVO(updated);
}

export function deleteSample(id: string): void {
  const deleted = sampleDao.deleteById(id);
  if (!deleted) {
    throw new NotFoundError(`Sample not found: ${id}`);
  }
}
