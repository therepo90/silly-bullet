import { inject, injectable } from 'inversify';
import type { Database } from '../db/database.ts';
import { TYPES } from '../types.ts';
import type {
  Account,
  AccountRepository,
  CodePurpose,
  CodeRepository,
  Device,
  Session,
  SessionRepository,
} from './auth.models.ts';

interface AccountRow {
  readonly id: string;
  readonly email: string;
  readonly password_hash: string | null;
  readonly verified: boolean;
}

interface SessionRow {
  readonly id: string;
  readonly email: string;
  readonly device_id: string;
  readonly device_name: string;
}

@injectable()
export class PostgresAccountRepository implements AccountRepository {
  public constructor(@inject(TYPES.Database) private readonly database: Database) {}

  public async find(email: string): Promise<Account | undefined> {
    const [row] = await this.database.query<AccountRow>(
      'select id, email, password_hash, verified_at is not null as verified from users where email = $1',
      [email],
    );
    return row && { id: row.id, email: row.email, passwordHash: row.password_hash, verified: row.verified };
  }

  public async saveUnverified(email: string, passwordHash: string): Promise<void> {
    await this.database.query(
      `insert into users (email, password_hash) values ($1, $2)
       on conflict (email) do update set password_hash = excluded.password_hash where users.verified_at is null`,
      [email, passwordHash],
    );
  }

  public async markVerified(userId: string): Promise<void> {
    await this.database.query('update users set verified_at = now() where id = $1', [userId]);
  }

  public async replacePassword(userId: string, passwordHash: string): Promise<void> {
    await this.database.query(
      `with signed_out as (delete from sessions where user_id = $1)
       update users set password_hash = $2, verified_at = coalesce(verified_at, now()) where id = $1`,
      [userId, passwordHash],
    );
  }
}

@injectable()
export class PostgresCodeRepository implements CodeRepository {
  public constructor(@inject(TYPES.Database) private readonly database: Database) {}

  public async save(
    userId: string,
    purpose: CodePurpose,
    codeHash: string,
    ttlMs: number,
    cooldownMs: number,
  ): Promise<boolean> {
    const saved = await this.database.query(
      `insert into email_codes (user_id, purpose, code_hash, expires_at)
       values ($1, $2, $3, now() + $4 * interval '1 millisecond')
       on conflict (user_id, purpose) do update
         set code_hash = excluded.code_hash, expires_at = excluded.expires_at, attempts = 0, created_at = now()
         where email_codes.created_at <= now() - $5 * interval '1 millisecond'
       returning user_id`,
      [userId, purpose, codeHash, ttlMs, cooldownMs],
    );
    return saved.length > 0;
  }

  public async attempt(userId: string, purpose: CodePurpose, maxAttempts: number): Promise<string | undefined> {
    const [row] = await this.database.query<{ code_hash: string }>(
      `update email_codes set attempts = attempts + 1
       where user_id = $1 and purpose = $2 and attempts < $3 and expires_at > now()
       returning code_hash`,
      [userId, purpose, maxAttempts],
    );
    return row?.code_hash;
  }

  public async consume(userId: string, purpose: CodePurpose, codeHash: string): Promise<boolean> {
    const removed = await this.database.query(
      'delete from email_codes where user_id = $1 and purpose = $2 and code_hash = $3 returning user_id',
      [userId, purpose, codeHash],
    );
    return removed.length > 0;
  }
}

@injectable()
export class PostgresSessionRepository implements SessionRepository {
  public constructor(@inject(TYPES.Database) private readonly database: Database) {}

  public async create(tokenHash: string, userId: string, device: Device): Promise<void> {
    await this.database.query(
      'insert into sessions (token_hash, user_id, device_id, device_name) values ($1, $2, $3, $4)',
      [tokenHash, userId, device.id, device.name],
    );
  }

  public async findActive(tokenHash: string, idleDays: number): Promise<Session | undefined> {
    const [row] = await this.database.query<SessionRow>(
      `update sessions set last_used_at = now()
       from users
       where users.id = sessions.user_id
         and sessions.token_hash = $1
         and sessions.last_used_at > now() - make_interval(days => $2)
       returning users.id, users.email, sessions.device_id, sessions.device_name`,
      [tokenHash, idleDays],
    );
    return row && { user: { id: row.id, email: row.email }, device: { id: row.device_id, name: row.device_name } };
  }

  public async remove(tokenHash: string): Promise<void> {
    await this.database.query('delete from sessions where token_hash = $1', [tokenHash]);
  }

  public async setPushToken(tokenHash: string, pushToken: string | null): Promise<void> {
    await this.database.query(
      `update sessions set push_token = case when token_hash = $1 then $2 end
       where token_hash = $1 or push_token = $2`,
      [tokenHash, pushToken],
    );
  }

  public async pushTokens(userId: string, exceptDeviceId: string): Promise<string[]> {
    const rows = await this.database.query<{ push_token: string }>(
      `select distinct push_token from sessions
       where user_id = $1 and device_id <> $2 and push_token is not null`,
      [userId, exceptDeviceId],
    );
    return rows.map((row) => row.push_token);
  }

  public async forgetPushToken(pushToken: string): Promise<void> {
    await this.database.query('update sessions set push_token = null where push_token = $1', [pushToken]);
  }
}
