import type { SampleDO } from "../domain/do/sample.do.js";
import { SAMPLE_SEX } from "../domain/enums/sample-sex.enum.js";
import type { SampleQueryDTO } from "../domain/dto/sample.dto.js";

/**
 * 示例模块 DAO：当前使用内存数据演示分层。
 * 接入真实数据库时替换为 MySQL 等持久化实现，保持方法签名不变即可。
 */
const store = new Map<string, SampleDO>();

function seed(): void {
  if (store.size > 0) return;
  const now = new Date();
  const rows: SampleDO[] = [
    {
      id: "sample-1",
      name: "张三",
      sex: SAMPLE_SEX.MALE,
      age: 28,
      createBy: "system",
      createTime: now,
      updateBy: "system",
      updateTime: now,
    },
    {
      id: "sample-2",
      name: "李四",
      sex: SAMPLE_SEX.FEMALE,
      age: 25,
      createBy: "system",
      createTime: now,
      updateBy: "system",
      updateTime: now,
    },
    {
      id: "sample-3",
      name: "王五",
      sex: SAMPLE_SEX.UNKNOWN,
      age: 32,
      createBy: "system",
      createTime: now,
      updateBy: "system",
      updateTime: now,
    },
  ];
  for (const row of rows) {
    store.set(row.id, row);
  }
}

seed();

export const sampleDao = {
  findById(id: string): SampleDO | undefined {
    return store.get(id);
  },

  findPage(
    query: SampleQueryDTO,
  ): { list: SampleDO[]; total: number } {
    const keyword = query.name?.toLowerCase();
    const filtered = [...store.values()]
      .filter((item) => {
        if (keyword && !item.name.toLowerCase().includes(keyword)) return false;
        if (query.sex && item.sex !== query.sex) return false;
        return true;
      })
      .sort((a, b) => b.createTime.getTime() - a.createTime.getTime());

    const start = (query.pageNum - 1) * query.pageSize;
    return {
      list: filtered.slice(start, start + query.pageSize),
      total: filtered.length,
    };
  },

  insert(data: SampleDO): void {
    store.set(data.id, data);
  },

  update(data: SampleDO): void {
    store.set(data.id, data);
  },

  deleteById(id: string): boolean {
    return store.delete(id);
  },
};
