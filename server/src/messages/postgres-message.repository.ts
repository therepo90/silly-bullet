import { inject, injectable } from 'inversify';
import type { Database } from '../db/database.ts';
import { TYPES } from '../types.ts';
import { HISTORY_KIND } from './messages.models.ts';
import type {
  Attachment,
  Deletion,
  HistoryFilter,
  Message,
  MessageRepository,
  NewMessage,
  SavedMessage,
  StoredChange,
} from './messages.models.ts';

interface MessageRow {
  readonly id: string; // bigint arrives as text
  readonly revision: string;
  readonly client_id: string;
  readonly device_id: string;
  readonly device_name: string;
  readonly body: string;
  readonly attachment: Attachment | null;
  readonly created_at: Date;
  readonly edited_at: Date | null;
}

interface ChangeRow extends MessageRow {
  readonly deleted: boolean;
}

// Characters with a meaning in LIKE patterns
const LIKE_SPECIAL = /[\\%_]/g;

const COLUMNS = 'id, revision, client_id, device_id, device_name, body, attachment, created_at, edited_at';

@injectable()
export class PostgresMessageRepository implements MessageRepository {
  public constructor(@inject(TYPES.Database) private readonly database: Database) {}

  public async save(
    userId: string,
    device: { id: string; name: string },
    message: NewMessage,
  ): Promise<SavedMessage | undefined> {
    const [inserted] = await this.database.query<MessageRow>(
      `insert into messages (user_id, client_id, device_id, device_name, body, attachment)
       values ($1, $2, $3, $4, $5, $6)
       on conflict (user_id, client_id) do nothing
       returning ${COLUMNS}`,
      [
        userId,
        message.clientId,
        device.id,
        device.name,
        message.text,
        message.attachment === null ? null : JSON.stringify(message.attachment),
      ],
    );
    if (inserted !== undefined) return { message: PostgresMessageRepository.toMessage(inserted), created: true };

    const [existing] = await this.database.query<MessageRow>(
      `select ${COLUMNS} from messages where user_id = $1 and client_id = $2 and deleted_at is null`,
      [userId, message.clientId],
    );
    return existing && { message: PostgresMessageRepository.toMessage(existing), created: false };
  }

  public async edit(userId: string, id: number, text: string): Promise<Message | undefined> {
    const [edited] = await this.database.query<MessageRow>(
      `update messages set body = $3, edited_at = now(), revision = nextval('message_revisions')
       where user_id = $1 and id = $2 and deleted_at is null and ($3 <> '' or attachment is not null)
       returning ${COLUMNS}`,
      [userId, id, text],
    );
    return edited && PostgresMessageRepository.toMessage(edited);
  }

  public async remove(userId: string, id: number): Promise<Deletion | undefined> {
    // The row stays without its content, so that devices that are offline now learn about the deletion later.
    const [deleted] = await this.database.query<{ id: string; revision: string }>(
      `update messages set body = '', attachment = null, deleted_at = now(), revision = nextval('message_revisions')
       where user_id = $1 and id = $2 and deleted_at is null
       returning id, revision`,
      [userId, id],
    );
    return deleted && { id: Number(deleted.id), revision: Number(deleted.revision) };
  }

  public async latestRevision(userId: string): Promise<number> {
    const [row] = await this.database.query<{ revision: string | null }>(
      'select max(revision) as revision from messages where user_id = $1',
      [userId],
    );
    return Number(row?.revision ?? 0);
  }

  public async listBefore(userId: string, filter: HistoryFilter, limit: number): Promise<Message[]> {
    const pattern = filter.search === undefined ? null : `%${filter.search.replace(LIKE_SPECIAL, '\\$&')}%`;
    const rows = await this.database.query<MessageRow>(
      `select ${COLUMNS} from messages
       where user_id = $1
         and deleted_at is null
         and ($2::bigint is null or id < $2)
         and ($4::text is null or body ilike $4 or attachment->>'name' ilike $4)
         and (not $5 or attachment->>'mime' like 'image/%' or attachment->>'mime' like 'video/%')
       order by id desc limit $3`,
      [userId, filter.before ?? null, limit, pattern, filter.kind === HISTORY_KIND.Media],
    );
    return rows.map(PostgresMessageRepository.toMessage).reverse();
  }

  public async listAfter(userId: string, after: number, limit: number): Promise<Message[]> {
    const rows = await this.database.query<MessageRow>(
      `select ${COLUMNS} from messages
       where user_id = $1 and id > $2 and deleted_at is null order by id limit $3`,
      [userId, after, limit],
    );
    return rows.map(PostgresMessageRepository.toMessage);
  }

  public async listChanges(userId: string, since: number, limit: number): Promise<StoredChange[]> {
    const rows = await this.database.query<ChangeRow>(
      `select ${COLUMNS}, deleted_at is not null as deleted from messages
       where user_id = $1 and revision > $2 order by revision limit $3`,
      [userId, since, limit],
    );
    return rows.map((row) =>
      row.deleted
        ? { deletion: { id: Number(row.id), revision: Number(row.revision) } }
        : { message: PostgresMessageRepository.toMessage(row) },
    );
  }

  private static toMessage(row: MessageRow): Message {
    return {
      id: Number(row.id),
      revision: Number(row.revision),
      clientId: row.client_id,
      deviceId: row.device_id,
      deviceName: row.device_name,
      text: row.body,
      attachment: row.attachment,
      createdAt: row.created_at.toISOString(),
      editedAt: row.edited_at?.toISOString() ?? null,
    };
  }
}
