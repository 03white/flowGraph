export const SAMPLE_SEX = {
  UNKNOWN: "0",
  MALE: "1",
  FEMALE: "2",
} as const;

export type SampleSex = (typeof SAMPLE_SEX)[keyof typeof SAMPLE_SEX];

export const SAMPLE_SEX_LABELS: Record<SampleSex, string> = {
  [SAMPLE_SEX.UNKNOWN]: "未知",
  [SAMPLE_SEX.MALE]: "男",
  [SAMPLE_SEX.FEMALE]: "女",
};

export function isSampleSex(value: unknown): value is SampleSex {
  return typeof value === "string" && value in SAMPLE_SEX_LABELS;
}
