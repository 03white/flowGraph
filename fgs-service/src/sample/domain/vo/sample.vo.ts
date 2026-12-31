import type { SampleSex } from "../enums/sample-sex.enum.js";

/** 返回给前端的示例对象（VO） */
export interface SampleVO {
  id: string;
  name: string;
  sex: SampleSex;
  sexLabel: string;
  age: number;
  createBy: string;
  createTime: string;
  updateBy: string;
  updateTime: string;
}
