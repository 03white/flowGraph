import { SERVICE_NAME, SERVICE_VERSION } from "../../common/constant/app.const.js";
import type { HealthQueryDTO } from "../domain/dto/health.dto.js";
import type { HealthVO } from "../domain/vo/health.vo.js";

export function getHealth(query: HealthQueryDTO = {}): HealthVO {
  const vo: HealthVO = {
    status: "ok",
    service: SERVICE_NAME,
    version: SERVICE_VERSION,
    timestamp: new Date().toISOString(),
  };

  if (query.detail) {
    vo.uptimeSeconds = Math.floor(process.uptime());
  }

  return vo;
}
