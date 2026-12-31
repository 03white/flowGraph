export interface SortItem {
  /** true 升序 | false 降序 */
  isAsc: boolean;
  /** 排序字段 */
  column: string;
}

/** 分页基础参数（参考 01start PageParam） */
export interface PageParam {
  pageNum: number;
  pageSize: number;
  sortItemList?: SortItem[];
}
