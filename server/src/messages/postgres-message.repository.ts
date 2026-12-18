import { inject, injectable } from 'inversify';
import type { Database } from '../db/database.ts';
import { TYPES } from '../types.ts';
import { HISTORY_KIND } from './messages.models.ts';
import type { Attachment, HistoryFilter, Message, MessageRepository, NewMessage, SavedMessage } from './messages.models.ts';

interface MessageRow {
  readonly id: string; // bigint arrives as text
  readonly client_id: string;
  readonly device_id: string;
  readonly device_name: string;
  readonly body: string;
  readonly attachment: Attachment | null;
  readonly created_at: Date;
}

// Characters with a meaning in LIKE patterns
const LIKE_SPECIAL = /[\\%_]/g;

const COLUMNS = 'id, client_id, device_id, device_name, body, attachment, created_at';

@injectable()
export class PostgresMessageRepository implements MessageRepository {
  public constructor(@inject(TYPES.Database) private readonly database: Database) {}

  public async save(
    userId: string,
    device: { id: string; name: string },
    message: NewMessage,
  ): Promise<SavedMessage> {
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
      `select ${COLUMNS} from messages where user_id = $1 and client_id = $2`,
      [userId, message.clientId],
    );
    if (existing === undefined) throw new Error('Message was not saved');
    return { message: PostgresMessageRepository.toMessage(existing), created: false };
  }

  public async listBefore(userId: string, filter: HistoryFilter, limit: number): Promise<Message[]> {
    const pattern = filter.search === undefined ? null : `%${filter.search.replace(LIKE_SPECIAL, '\\$&')}%`;
    const rows = await this.database.query<MessageRow>(
      `select ${COLUMNS} from messages
       where user_id = $1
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
      `select ${COLUMNS} from messages where user_id = $1 and id > $2 order by id limit $3`,
      [userId, after, limit],
    );
    return rows.map(PostgresMessageRepository.toMessage);
  }

  private static toMessage(row: MessageRow): Message {
    return {
      id: Number(row.id),
      clientId: row.client_id,
      deviceId: row.device_id,
      deviceName: row.device_name,
      text: row.body,
      attachment: row.attachment,
      createdAt: row.created_at.toISOString(),
    };
  }
}
