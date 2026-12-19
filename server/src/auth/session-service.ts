import { createHash, randomBytes } from 'node:crypto';
import { inject, injectable } from 'inversify';
import type { ServerConfig } from '../config/config.models.ts';
import { HTTP_STATUS, HttpError } from '../http/http.models.ts';
import { TYPES } from '../types.ts';
import type { Device, Session, SessionRepository, User } from './auth.models.ts';

const TOKEN_BYTES = 32;
const BEARER = 'Bearer ';

/** Sessions are random tokens; the database only ever sees their hash. */
@injectable()
export class SessionService {
  public constructor(
    @inject(TYPES.Config) private readonly config: ServerConfig,
    @inject(TYPES.SessionRepository) private readonly sessions: SessionRepository,
  ) {}

  public async open(user: User, device: Device): Promise<string> {
    const token = randomBytes(TOKEN_BYTES).toString('base64url');
    await this.sessions.create(SessionService.hash(token), user.id, device);
    return token;
  }

  public async authenticate(authorization: string | undefined): Promise<Session> {
    const token = SessionService.bearerToken(authorization);
    const session =
      token === undefined
        ? undefined
        : await this.sessions.findActive(SessionService.hash(token), this.config.sessionIdleDays);
    if (session === undefined) throw new HttpError(HTTP_STATUS.Unauthorized, 'Sign in first');
    return session;
  }

  public async close(authorization: string | undefined): Promise<void> {
    const token = SessionService.bearerToken(authorization);
    if (token !== undefined) await this.sessions.remove(SessionService.hash(token));
  }

  public async setPushToken(authorization: string | undefined, pushToken: string | null): Promise<void> {
    await this.authenticate(authorization);
    await this.sessions.setPushToken(SessionService.hash(SessionService.bearerToken(authorization) ?? ''), pushToken);
  }

  private static bearerToken(authorization: string | undefined): string | undefined {
    return authorization?.startsWith(BEARER) ? authorization.slice(BEARER.length) : undefined;
  }

  private static hash(token: string): string {
    return createHash('sha256').update(token).digest('hex');
  }
}
