export interface User {
  readonly id: string;
  readonly email: string;
}

export interface Account extends User {
  /** Null for an account that never got a password. */
  readonly passwordHash: string | null;
  readonly verified: boolean;
}

export interface Device {
  readonly id: string;
  readonly name: string;
}

export interface Session {
  readonly user: User;
  readonly device: Device;
}

export const CODE_PURPOSE = {
  VerifyEmail: 'verify_email',
  ResetPassword: 'reset_password',
} as const;
export type CodePurpose = (typeof CODE_PURPOSE)[keyof typeof CODE_PURPOSE];

/** Told to the app next to the message, so it can show the right step. */
export const AUTH_ERROR = {
  EmailNotVerified: 'email_not_verified',
} as const;

export interface AccountRepository {
  find(email: string): Promise<Account | undefined>;
  /** Creates an unverified account, or replaces the password of one that is still unverified. */
  saveUnverified(email: string, passwordHash: string): Promise<void>;
  markVerified(userId: string): Promise<void>;
  /** Also marks the e-mail verified and signs every device out. */
  replacePassword(userId: string, passwordHash: string): Promise<void>;
}

export interface CodeRepository {
  /** Replaces the previous code. False, and nothing saved, when that one is younger than the cooldown. */
  save(userId: string, purpose: CodePurpose, codeHash: string, ttlMs: number, cooldownMs: number): Promise<boolean>;
  /** Counts an attempt and returns the hash to compare with; nothing when expired or out of attempts. */
  attempt(userId: string, purpose: CodePurpose, maxAttempts: number): Promise<string | undefined>;
  /** False when somebody else has just used it. */
  consume(userId: string, purpose: CodePurpose, codeHash: string): Promise<boolean>;
}

export interface SessionRepository {
  create(tokenHash: string, userId: string, device: Device): Promise<void>;
  /** Also marks the session as used; returns undefined when it is unknown or idle for too long. */
  findActive(tokenHash: string, idleDays: number): Promise<Session | undefined>;
  remove(tokenHash: string): Promise<void>;
  /** Takes the push token away from any other session: a phone belongs to whoever signed in last. */
  setPushToken(tokenHash: string, pushToken: string | null): Promise<void>;
  /** Of the user's phones, except the device that sends. */
  pushTokens(userId: string, exceptDeviceId: string): Promise<string[]>;
  forgetPushToken(pushToken: string): Promise<void>;
}
