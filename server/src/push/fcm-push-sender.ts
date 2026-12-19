import { JWT } from 'google-auth-library';
import got from 'got';
import { inject, injectable } from 'inversify';
import type { ServerConfig } from '../config/config.models.ts';
import { TYPES } from '../types.ts';
import { PUSH_RESULT } from './push.models.ts';
import type { PushNotification, PushResult, PushSender } from './push.models.ts';

const SCOPE = 'https://www.googleapis.com/auth/firebase.messaging';
const TIMEOUT_MS = 10_000;
/** The channel the mobile app creates. */
const ANDROID_CHANNEL = 'messages';
const NOT_FOUND = 404;

/** Firebase Cloud Messaging, HTTP v1. */
@injectable()
export class FcmPushSender implements PushSender {
  private auth: JWT | undefined;

  public constructor(@inject(TYPES.Config) private readonly config: ServerConfig) {}

  public async send(pushToken: string, notification: PushNotification): Promise<PushResult> {
    const { firebase } = this.config;
    if (firebase === undefined) throw new Error('Firebase is not configured');
    this.auth ??= new JWT({ email: firebase.clientEmail, key: firebase.privateKey, scopes: [SCOPE] });
    const { token } = await this.auth.getAccessToken();
    const response = await got.post(`https://fcm.googleapis.com/v1/projects/${firebase.projectId}/messages:send`, {
      headers: { Authorization: `Bearer ${token}` },
      json: {
        message: { token: pushToken, notification, android: { priority: 'high', notification: { channel_id: ANDROID_CHANNEL } } },
      },
      timeout: { request: TIMEOUT_MS },
      throwHttpErrors: false,
    });
    if (response.ok) return PUSH_RESULT.Sent;
    if (response.statusCode === NOT_FOUND) return PUSH_RESULT.Gone;
    throw new Error(`Firebase answered ${response.statusCode}`);
  }
}
