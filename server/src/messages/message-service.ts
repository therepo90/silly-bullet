import { inject, injectable } from 'inversify';
import type { Session } from '../auth/auth.models.ts';
import type { ServerConfig } from '../config/config.models.ts';
import { TYPES } from '../types.ts';
import type { MessageHub, MessageListener } from './message-hub.ts';
import type { HistoryFilter, Message, MessageRepository, MessageView, NewMessage, SavedMessage } from './messages.models.ts';

const CATCH_UP_PAGE = 200;

@injectable()
export class MessageService {
  public constructor(
    @inject(TYPES.Config) private readonly config: ServerConfig,
    @inject(TYPES.MessageRepository) private readonly messages: MessageRepository,
    @inject(TYPES.MessageHub) private readonly hub: MessageHub,
  ) {}

  public async send(session: Session, message: NewMessage): Promise<{ message: MessageView; created: boolean }> {
    const saved: SavedMessage = await this.messages.save(session.user.id, session.device, message);
    const view = this.toView(saved.message);
    if (saved.created) this.hub.publish(session.user.id, view);
    return { message: view, created: saved.created };
  }

  public async history(session: Session, filter: HistoryFilter, limit: number): Promise<MessageView[]> {
    const messages = await this.messages.listBefore(session.user.id, filter, limit);
    return messages.map((message) => this.toView(message));
  }

  /**
   * Delivers every message after `after`, then the new ones as they come.
   * Subscribes before reading the history, so nothing sent in between is lost; a message may then arrive twice
   * and the app ignores ids it already has.
   */
  public async follow(session: Session, after: number, deliver: MessageListener, signal: AbortSignal): Promise<void> {
    const arrivedMeanwhile: MessageView[] = [];
    let listener: MessageListener = (message) => arrivedMeanwhile.push(message);
    const unsubscribe = this.hub.subscribe(session.user.id, (message) => listener(message));
    signal.addEventListener('abort', unsubscribe, { once: true });
    if (signal.aborted) return unsubscribe();

    try {
      let last = after;
      let page: Message[];
      do {
        page = await this.messages.listAfter(session.user.id, last, CATCH_UP_PAGE);
        for (const message of page) deliver(this.toView(message));
        last = page.at(-1)?.id ?? last;
      } while (page.length === CATCH_UP_PAGE && !signal.aborted);
      for (const message of arrivedMeanwhile) if (message.id > last) deliver(message);
      listener = deliver;
    } catch (error) {
      unsubscribe();
      throw error;
    }
  }

  private toView(message: Message): MessageView {
    const { attachment } = message;
    if (attachment === null) return { ...message, attachment };
    const parts = attachment.parts.map((part) => ({
      ...part,
      url: `${this.config.uploadApi.url}/file/${encodeURIComponent(part.fileId)}`,
    }));
    return { ...message, attachment: { ...attachment, parts } };
  }
}
