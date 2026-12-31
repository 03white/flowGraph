# syntax=docker/dockerfile:1

# ========== 1. 构建阶段 ==========
FROM node:22-alpine AS builder
WORKDIR /app
ENV NODE_ENV=development

# 先安装依赖，利用构建缓存
COPY package.json package-lock.json ./
RUN npm ci

# 编译 TypeScript -> dist/
COPY tsconfig.json tsconfig.build.json ./
COPY src ./src
RUN npm run build

# ========== 2. 运行阶段 ==========
FROM node:22-alpine AS runtime
WORKDIR /app

ENV NODE_ENV=production
ENV HOST=0.0.0.0
ENV PORT=3000

# 只安装生产依赖
COPY package.json package-lock.json ./
RUN npm ci --omit=dev && npm cache clean --force

# 拷贝编译产物
COPY --from=builder /app/dist ./dist

# 使用内置非 root 用户运行
USER node

EXPOSE 3000

HEALTHCHECK --interval=30s --timeout=3s --start-period=10s --retries=3 \
  CMD node -e "fetch('http://127.0.0.1:' + (process.env.PORT || 3000) + '/health').then((r) => process.exit(r.ok ? 0 : 1)).catch(() => process.exit(1))"

CMD ["node", "dist/index.js"]
