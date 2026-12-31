import { Router } from "express";
import { ResponseDTO } from "../../common/domain/response.dto.js";
import {
  parseSampleCreateDTO,
  parseSampleQueryDTO,
  parseSampleUpdateDTO,
} from "../domain/dto/sample.dto.js";
import {
  createSample,
  deleteSample,
  getSampleById,
  getSamplePage,
  updateSample,
} from "../service/sample.service.js";

export function sampleController(): Router {
  const router = Router();

  // 分页查询：GET /sample/page?pageNum=1&pageSize=10&name=&sex=
  router.get("/page", (req, res) => {
    const query = parseSampleQueryDTO(req.query as Record<string, unknown>);
    res.json(ResponseDTO.ok(getSamplePage(query)));
  });

  // 详情：GET /sample/:id
  router.get("/:id", (req, res) => {
    res.json(ResponseDTO.ok(getSampleById(req.params.id)));
  });

  // 新增：POST /sample
  router.post("/", (req, res) => {
    const dto = parseSampleCreateDTO(req.body);
    res.status(201).json(ResponseDTO.ok(createSample(dto)));
  });

  // 更新：PUT /sample/:id
  router.put("/:id", (req, res) => {
    const dto = parseSampleUpdateDTO(req.body);
    res.json(ResponseDTO.ok(updateSample(req.params.id, dto)));
  });

  // 删除：DELETE /sample/:id
  router.delete("/:id", (req, res) => {
    deleteSample(req.params.id);
    res.status(204).end();
  });

  return router;
}
