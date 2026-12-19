import { inject, injectable } from 'inversify';
import type { Session } from '../auth/auth.models.ts';
import type { ServerConfig } from '../config/config.models.ts';
import { HTTP_STATUS, HttpError } from '../http/http.models.ts';
import type { PushService } from '../push/push-service.ts';
import { TYPES } from '../types.ts';
import type { ChangeListener, MessageHub } from './message-hub.ts';
import { CHANGE } from './messages.models.ts';
import type {
  Change,
  Deletion,
  HistoryFilter,
  HistoryPage,
  Message,
  MessageRepository,
  MessageView,
  NewMessage,
  StoredChange,
  StreamPosition,
} from './messages.models.ts';

const CATCH_UP_PAGE = 200;

@injectable()
export class MessageService {
  public constructor(
    @inject(TYPES.Config) private readonly config: ServerConfig,
    @inject(TYPES.MessageRepository) private readonly messages: MessageRepository,
    @inject(TYPES.MessageHub) private readonly hub: MessageHub,
    @inject(TYPES.PushService) private readonly push: PushService,
  ) {}

  public async send(session: Session, message: NewMessage): Promise<{ message: MessageView; created: boolean }> {
    const saved = await this.messages.save(session.user.id, session.device, message);
    if (saved === undefined) throw MessageService.gone();
    const view = this.toView(saved.message);
    if (saved.created) {
      this.hub.publish(session.user.id, { type: CHANGE.Message, message: view });
      this.push.announce(session, saved.message);
    }
    return { message: view, created: saved.created };
  }

  public async edit(session: Session, id: number, text: string): Promise<MessageView> {
    const edited = await this.messages.edit(session.user.id, id, text);
    if (edited === undefined) throw MessageService.gone();
    const view = this.toView(edited);
    this.hub.publish(session.user.id, { type: CHANGE.Message, message: view });
    return view;
  }

  public async remove(session: Session, id: number): Promise<Deletion> {
    const deletion = await this.messages.remove(session.user.id, id);
    if (deletion === undefined) throw MessageService.gone();
    this.hub.publish(session.user.id, { type: CHANGE.Deleted, deletion });
    return deletion;
  }

  public async history(session: Session, filter: HistoryFilter, limit: number): Promise<HistoryPage> {
    // Read first: a change made in between is then delivered again by the stream instead of being missed.
    const revision = await this.messages.latestRevision(session.user.id);
    const messages = await this.messages.listBefore(session.user.id, filter, limit);
    return { messages: messages.map((message) => this.toView(message)), revision };
  }

  /** Delivers everything that has changed since the position, then the changes as they come. */
  public async follow(
    session: Session,
    position: StreamPosition,
    deliver: ChangeListener,
    signal: AbortSignal,
  ): Promise<void> {
    if ('after' in position) return this.followNew(session, position.after, deliver, signal);
    const read = async (last: number): Promise<Change[]> =>
      (await this.messages.listChanges(session.user.id, last, CATCH_UP_PAGE)).map((change) => this.toChange(change));
    await this.catchUp(session, position.since, read, MessageService.revisionOf, deliver, signal);
  }

  /** For apps from before editing: new messages only, by id. They would show an edited one as new. */
  private async followNew(session: Session, after: number, deliver: ChangeListener, signal: AbortSignal): Promise<void> {
    let newest = after;
    const deliverNew: ChangeListener = (change) => {
      if (change.type !== CHANGE.Message || change.message.id <= newest) return;
      newest = change.message.id;
      deliver(change);
    };
    const read = async (last: number): Promise<Change[]> =>
      (await this.messages.listAfter(session.user.id, last, CATCH_UP_PAGE)).map((message) => this.toChange({ message }));
    const idOf = (change: Change): number => (change.type === CHANGE.Message ? change.message.id : 0);
    await this.catchUp(session, after, read, idOf, deliverNew, signal);
  }

  /**
   * Subscribes before reading the history, so nothing in between is lost; a change may then arrive twice and the app
   * ignores revisions it already has.
   */
  private async catchUp(
    session: Session,
    start: number,
    read: (last: number) => Promise<Change[]>,
    positionOf: (change: Change) => number,
    deliver: ChangeListener,
    signal: AbortSignal,
  ): Promise<void> {
    const arrivedMeanwhile: Change[] = [];
    let listener: ChangeListener = (change) => arrivedMeanwhile.push(change);
    const unsubscribe = this.hub.subscribe(session.user.id, (change) => listener(change));
    signal.addEventListener('abort', unsubscribe, { once: true });
    if (signal.aborted) return unsubscribe();

    try {
      let last = start;
      let page: Change[];
      do {
        page = await read(last);
        for (const change of page) deliver(change);
        const newest = page.at(-1);
        if (newest !== undefined) last = positionOf(newest);
      } while (page.length === CATCH_UP_PAGE && !signal.aborted);
      for (const change of arrivedMeanwhile) if (positionOf(change) > last) deliver(change);
      listener = deliver;
    } catch (error) {
      unsubscribe();
      throw error;
    }
  }

  private static revisionOf(change: Change): number {
    return change.type === CHANGE.Message ? change.message.revision : change.deletion.revision;
  }

  private static gone(): HttpError {
    return new HttpError(HTTP_STATUS.NotFound, 'This message no longer exists');
  }

  private toChange(change: StoredChange): Change {
    return 'deletion' in change
      ? { type: CHANGE.Deleted, deletion: change.deletion }
      : { type: CHANGE.Message, message: this.toView(change.message) };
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
