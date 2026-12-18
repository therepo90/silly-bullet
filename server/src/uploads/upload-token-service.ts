import { inject, injectable } from 'inversify';
import { SignJWT } from 'jose';
import type { ServerConfig } from '../config/config.models.ts';
import { TYPES } from '../types.ts';

export interface UploadGrant {
  readonly token: string;
  readonly uploadUrl: string;
  readonly partBytes: number;
}

/** Issues the short-lived JWT upload-api expects (same contract as resume-stuff's `tmp-file-token`). */
@injectable()
export class UploadTokenService {
  public constructor(@inject(TYPES.Config) private readonly config: ServerConfig) {}

  public async issue(): Promise<UploadGrant> {
    const { url, clientId, jwtSecret, tokenTtlSeconds, partBytes } = this.config.uploadApi;
    const token = await new SignJWT({ clientId })
      .setProtectedHeader({ alg: 'HS256', typ: 'JWT' })
      .setIssuedAt()
      .setExpirationTime(`${tokenTtlSeconds}s`)
      .sign(new TextEncoder().encode(jwtSecret));
    return { token, uploadUrl: `${url}/upload`, partBytes };
  }
}
