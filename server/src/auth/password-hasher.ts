import { randomBytes, scrypt, timingSafeEqual } from 'node:crypto';
import type { ScryptOptions } from 'node:crypto';

// OWASP's recommendation for scrypt; about 32 MB and 0.1-0.2 s per hash.
const COST = { N: 2 ** 15, r: 8, p: 3 };
const MAX_MEMORY = 64 * 1024 * 1024;
const KEY_BYTES = 32;
const SALT_BYTES = 16;
const SEPARATOR = ':';

/** Salted scrypt. The salt is stored with the hash: `<salt>:<hash>`, both base64url. */
export class PasswordHasher {
  public static async hash(password: string): Promise<string> {
    const salt = randomBytes(SALT_BYTES);
    const key = await PasswordHasher.derive(password, salt);
    return [salt, key].map((bytes) => bytes.toString('base64url')).join(SEPARATOR);
  }

  /** Takes as long without a stored hash, so the time does not tell whether an account exists. */
  public static async matches(password: string, stored: string | null | undefined): Promise<boolean> {
    const [salt = '', key = ''] = (stored ?? '').split(SEPARATOR);
    const expected = Buffer.from(key, 'base64url');
    const actual = await PasswordHasher.derive(password, Buffer.from(salt, 'base64url'));
    return expected.length === actual.length && timingSafeEqual(expected, actual);
  }

  private static derive(password: string, salt: Buffer): Promise<Buffer> {
    const options: ScryptOptions = { ...COST, maxmem: MAX_MEMORY };
    return new Promise((resolve, reject) => {
      // One password can be typed as different Unicode sequences on Windows and macOS.
      scrypt(password.normalize('NFKC'), salt, KEY_BYTES, options, (error, key) => {
        if (error === null) resolve(key);
        else reject(error);
      });
    });
  }
}
