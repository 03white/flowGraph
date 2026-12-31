export interface HealthVO {
  status: "ok";
  service: string;
  version: string;
  timestamp: string;
  uptimeSeconds?: number;
}
