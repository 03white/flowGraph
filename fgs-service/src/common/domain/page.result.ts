/** 分页返回对象（参考 01start PageResult） */
export interface PageResult<T> {
  pageNum: number;
  pageSize: number;
  total: number;
  pages: number;
  list: T[];
  emptyFlag: boolean;
}
