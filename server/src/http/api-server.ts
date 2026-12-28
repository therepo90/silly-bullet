import { once } from 'node:events';
import type { Server } from 'node:http';
import type { AddressInfo } from 'node:net';
import cors from 'cors';
import express from 'express';
import type { Express, NextFunction, Request, Response } from 'express';
import { rateLimit } from 'express-rate-limit';
import { inject, injectable } from 'inversify';
import { z } from 'zod';
import type { AccountService } from '../auth/account-service.ts';
import type { Device, User } from '../auth/auth.models.ts';
import type { SessionService } from '../auth/session-service.ts';
import type { ServerConfig } from '../config/config.models.ts';
import type { MessageService } from '../messages/message-service.ts';
import { CHANGE } from '../messages/messages.models.ts';
import type { Change } from '../messages/messages.models.ts';
import { TYPES } from '../types.ts';
import type { UploadTokenService } from '../uploads/upload-token-service.ts';
import { HTTP_STATUS, HttpError } from './http.models.ts';
import type { Metrics } from './metrics.ts';
import {
  editSchema,
  eventsSchema,
  historySchema,
  loginSchema,
  messageIdSchema,
  newMessageSchema,
  pushTokenSchema,
  registerSchema,
  requestResetSchema,
  resetPasswordSchema,
  verifySchema,
} from './request-schemas.ts';

const JSON_LIMIT = '2mb';
const PREFLIGHT_CACHE_SECONDS = 600;
const EVENTS_PATH = '/api/events';
const METRICS_PATH = '/metrics';
const MESSAGE_KIND = { Text: 'text', File: 'file' } as const;

@injectable()
export class ApiServer {
  private server: Server | undefined;
  private readonly streams = new Set<Response>();

  public constructor(
    @inject(TYPES.Config) private readonly config: ServerConfig,
    @inject(TYPES.AccountService) private readonly accounts: AccountService,
    @inject(TYPES.SessionService) private readonly sessions: SessionService,
    @inject(TYPES.MessageService) private readonly messages: MessageService,
    @inject(TYPES.UploadTokenService) private readonly uploadTokens: UploadTokenService,
    @inject(TYPES.Metrics) private readonly metrics: Metrics,
  ) {}

  /** Returns the port it listens on (a random one when the configured port is 0). */
  public async start(): Promise<number> {
    this.server = this.createApp().listen(this.config.port);
    await once(this.server, 'listening');
    return (this.server.address() as AddressInfo).port;
  }

  public async stop(): Promise<void> {
    const { server } = this;
    if (server === undefined) return;
    for (const stream of this.streams) stream.end();
    const closed = once(server, 'close');
    server.close();
    server.closeIdleConnections();
    await closed;
  }

  private createApp(): Express {
    const app = express();
    app.disable('x-powered-by');
    app.set('trust proxy', 1); // CapRover's nginx; otherwise everybody would share one rate limit
    app.use((request, response, next) => this.logRequest(request, response, next));
    // Safe without cookies: a page still needs the session token, which only the app has.
    app.use(cors({ origin: [...this.config.corsOrigins], maxAge: PREFLIGHT_CACHE_SECONDS }));
    app.use(express.json({ limit: JSON_LIMIT }));

    app.get('/', (_request, response) => {
      response.type('html').send(ApiServer.statusPage(this.streams.size));
    });
    app.get('/health', (_request, response) => {
      response.json({ status: 'ok' });
    });
    app.get(METRICS_PATH, async (_request, response) => {
      response.type(this.metrics.contentType).send(await this.metrics.render());
    });

    app.use(
      '/auth',
      rateLimit({
        windowMs: this.config.authRateWindowMs,
        limit: this.config.authRateLimit,
        standardHeaders: 'draft-8',
        legacyHeaders: false,
        handler: (_request, _response, next) => {
          next(new HttpError(HTTP_STATUS.TooManyRequests, 'Too many attempts. Wait a few minutes.'));
        },
      }),
    );
    app.post('/auth/register', async (request, response) => {
      const { email, password } = registerSchema.parse(request.body);
      await this.accounts.register(email, password);
      response.status(HTTP_STATUS.Accepted).json({});
    });
    app.post('/auth/verify', async (request, response) => {
      const body = verifySchema.parse(request.body);
      await this.openSession(response, await this.accounts.verify(body.email, body.password, body.code), body);
    });
    app.post('/auth/login', async (request, response) => {
      const body = loginSchema.parse(request.body);
      await this.openSession(response, await this.accounts.login(body.email, body.password), body);
    });
    app.post('/auth/password-reset/request', async (request, response) => {
      await this.accounts.requestPasswordReset(requestResetSchema.parse(request.body).email);
      response.status(HTTP_STATUS.Accepted).json({});
    });
    app.post('/auth/password-reset', async (request, response) => {
      const body = resetPasswordSchema.parse(request.body);
      await this.openSession(response, await this.accounts.resetPassword(body.email, body.code, body.password), body);
    });
    app.post('/auth/logout', async (request, response) => {
      await this.sessions.close(request.headers.authorization);
      response.status(HTTP_STATUS.NoContent).end();
    });

    app.post('/api/upload-token', async (request, response) => {
      const { user } = await this.sessions.authenticate(request.headers.authorization);
      response.json(await this.uploadTokens.issue(user));
    });
    app.get('/api/messages', async (request, response) => {
      const session = await this.sessions.authenticate(request.headers.authorization);
      const { limit, ...filter } = historySchema.parse(request.query);
      response.json(await this.messages.history(session, filter, limit));
    });
    app.post('/api/messages', async (request, response) => {
      const session = await this.sessions.authenticate(request.headers.authorization);
      const { message, created } = await this.messages.send(session, newMessageSchema.parse(request.body));
      if (created) {
        this.metrics.messages.inc({ kind: message.attachment === null ? MESSAGE_KIND.Text : MESSAGE_KIND.File });
      }
      response.status(created ? HTTP_STATUS.Created : HTTP_STATUS.Ok).json({ message });
    });
    app.patch('/api/messages/:id', async (request, response) => {
      const session = await this.sessions.authenticate(request.headers.authorization);
      const { id } = messageIdSchema.parse(request.params);
      response.json({ message: await this.messages.edit(session, id, editSchema.parse(request.body).text.trim()) });
    });
    app.delete('/api/messages/:id', async (request, response) => {
      const session = await this.sessions.authenticate(request.headers.authorization);
      response.json(await this.messages.remove(session, messageIdSchema.parse(request.params).id));
    });
    app.post('/api/push-token', async (request, response) => {
      await this.sessions.setPushToken(request.headers.authorization, pushTokenSchema.parse(request.body).token);
      response.status(HTTP_STATUS.NoContent).end();
    });
    app.get(EVENTS_PATH, (request, response) => this.streamEvents(request, response));

    app.use((_request, _response, next) => next(new HttpError(HTTP_STATUS.NotFound, 'Not found')));
    app.use((error: unknown, _request: Request, response: Response, next: NextFunction) => {
      ApiServer.sendError(error, response, next);
    });
    return app;
  }

  private async openSession(response: Response, user: User, body: { deviceId: string; deviceName: string }): Promise<void> {
    const device: Device = { id: body.deviceId, name: body.deviceName };
    response.json({ token: await this.sessions.open(user, device), user: { email: user.email } });
  }

  /** Server-sent events: the changes the device missed, then new ones, with comments as a heartbeat. */
  private async streamEvents(request: Request, response: Response): Promise<void> {
    const session = await this.sessions.authenticate(request.headers.authorization);
    const position = eventsSchema.parse(request.query);
    const closed = new AbortController();

    response.writeHead(HTTP_STATUS.Ok, {
      'Content-Type': 'text/event-stream',
      'Cache-Control': 'no-cache, no-transform',
      'X-Accel-Buffering': 'no', // CapRover's nginx would hold the events back
    });
    response.write(': connected\n\n');
    const heartbeat = setInterval(() => response.write(': heartbeat\n\n'), this.config.heartbeatMs);
    this.streams.add(response);
    this.metrics.connectedDevices.inc();
    response.on('close', () => {
      clearInterval(heartbeat);
      closed.abort();
      this.streams.delete(response);
      this.metrics.connectedDevices.dec();
    });

    const deliver = (change: Change): void => {
      const data = change.type === CHANGE.Message ? change.message : change.deletion;
      response.write(`event: ${change.type}\nid: ${data.revision}\ndata: ${JSON.stringify(data)}\n\n`);
    };
    try {
      await this.messages.follow(session, position, deliver, closed.signal);
    } catch (error) {
      console.error('event stream failed:', error);
      response.end(); // the app reconnects and continues from its last message
    }
  }

  /** Logs the path only, never bodies: they carry passwords, codes and messages. */
  private logRequest(request: Request, response: Response, next: NextFunction): void {
    const startedAt = performance.now();
    const { method, path } = request;
    response.on('close', () => {
      const milliseconds = Math.round(performance.now() - startedAt);
      if (path !== EVENTS_PATH) {
        this.metrics.requests.observe({ method, status: response.statusCode }, milliseconds / 1000);
      }
      if (path === METRICS_PATH) return; // asked for all the time
      console.log(JSON.stringify({ at: new Date().toISOString(), method, path, status: response.statusCode, milliseconds }));
    });
    next();
  }

  private static sendError(error: unknown, response: Response, next: NextFunction): void {
    if (response.headersSent) return next(error);
    if (error instanceof z.ZodError) {
      response.status(HTTP_STATUS.BadRequest).json({ error: error.issues[0]?.message ?? 'Invalid request' });
    } else if (error instanceof HttpError) {
      response.status(error.status).json({ error: error.message, code: error.code });
    } else if (ApiServer.isClientError(error)) {
      response.status(error.status).json({ error: error.message });
    } else {
      console.error('request failed:', error);
      response.status(HTTP_STATUS.InternalError).json({ error: 'Something went wrong' });
    }
  }

  /** Errors of express.json: malformed or too large bodies. */
  private static isClientError(error: unknown): error is Error & { status: number } {
    return error instanceof Error && 'status' in error && typeof error.status === 'number' && error.status < 500;
  }

  private static statusPage(devices: number): string {
    return `<!doctype html><meta charset="utf-8"><title>SillyBullet</title>
<body style="font:16px system-ui;background:#14161a;color:#e8eaed;display:grid;place-content:center;height:95vh">
<h1>SillyBullet server</h1><p>Running. Connected devices: ${devices}. <a style="color:#5fd38d" href="/metrics">Metrics</a></p>`;
  }
}
