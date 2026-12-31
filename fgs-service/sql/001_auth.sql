-- 001_auth.sql
-- 登录鉴权模块用户表，对应 doc/技术方案/登录鉴权模块/02-数据库设计.md

CREATE TABLE IF NOT EXISTS sys_user (
  id            VARCHAR(36)  NOT NULL COMMENT '用户 ID UUID',
  email         VARCHAR(128) NOT NULL COMMENT '邮箱 登录标识',
  nickname      VARCHAR(64)  NOT NULL COMMENT '昵称',
  password_hash VARCHAR(255) NULL COMMENT '密码哈希 预留账号密码登录',
  role          VARCHAR(32)  NOT NULL DEFAULT 'user' COMMENT '角色 user admin',
  status        TINYINT      NOT NULL DEFAULT 1 COMMENT '1 正常 0 禁用',
  created_at    DATETIME(3)  NOT NULL,
  updated_at    DATETIME(3)  NOT NULL,
  last_login_at DATETIME(3)  NULL COMMENT '最近登录时间',
  PRIMARY KEY (id),
  UNIQUE KEY uk_sys_user_email (email)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='系统用户表';
