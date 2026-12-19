/** One piece of a file in upload-api. Parts joined in order are the original file. */
export interface AttachmentPart {
  readonly fileId: string;
  readonly size: number;
}

export interface Attachment {
  readonly name: string;
  readonly mime: string;
  readonly size: number;
  /** Of the whole original file; the app checks it after downloading. */
  readonly sha256: string;
  readonly parts: readonly AttachmentPart[];
}

export interface NewMessage {
  /** Chosen by the app, so that a retried send does not create a second message. */
  readonly clientId: string;
  readonly text: string;
  readonly attachment: Attachment | null;
}

export interface Message extends NewMessage {
  readonly id: number;
  /** Grows with every change of any message; devices ask for what is newer than the last one they have seen. */
  readonly revision: number;
  readonly deviceId: string;
  readonly deviceName: string;
  readonly createdAt: string;
  readonly editedAt: string | null;
}

export interface Deletion {
  readonly id: number;
  readonly revision: number;
}

export type StoredChange = { readonly message: Message } | { readonly deletion: Deletion };

export interface MessagePartView extends AttachmentPart {
  readonly url: string;
}

/** A message as the API returns it: parts carry their download address. */
export interface MessageView extends Omit<Message, 'attachment'> {
  readonly attachment: (Omit<Attachment, 'parts'> & { readonly parts: readonly MessagePartView[] }) | null;
}

export const CHANGE = { Message: 'message', Deleted: 'deleted' } as const;
/** A new or edited message, or a deletion. */
export type Change =
  | { readonly type: typeof CHANGE.Message; readonly message: MessageView }
  | { readonly type: typeof CHANGE.Deleted; readonly deletion: Deletion };

/** `since`: a revision; `after`: a message id, for apps from before editing. */
export type StreamPosition = { readonly since: number } | { readonly after: number };

export interface HistoryPage {
  readonly messages: readonly MessageView[];
  /** Where to start the event stream. */
  readonly revision: number;
}

export const HISTORY_KIND = { Media: 'media' } as const;
export type HistoryKind = (typeof HISTORY_KIND)[keyof typeof HISTORY_KIND];

export interface HistoryFilter {
  /** `media`: only photos and films. */
  readonly kind?: HistoryKind | undefined;
  readonly before?: number | undefined;
  /** Only messages whose text or file name contains this, in any letter case. */
  readonly search?: string | undefined;
}

export interface SavedMessage {
  readonly message: Message;
  readonly created: boolean;
}

export interface MessageRepository {
  /** Returns the existing message when this `clientId` was already saved, nothing when that one was deleted. */
  save(userId: string, device: { id: string; name: string }, message: NewMessage): Promise<SavedMessage | undefined>;
  /** Nothing when there is no such message of this user, or it would become empty. */
  edit(userId: string, id: number, text: string): Promise<Message | undefined>;
  remove(userId: string, id: number): Promise<Deletion | undefined>;
  latestRevision(userId: string): Promise<number>;
  /** Everything that changed after the revision, in the order of the changes. */
  listChanges(userId: string, since: number, limit: number): Promise<StoredChange[]>;
  /** The newest messages older than `before`, oldest first. */
  listBefore(userId: string, filter: HistoryFilter, limit: number): Promise<Message[]>;
  /** The messages after `after`, oldest first. */
  listAfter(userId: string, after: number, limit: number): Promise<Message[]>;
}
