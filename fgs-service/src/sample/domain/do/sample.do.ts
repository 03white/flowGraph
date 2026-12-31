import type { SampleSex } from "../enums/sample-sex.enum.js";

/** 对应示例表 sample 的数据对象（DO） */
export interface SampleDO {
  id: string;
  name: string;
  sex: SampleSex;
  age: number;
  createBy: string;
  createTime: Date;
  updateBy: string;
  updateTime: Date;
}
