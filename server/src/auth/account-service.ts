import { createHash, randomInt, timingSafeEqual } from 'node:crypto';
import { inject, injectable } from 'inversify';
import { ANY_EMAIL } from '../config/config-loader.ts';
import type { ServerConfig } from '../config/config.models.ts';
import { HTTP_STATUS, HttpError } from '../http/http.models.ts';
import type { Mail, Mailer } from '../mail/mail.models.ts';
import { TYPES } from '../types.ts';
import { AUTH_ERROR, CODE_PURPOSE } from './auth.models.ts';
import type { Account, AccountRepository, CodePurpose, CodeRepository, User } from './auth.models.ts';
import { PasswordHasher } from './password-hasher.ts';

// Eight digits with five attempts each: guessing is hopeless even when new codes are requested all day.
const CODE_DIGITS = 8;
const MAX_CODE_ATTEMPTS = 5;
const MINUTE_MS = 60_000;

/**
 * Accounts with e-mail and password (ADR 0004). An account works only after the code sent to its address was typed.
 * Answers never reveal whether an address has an account.
 */
@injectable()
export class AccountService {
  public constructor(
    @inject(TYPES.Config) private readonly config: ServerConfig,
    @inject(TYPES.AccountRepository) private readonly accounts: AccountRepository,
    @inject(TYPES.CodeRepository) private readonly codes: CodeRepository,
    @inject(TYPES.Mailer) private readonly mailer: Mailer,
  ) {}

  public async register(email: string, password: string): Promise<void> {
    this.requireAllowed(email);
    const passwordHash = await PasswordHasher.hash(password);
    // Does nothing when the account is already verified; that user then gets no code and can reset the password.
    await this.accounts.saveUnverified(email, passwordHash);
    const account = await this.accounts.find(email);
    if (account !== undefined && !account.verified) await this.sendCode(account, CODE_PURPOSE.VerifyEmail);
  }

  /**
   * Asks for the password again: otherwise somebody could register a stranger's address with their own password and
   * have the stranger confirm it.
   */
  public async verify(email: string, password: string, code: string): Promise<User> {
    const account = await this.accounts.find(email);
    const passwordMatches = await PasswordHasher.matches(password, account?.passwordHash);
    if (account === undefined || !passwordMatches || !this.isAllowed(email)) throw AccountService.wrongCode();
    if (!account.verified) {
      await this.useCode(account, CODE_PURPOSE.VerifyEmail, code);
      await this.accounts.markVerified(account.id);
    }
    return account;
  }

  public async login(email: string, password: string): Promise<User> {
    const account = await this.accounts.find(email);
    const passwordMatches = await PasswordHasher.matches(password, account?.passwordHash);
    if (account === undefined || !passwordMatches || !this.isAllowed(email)) {
      throw new HttpError(HTTP_STATUS.Unauthorized, 'Wrong e-mail or password');
    }
    if (!account.verified) {
      await this.sendCode(account, CODE_PURPOSE.VerifyEmail);
      throw new HttpError(HTTP_STATUS.Forbidden, 'Confirm your e-mail first', AUTH_ERROR.EmailNotVerified);
    }
    return account;
  }

  public async requestPasswordReset(email: string): Promise<void> {
    const account = await this.accounts.find(email);
    if (account !== undefined && this.isAllowed(email)) await this.sendCode(account, CODE_PURPOSE.ResetPassword);
  }

  public async resetPassword(email: string, code: string, newPassword: string): Promise<User> {
    const account = await this.accounts.find(email);
    if (account === undefined || !this.isAllowed(email)) throw AccountService.wrongCode();
    await this.useCode(account, CODE_PURPOSE.ResetPassword, code);
    await this.accounts.replacePassword(account.id, await PasswordHasher.hash(newPassword));
    return account;
  }

  private async sendCode(account: Account, purpose: CodePurpose): Promise<void> {
    const code = randomInt(10 ** CODE_DIGITS)
      .toString()
      .padStart(CODE_DIGITS, '0');
    const { codeTtlMs, codeCooldownMs } = this.config;
    const codeHash = AccountService.hashCode(account, code);
    // Within the cooldown the code already sent stays valid.
    if (!(await this.codes.save(account.id, purpose, codeHash, codeTtlMs, codeCooldownMs))) return;
    try {
      await this.mailer.send(AccountService.codeMail(account.email, purpose, code, codeTtlMs));
    } catch (error) {
      console.error('sending a code failed:', error instanceof Error ? error.message : error);
      await this.codes.consume(account.id, purpose, codeHash); // so the user can ask again at once
      throw new HttpError(HTTP_STATUS.Unavailable, 'The e-mail could not be sent. Try again in a moment.');
    }
  }

  private async useCode(account: Account, purpose: CodePurpose, code: string): Promise<void> {
    const expected = await this.codes.attempt(account.id, purpose, MAX_CODE_ATTEMPTS);
    const actual = AccountService.hashCode(account, code);
    const matches = expected !== undefined && timingSafeEqual(Buffer.from(expected), Buffer.from(actual));
    if (!matches || !(await this.codes.consume(account.id, purpose, actual))) throw AccountService.wrongCode();
  }

  private requireAllowed(email: string): void {
    if (!this.isAllowed(email)) throw new HttpError(HTTP_STATUS.Forbidden, 'This e-mail may not use this server');
  }

  private isAllowed(email: string): boolean {
    return this.config.allowedEmails.includes(ANY_EMAIL) || this.config.allowedEmails.includes(email);
  }

  private static wrongCode(): HttpError {
    return new HttpError(HTTP_STATUS.BadRequest, 'Wrong or expired code');
  }

  private static hashCode(user: User, code: string): string {
    return createHash('sha256').update(`${user.id}:${code}`).digest('hex');
  }

  private static codeMail(to: string, purpose: CodePurpose, code: string, ttlMs: number): Mail {
    const texts = {
      [CODE_PURPOSE.VerifyEmail]: { subject: 'Confirm your e-mail', action: 'confirm your e-mail' },
      [CODE_PURPOSE.ResetPassword]: { subject: 'Reset your password', action: 'set a new password' },
    }[purpose];
    const minutes = Math.round(ttlMs / MINUTE_MS);
    return {
      to,
      subject: `SillyBullet: ${texts.subject}`,
      html: `<p>Type this code in SillyBullet to ${texts.action}:</p>
<p style="font-size:28px;font-weight:bold;letter-spacing:4px">${code}</p>
<p>It works for ${minutes} minutes. If you did not ask for it, ignore this message.</p>`,
    };
  }
}
