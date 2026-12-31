import { Router } from "express";
import { ResponseDTO } from "../../common/domain/response.dto.js";
import type { HealthQueryDTO } from "../domain/dto/health.dto.js";
import { getHealth } from "../service/health.service.js";

export function healthController(): Router {
  const router = Router();

  router.get("/", (req, res) => {
    const raw = req.query.detail;
    const query: HealthQueryDTO = {
      detail: raw === "1" || raw === "true",
    };
    res.json(ResponseDTO.ok(getHealth(query)));
  });

  return router;
}
