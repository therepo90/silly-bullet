import got from 'got';
import { inject, injectable } from 'inversify';
import type { ServerConfig } from '../config/config.models.ts';
import { TYPES } from '../types.ts';
import type { Mail, Mailer } from './mail.models.ts';

/** The owner's mail service (project `mailer`): `POST {to, subject, body, pw}`. */
@injectable()
export class HttpMailer implements Mailer {
  public constructor(@inject(TYPES.Config) private readonly config: ServerConfig) {}

  public async send(mail: Mail): Promise<void> {
    const { url, password, timeoutMs } = this.config.mailer;
    await got.post(url, {
      json: { to: mail.to, subject: mail.subject, body: mail.html, pw: password },
      timeout: { request: timeoutMs },
      retry: { limit: 0 }, // a repeated request could send the mail twice
    });
  }
}
