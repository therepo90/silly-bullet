import { inject, injectable } from 'inversify';
import { SignJWT } from 'jose';
import type { User } from '../auth/auth.models.ts';
import type { ServerConfig } from '../config/config.models.ts';
import { TYPES } from '../types.ts';

export interface UploadGrant {
  readonly token: string;
  readonly uploadUrl: string;
  readonly partBytes: number;
}

const ROOT_FOLDER = 'sillybullet';

/** Issues the short-lived JWT upload-api expects (same contract as resume-stuff's `tmp-file-token`). */
@injectable()
export class UploadTokenService {
  public constructor(@inject(TYPES.Config) private readonly config: ServerConfig) {}

  /** The token also fixes the folder of the user's files, so nobody can write into another one. */
  public async issue(user: User): Promise<UploadGrant> {
    const { url, clientId, jwtSecret, tokenTtlSeconds, partBytes } = this.config.uploadApi;
    const token = await new SignJWT({ clientId, folder: `${ROOT_FOLDER}/${user.email}` })
      .setProtectedHeader({ alg: 'HS256', typ: 'JWT' })
      .setIssuedAt()
      .setExpirationTime(`${tokenTtlSeconds}s`)
      .sign(new TextEncoder().encode(jwtSecret));
    return { token, uploadUrl: `${url}/upload`, partBytes };
  }
}
