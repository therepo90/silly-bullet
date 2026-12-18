import { once } from 'node:events';
import type { Server } from 'node:http';
import type { AddressInfo } from 'node:net';
import express from 'express';
import { z } from 'zod';

const LOOPBACK = '127.0.0.1';
export const FAKE_MAILER_PATH = '/api/google/send-email';

const mailSchema = z.object({ to: z.string(), subject: z.string(), body: z.string(), pw: z.string() });
type ReceivedMail = Omit<z.infer<typeof mailSchema>, 'pw'>;

/**
 * For tests and work without sending anything: takes mails as the real mailer does and shows them instead.
 * `GET /` is the inbox, `GET /mails?to=<address>` the same as JSON, newest first. Left out of the production build.
 */
export class FakeMailer {
  public readonly mails: ReceivedMail[] = [];
  private server: Server | undefined;

  public constructor(private readonly password: string) {}

  /** Returns the address to send mails to. */
  public async start(port: number): Promise<string> {
    this.server = this.createApp().listen(port, LOOPBACK);
    await once(this.server, 'listening');
    return `http://localhost:${(this.server.address() as AddressInfo).port}${FAKE_MAILER_PATH}`;
  }

  public async stop(): Promise<void> {
    if (this.server === undefined) return;
    const closed = once(this.server, 'close');
    this.server.close();
    this.server.closeAllConnections();
    await closed;
  }

  private createApp(): express.Express {
    const app = express();
    app.use(express.json());
    app.post(FAKE_MAILER_PATH, (request, response) => {
      const { pw, ...mail } = mailSchema.parse(request.body);
      if (pw !== this.password) {
        response.status(500).end(); // what the real one answers to a wrong password
        return;
      }
      this.mails.unshift(mail);
      response.status(201).end();
    });
    app.get('/mails', (request, response) => {
      response.json({ mails: this.mails.filter(({ to }) => to === request.query['to']) });
    });
    app.get('/', (_request, response) => {
      const mails = this.mails.map((mail) => `<hr><p><b>${mail.to}</b>: ${mail.subject}</p>${mail.body}`);
      response.type('html').send(`<!doctype html><meta charset="utf-8"><title>Fake inbox</title><h1>Fake inbox</h1>${mails.join('')}`);
    });
    return app;
  }
}
