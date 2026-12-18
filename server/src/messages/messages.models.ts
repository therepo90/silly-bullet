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
  readonly deviceId: string;
  readonly deviceName: string;
  readonly createdAt: string;
}

export interface MessagePartView extends AttachmentPart {
  readonly url: string;
}

/** A message as the API returns it: parts carry their download address. */
export interface MessageView extends Omit<Message, 'attachment'> {
  readonly attachment: (Omit<Attachment, 'parts'> & { readonly parts: readonly MessagePartView[] }) | null;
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
  /** Returns the existing message when this `clientId` was already saved. */
  save(userId: string, device: { id: string; name: string }, message: NewMessage): Promise<SavedMessage>;
  /** The newest messages older than `before`, oldest first. */
  listBefore(userId: string, filter: HistoryFilter, limit: number): Promise<Message[]>;
  /** The messages after `after`, oldest first. */
  listAfter(userId: string, after: number, limit: number): Promise<Message[]>;
}
