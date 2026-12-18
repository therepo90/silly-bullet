import { injectable } from 'inversify';
import type { MessageView } from './messages.models.ts';

export type MessageListener = (message: MessageView) => void;

/** Tells the connected devices of a user about new messages. In-process: the server runs as one instance. */
@injectable()
export class MessageHub {
  private readonly listeners = new Map<string, Set<MessageListener>>();

  /** Returns the function that unsubscribes. */
  public subscribe(userId: string, listener: MessageListener): () => void {
    const listeners = this.listeners.get(userId) ?? new Set();
    listeners.add(listener);
    this.listeners.set(userId, listeners);
    return () => {
      listeners.delete(listener);
      if (listeners.size === 0 && this.listeners.get(userId) === listeners) this.listeners.delete(userId);
    };
  }

  public publish(userId: string, message: MessageView): void {
    for (const listener of this.listeners.get(userId) ?? []) listener(message);
  }
}
