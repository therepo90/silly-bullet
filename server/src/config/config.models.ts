export interface MailerConfig {
  readonly url: string;
  readonly password: string;
  readonly timeoutMs: number;
}

export interface UploadApiConfig {
  /** Address the desktop app uploads to and downloads from. */
  readonly url: string;
  /** `clientId` claim upload-api accepts (its ALLOWED_CLIENT_ID). */
  readonly clientId: string;
  readonly jwtSecret: string;
  readonly tokenTtlSeconds: number;
  /** Files are cut into parts of this size, because upload-api refuses files over 50 MB. */
  readonly partBytes: number;
}

/** Of a Google service account that may send Firebase messages. */
export interface FirebaseConfig {
  readonly projectId: string;
  readonly clientEmail: string;
  readonly privateKey: string;
}

export interface ServerConfig {
  readonly port: number;
  /** Web pages that may call the API: the mobile app runs in a WebView, so it is one. */
  readonly corsOrigins: readonly string[];
  readonly databaseUrl: string;
  /** Created when missing; keeps our tables apart in a shared database. */
  readonly databaseSchema: string;
  /** Lower-case e-mails that may have an account; `*` lets everyone register. */
  readonly allowedEmails: readonly string[];
  readonly mailer: MailerConfig;
  readonly uploadApi: UploadApiConfig;
  /** Undefined: phones get no notifications. */
  readonly firebase: FirebaseConfig | undefined;
  readonly sessionIdleDays: number;
  readonly codeTtlMs: number;
  /** How long to wait before another code is sent to the same address. */
  readonly codeCooldownMs: number;
  /** Requests to /auth one address may make in the window. */
  readonly authRateLimit: number;
  readonly authRateWindowMs: number;
  readonly heartbeatMs: number;
}
