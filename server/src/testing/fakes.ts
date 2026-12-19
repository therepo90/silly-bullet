import { randomUUID } from 'node:crypto';
import type {
  Account,
  AccountRepository,
  CodePurpose,
  CodeRepository,
  Device,
  Session,
  SessionRepository,
} from '../auth/auth.models.ts';
import type { ServerConfig } from '../config/config.models.ts';
import type {
  Deletion,
  HistoryFilter,
  Message,
  MessageRepository,
  NewMessage,
  SavedMessage,
  StoredChange,
} from '../messages/messages.models.ts';
import { PUSH_RESULT } from '../push/push.models.ts';
import type { PushNotification, PushResult, PushSender } from '../push/push.models.ts';

/** Accounts and their sessions: replacing a password ends the sessions, so they live together. */
export class FakeAccountRepository implements AccountRepository, SessionRepository {
  private readonly accounts = new Map<string, Account>();
  private readonly sessions = new Map<string, Session>();
  private readonly phones = new Map<string, string>();

  public async find(email: string): Promise<Account | undefined> {
    return this.accounts.get(email);
  }

  public async saveUnverified(email: string, passwordHash: string): Promise<void> {
    const existing = this.accounts.get(email);
    if (existing?.verified) return;
    this.accounts.set(email, { id: existing?.id ?? randomUUID(), email, passwordHash, verified: false });
  }

  public async markVerified(userId: string): Promise<void> {
    this.change(userId, { verified: true });
  }

  public async replacePassword(userId: string, passwordHash: string): Promise<void> {
    this.change(userId, { passwordHash, verified: true });
    for (const [token, { user }] of this.sessions) if (user.id === userId) this.sessions.delete(token);
  }

  public async create(tokenHash: string, userId: string, device: Device): Promise<void> {
    this.sessions.set(tokenHash, { user: this.byId(userId), device });
  }

  public async findActive(tokenHash: string): Promise<Session | undefined> {
    return this.sessions.get(tokenHash);
  }

  public async remove(tokenHash: string): Promise<void> {
    this.sessions.delete(tokenHash);
    this.phones.delete(tokenHash);
  }

  public async setPushToken(tokenHash: string, pushToken: string | null): Promise<void> {
    if (pushToken !== null) await this.forgetPushToken(pushToken);
    if (pushToken === null) this.phones.delete(tokenHash);
    else this.phones.set(tokenHash, pushToken);
  }

  public async pushTokens(userId: string, exceptDeviceId: string): Promise<string[]> {
    return [...this.phones]
      .filter(([tokenHash]) => {
        const session = this.sessions.get(tokenHash);
        return session?.user.id === userId && session.device.id !== exceptDeviceId;
      })
      .map(([, pushToken]) => pushToken);
  }

  public async forgetPushToken(pushToken: string): Promise<void> {
    for (const [tokenHash, token] of this.phones) if (token === pushToken) this.phones.delete(tokenHash);
  }

  private byId(userId: string): Account {
    const account = [...this.accounts.values()].find(({ id }) => id === userId);
    if (account === undefined) throw new Error('Unknown user');
    return account;
  }

  private change(userId: string, changes: Partial<Account>): void {
    const account = this.byId(userId);
    this.accounts.set(account.email, { ...account, ...changes });
  }
}

interface StoredCode {
  readonly hash: string;
  readonly createdAt: number;
  readonly expiresAt: number;
  attempts: number;
}

export class FakeCodeRepository implements CodeRepository {
  private readonly codes = new Map<string, StoredCode>();

  public async save(userId: string, purpose: CodePurpose, hash: string, ttlMs: number, cooldownMs: number): Promise<boolean> {
    const now = Date.now();
    const previous = this.codes.get(userId + purpose);
    if (previous !== undefined && previous.createdAt > now - cooldownMs) return false;
    this.codes.set(userId + purpose, { hash, createdAt: now, expiresAt: now + ttlMs, attempts: 0 });
    return true;
  }

  public async attempt(userId: string, purpose: CodePurpose, maxAttempts: number): Promise<string | undefined> {
    const code = this.codes.get(userId + purpose);
    if (code === undefined || code.attempts >= maxAttempts || code.expiresAt <= Date.now()) return undefined;
    code.attempts += 1;
    return code.hash;
  }

  public async consume(userId: string, purpose: CodePurpose, hash: string): Promise<boolean> {
    return this.codes.get(userId + purpose)?.hash === hash && this.codes.delete(userId + purpose);
  }
}

export class FakeMessageRepository implements MessageRepository {
  private saved: { userId: string; message: Message; deleted: boolean }[] = [];
  private revision = 0;

  public async save(userId: string, device: Device, message: NewMessage): Promise<SavedMessage | undefined> {
    const existing = this.saved.find((entry) => entry.userId === userId && entry.message.clientId === message.clientId);
    if (existing !== undefined) return existing.deleted ? undefined : { message: existing.message, created: false };
    const created: Message = {
      ...message,
      id: this.saved.length + 1,
      revision: this.nextRevision(),
      deviceId: device.id,
      deviceName: device.name,
      createdAt: new Date().toISOString(),
      editedAt: null,
    };
    this.saved.push({ userId, message: created, deleted: false });
    return { message: created, created: true };
  }

  public async edit(userId: string, id: number, text: string): Promise<Message | undefined> {
    const message = this.of(userId).find((candidate) => candidate.id === id);
    if (message === undefined || (text === '' && message.attachment === null)) return undefined;
    const edited = { ...message, text, editedAt: new Date().toISOString(), revision: this.nextRevision() };
    this.replace(id, edited, false);
    return edited;
  }

  public async remove(userId: string, id: number): Promise<Deletion | undefined> {
    const message = this.of(userId).find((candidate) => candidate.id === id);
    if (message === undefined) return undefined;
    const revision = this.nextRevision();
    this.replace(id, { ...message, text: '', attachment: null, revision }, true);
    return { id, revision };
  }

  public async latestRevision(userId: string): Promise<number> {
    return Math.max(0, ...this.saved.filter((entry) => entry.userId === userId).map(({ message }) => message.revision));
  }

  public async listBefore(userId: string, { before, search, kind }: HistoryFilter, limit: number): Promise<Message[]> {
    const contains = (text: string): boolean => text.toLowerCase().includes((search ?? '').toLowerCase());
    return this.of(userId)
      .filter(({ id }) => before === undefined || id < before)
      .filter(({ text, attachment }) => contains(text) || contains(attachment?.name ?? ''))
      .filter(({ attachment }) => kind === undefined || /^(image|video)\//.test(attachment?.mime ?? ''))
      .slice(-limit);
  }

  public async listAfter(userId: string, after: number, limit: number): Promise<Message[]> {
    return this.of(userId)
      .filter(({ id }) => id > after)
      .slice(0, limit);
  }

  public async listChanges(userId: string, since: number, limit: number): Promise<StoredChange[]> {
    return this.saved
      .filter((entry) => entry.userId === userId && entry.message.revision > since)
      .sort((a, b) => a.message.revision - b.message.revision)
      .slice(0, limit)
      .map(({ message, deleted }) => (deleted ? { deletion: { id: message.id, revision: message.revision } } : { message }));
  }

  private nextRevision(): number {
    this.revision += 1;
    return this.revision;
  }

  private replace(id: number, message: Message, deleted: boolean): void {
    this.saved = this.saved.map((entry) => (entry.message.id === id ? { ...entry, message, deleted } : entry));
  }

  private of(userId: string): Message[] {
    return this.saved.filter((entry) => entry.userId === userId && !entry.deleted).map(({ message }) => message);
  }
}

/** Remembers what would have been sent; tokens in `gone` belong to uninstalled apps. */
export class FakePushSender implements PushSender {
  public readonly sent: (PushNotification & { readonly token: string })[] = [];
  public readonly gone = new Set<string>();

  public async send(token: string, notification: PushNotification): Promise<PushResult> {
    this.sent.push({ token, ...notification });
    return this.gone.has(token) ? PUSH_RESULT.Gone : PUSH_RESULT.Sent;
  }
}

export const testConfig = (overrides: Partial<ServerConfig> = {}): ServerConfig => ({
  port: 0,
  corsOrigins: ['https://localhost'],
  databaseUrl: 'postgres://unused',
  databaseSchema: 'silly_bullet',
  allowedEmails: ['alice@example.com', 'bob@example.com'],
  mailer: { url: 'http://localhost:1', password: 'mail-password', timeoutMs: 1000 },
  uploadApi: {
    url: 'http://files.test',
    clientId: 'sillybullet',
    jwtSecret: 'test-secret',
    tokenTtlSeconds: 60,
    partBytes: 1024,
  },
  firebase: { projectId: 'project', clientEmail: 'push@example.com', privateKey: 'key' },
  sessionIdleDays: 1,
  codeTtlMs: 60_000,
  codeCooldownMs: 0,
  authRateLimit: 1000,
  authRateWindowMs: 60_000,
  heartbeatMs: 10,
  ...overrides,
});
