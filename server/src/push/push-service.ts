import { inject, injectable } from 'inversify';
import type { Session, SessionRepository } from '../auth/auth.models.ts';
import type { ServerConfig } from '../config/config.models.ts';
import type { Message } from '../messages/messages.models.ts';
import { TYPES } from '../types.ts';
import { PUSH_RESULT } from './push.models.ts';
import type { PushSender } from './push.models.ts';

const MAX_BODY_LENGTH = 200;

/** Notifies the phones of a user whose app may be closed (ADR 0008). Does nothing without a Firebase account. */
@injectable()
export class PushService {
  public constructor(
    @inject(TYPES.Config) private readonly config: ServerConfig,
    @inject(TYPES.SessionRepository) private readonly sessions: SessionRepository,
    @inject(TYPES.PushSender) private readonly sender: PushSender,
  ) {}

  /** Returns at once: sending a message neither waits for Google nor fails with it. */
  public announce(session: Session, message: Message): void {
    if (this.config.firebase === undefined) return;
    void this.notify(session, message).catch((error: unknown) => {
      console.error('push failed:', error instanceof Error ? error.message : error);
    });
  }

  private async notify({ user, device }: Session, message: Message): Promise<void> {
    const text = message.text.trim() === '' ? (message.attachment?.name ?? '') : message.text;
    const notification = { title: device.name, body: text.slice(0, MAX_BODY_LENGTH) };
    const tokens = await this.sessions.pushTokens(user.id, device.id);
    const results = await Promise.allSettled(
      tokens.map(async (token) => {
        if ((await this.sender.send(token, notification)) === PUSH_RESULT.Gone) await this.sessions.forgetPushToken(token);
      }),
    );
    for (const result of results) if (result.status === 'rejected') throw result.reason;
  }
}
