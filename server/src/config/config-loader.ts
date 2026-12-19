import { z } from 'zod';
import type { ServerConfig } from './config.models.ts';

const LOCAL_HOSTS: readonly string[] = ['localhost', '127.0.0.1'];
export const ANY_EMAIL = '*';

const isHttpsOrLocal = (value: string): boolean => {
  const url = new URL(value);
  return url.protocol === 'https:' || LOCAL_HOSTS.includes(url.hostname);
};

const serviceUrl = z
  .url({ protocol: /^https?$/ })
  .refine(isHttpsOrLocal, 'must use https (http is allowed only for localhost)')
  .transform((value) => value.replace(/\/+$/, ''));

// Lower case only, so that the name means the same quoted and unquoted.
const SCHEMA_NAME = /^[a-z_][a-z0-9_]{0,62}$/;

const milliseconds = z.coerce.number().int().nonnegative();

const serviceAccount = z.object({
  project_id: z.string().min(1),
  client_email: z.string().min(1),
  private_key: z.string().min(1),
});

/** The service account's JSON file in base64: environment variables do not take its line breaks well. */
const firebaseAccount = z
  .string()
  .default('')
  .transform((value, context) => {
    if (value === '') return undefined;
    try {
      const account = serviceAccount.parse(JSON.parse(Buffer.from(value, 'base64').toString('utf8')));
      return { projectId: account.project_id, clientEmail: account.client_email, privateKey: account.private_key };
    } catch {
      // Without details: they could contain the key.
      context.addIssue({ code: 'custom', message: 'must be the JSON file of a service account, in base64' });
      return z.NEVER;
    }
  });

const environmentSchema = z.object({
  PORT: z.coerce.number().int().min(0).max(65535).default(4100),
  // Where Capacitor serves the mobile app from: Android and iOS.
  CORS_ORIGINS: z
    .string()
    .default('https://localhost,capacitor://localhost')
    .transform((value) =>
      value
        .split(',')
        .map((origin) => origin.trim())
        .filter((origin) => origin !== ''),
    ),
  DATABASE_URL: z.string().min(1),
  DATABASE_SCHEMA: z.string().regex(SCHEMA_NAME).default('silly_bullet'),
  ALLOWED_EMAILS: z
    .string()
    .transform((value) =>
      value
        .split(',')
        .map((email) => email.trim().toLowerCase())
        .filter((email) => email !== ''),
    )
    .refine((emails) => emails.length > 0, 'list at least one e-mail, or * for everyone'),
  MAILER_URL: serviceUrl,
  MAILER_PASSWORD: z.string().min(1),
  MAILER_TIMEOUT_MS: milliseconds.default(15_000),
  UPLOAD_API_URL: serviceUrl,
  UPLOAD_API_CLIENT_ID: z.string().min(1),
  UPLOAD_API_JWT_SECRET: z.string().min(1),
  UPLOAD_TOKEN_TTL_SECONDS: z.coerce.number().int().positive().default(3600),
  UPLOAD_PART_BYTES: z.coerce.number().int().min(1024).max(50_000_000).default(45_000_000),
  FIREBASE_SERVICE_ACCOUNT: firebaseAccount,
  SESSION_IDLE_DAYS: z.coerce.number().int().positive().default(180),
  CODE_TTL_MS: milliseconds.default(15 * 60_000),
  CODE_COOLDOWN_MS: milliseconds.default(60_000),
  AUTH_RATE_LIMIT: z.coerce.number().int().positive().default(30),
  AUTH_RATE_WINDOW_MS: milliseconds.default(15 * 60_000),
  HEARTBEAT_MS: z.coerce.number().int().positive().default(20_000),
});

/** The only place that reads the environment. */
export class ConfigLoader {
  public static load(environment: NodeJS.ProcessEnv): ServerConfig {
    const parsed = environmentSchema.safeParse(environment);
    if (!parsed.success) {
      throw new Error(`Invalid configuration:\n${z.prettifyError(parsed.error)}`);
    }
    const env = parsed.data;
    return Object.freeze({
      port: env.PORT,
      corsOrigins: Object.freeze(env.CORS_ORIGINS),
      databaseUrl: env.DATABASE_URL,
      databaseSchema: env.DATABASE_SCHEMA,
      allowedEmails: Object.freeze(env.ALLOWED_EMAILS),
      mailer: Object.freeze({
        url: env.MAILER_URL,
        password: env.MAILER_PASSWORD,
        timeoutMs: env.MAILER_TIMEOUT_MS,
      }),
      uploadApi: Object.freeze({
        url: env.UPLOAD_API_URL,
        clientId: env.UPLOAD_API_CLIENT_ID,
        jwtSecret: env.UPLOAD_API_JWT_SECRET,
        tokenTtlSeconds: env.UPLOAD_TOKEN_TTL_SECONDS,
        partBytes: env.UPLOAD_PART_BYTES,
      }),
      firebase: env.FIREBASE_SERVICE_ACCOUNT,
      sessionIdleDays: env.SESSION_IDLE_DAYS,
      codeTtlMs: env.CODE_TTL_MS,
      codeCooldownMs: env.CODE_COOLDOWN_MS,
      authRateLimit: env.AUTH_RATE_LIMIT,
      authRateWindowMs: env.AUTH_RATE_WINDOW_MS,
      heartbeatMs: env.HEARTBEAT_MS,
    });
  }
}
