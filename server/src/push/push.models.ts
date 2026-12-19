export interface PushNotification {
  readonly title: string;
  readonly body: string;
}

export const PUSH_RESULT = { Sent: 'sent', Gone: 'gone' } as const;
export type PushResult = (typeof PUSH_RESULT)[keyof typeof PUSH_RESULT];

export interface PushSender {
  /** `Gone`: the app was uninstalled or its token replaced. Rejects when sending failed for another reason. */
  send(pushToken: string, notification: PushNotification): Promise<PushResult>;
}
