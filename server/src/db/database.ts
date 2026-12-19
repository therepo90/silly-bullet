import { setTimeout as delay } from 'node:timers/promises';
import { inject, injectable } from 'inversify';
import pg from 'pg';
import type { ServerConfig } from '../config/config.models.ts';
import { TYPES } from '../types.ts';

const CONNECT_ATTEMPTS = 30;
const CONNECT_RETRY_MS = 1000;

// Idempotent: runs on every start. Later schema changes are added below as `alter table … if not exists`.
const SCHEMA = `
  create table if not exists users (
    id uuid primary key default gen_random_uuid(),
    email text not null unique,
    password_hash text,
    verified_at timestamptz,
    created_at timestamptz not null default now()
  );
  create table if not exists email_codes (
    user_id uuid not null references users (id) on delete cascade,
    purpose text not null,
    code_hash text not null,
    attempts integer not null default 0,
    expires_at timestamptz not null,
    created_at timestamptz not null default now(),
    primary key (user_id, purpose)
  );
  create table if not exists sessions (
    token_hash text primary key,
    user_id uuid not null references users (id) on delete cascade,
    device_id uuid not null,
    device_name text not null,
    created_at timestamptz not null default now(),
    last_used_at timestamptz not null default now()
  );
  create table if not exists messages (
    id bigint generated always as identity primary key,
    user_id uuid not null references users (id) on delete cascade,
    client_id uuid not null,
    device_id uuid not null,
    device_name text not null,
    body text not null,
    attachment jsonb,
    created_at timestamptz not null default now(),
    unique (user_id, client_id)
  );
  create index if not exists messages_user_id_id on messages (user_id, id);
  -- Editing and deleting (ADR 0007): existing messages get a revision each.
  create sequence if not exists message_revisions;
  alter table messages add column if not exists revision bigint not null default nextval('message_revisions');
  alter table messages add column if not exists edited_at timestamptz;
  alter table messages add column if not exists deleted_at timestamptz;
  create index if not exists messages_user_id_revision on messages (user_id, revision);
  alter table sessions add column if not exists push_token text;
`;

@injectable()
export class Database {
  private readonly pool: pg.Pool;

  public constructor(@inject(TYPES.Config) private readonly config: ServerConfig) {
    // A Pool connects on the first query, so nothing happens here yet. Every table lives in our own schema: the
    // database may be shared with projects that have a `users` table too (ADR 0005).
    this.pool = new pg.Pool({
      connectionString: config.databaseUrl,
      options: `-c search_path=${config.databaseSchema}`,
    });
    this.pool.on('error', (error) => console.error('postgres connection lost:', error.message));
  }

  public async start(): Promise<void> {
    for (let attempt = 1; ; attempt += 1) {
      try {
        await this.pool.query(`create schema if not exists ${pg.escapeIdentifier(this.config.databaseSchema)}`);
        await this.pool.query(SCHEMA);
        return;
      } catch (error) {
        if (attempt === CONNECT_ATTEMPTS) throw error;
        console.warn(`postgres not ready (attempt ${attempt}):`, error instanceof Error ? error.message : error);
        await delay(CONNECT_RETRY_MS);
      }
    }
  }

  public async query<Row extends pg.QueryResultRow>(sql: string, values: readonly unknown[] = []): Promise<Row[]> {
    const result = await this.pool.query<Row>(sql, [...values]);
    return result.rows;
  }

  public async stop(): Promise<void> {
    await this.pool.end();
  }
}
