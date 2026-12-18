# 0004. Accounts with e-mail and password, confirmed by a mailed code

- Status: Accepted (supersedes 0003)
- Date: 2026-12-18

## Context

The owner decided against Google sign-in. Accounts should use an e-mail and a password, with the address confirmed
through the owner's existing mail service (project `mailer`).

## Decision

- Users live in SillyBullet's own Postgres (`users`, `email_codes`, `sessions`). Passwords are stored as salted
  scrypt (node:crypto, OWASP parameters), codes and session tokens as SHA-256.
- Registering, and resetting a password, mails an 8-digit code typed into the app: no web page and no link handling is
  needed, on desktop or mobile. A code works once, for 15 minutes and 5 attempts; a new one at most every minute.
- Confirming an address asks for the password too. Otherwise somebody could register a stranger's address with their own
  password and wait for the stranger to confirm it.
- Answers do not reveal whether an address has an account. Registering an address that is already confirmed changes
  nothing. `/auth` is rate limited per address of the caller.
- Resetting a password signs every device out.
- `ALLOWED_EMAILS` stays required, for the same reason as in 0003.
- Mails go through `HttpMailer` (`POST {to, subject, body, pw}`). Tests and offline work use `FakeMailer`, chosen by
  `MAILER_URL` alone and left out of the production build.

## Consequences

- The server now holds passwords, so it must run behind https; the app refuses plain http except to localhost.
- Without the mail service nobody can register or reset a password; signing in still works.
- The rate limit lives in memory, which suits the single instance of ADR 0001.
- Accounts made during the Google period keep their messages: registering the same address sets its password.
