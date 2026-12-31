import nodemailer, { type Transporter } from "nodemailer";
import { loadConfig, type MailConfig } from "../config/env.js";
import { logger } from "../logger/logger.js";

const mailLogger = logger.child("mail");

export interface SendMailOptions {
  to: string | string[];
  subject: string;
  text?: string;
  html?: string;
}

export interface SendMailResult {
  messageId: string;
  accepted: string[];
  rejected: string[];
  /** SMTP 未启用时跳过发送 */
  skipped: boolean;
}

let transporter: Transporter | null = null;

function getTransporter(config: MailConfig): Transporter {
  if (!transporter) {
    transporter = nodemailer.createTransport({
      host: config.host,
      port: config.port,
      secure: config.secure,
      auth: config.user
        ? {
            user: config.user,
            pass: config.password,
          }
        : undefined,
    });
  }
  return transporter;
}

export async function sendMail(options: SendMailOptions): Promise<SendMailResult> {
  const config = loadConfig().mail;
  if (!config.enabled) {
    mailLogger.warn("mail disabled, message not sent", {
      to: options.to,
      subject: options.subject,
    });
    return {
      messageId: "disabled",
      accepted: [],
      rejected: [],
      skipped: true,
    };
  }

  const info = await getTransporter(config).sendMail({
    from: config.from,
    ...options,
  });
  const accepted = Array.isArray(info.accepted) ? info.accepted.map(String) : [];
  const rejected = Array.isArray(info.rejected) ? info.rejected.map(String) : [];
  return {
    messageId: String(info.messageId),
    accepted,
    rejected,
    skipped: false,
  };
}

export async function pingMail(): Promise<boolean> {
  const config = loadConfig().mail;
  if (!config.enabled) return false;
  try {
    await getTransporter(config).verify();
    return true;
  } catch (err) {
    mailLogger.warn("mail verify failed", {
      message: err instanceof Error ? err.message : String(err),
    });
    return false;
  }
}

export async function closeMail(): Promise<void> {
  if (!transporter) return;
  transporter.close();
  transporter = null;
}
