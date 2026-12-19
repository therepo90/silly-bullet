import { injectable } from 'inversify';
import type { Change } from './messages.models.ts';

export type ChangeListener = (change: Change) => void;

/** Tells the connected devices of a user what has changed. In-process: the server runs as one instance. */
@injectable()
export class MessageHub {
  private readonly listeners = new Map<string, Set<ChangeListener>>();

  /** Returns the function that unsubscribes. */
  public subscribe(userId: string, listener: ChangeListener): () => void {
    const listeners = this.listeners.get(userId) ?? new Set();
    listeners.add(listener);
    this.listeners.set(userId, listeners);
    return () => {
      listeners.delete(listener);
      if (listeners.size === 0 && this.listeners.get(userId) === listeners) this.listeners.delete(userId);
    };
  }

  public publish(userId: string, change: Change): void {
    for (const listener of this.listeners.get(userId) ?? []) listener(change);
  }
}
