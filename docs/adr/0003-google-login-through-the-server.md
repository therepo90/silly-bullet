# 0003. Google login through the server, with a fake Google for development

- Status: Superseded by 0004
- Date: 2026-12-18

## Context

The app signs in with Google. Google forbids embedded browsers, and a client secret inside a desktop app is not secret.
Development should not depend on a configured Google project.

## Decision

- The app opens the system browser at the server; the server does the OpenID Connect exchange with Google (PKCE,
  state, nonce; `openid-client`) and sends the browser to the app's loopback address with a one-time code.
- The app exchanges the code for a session token. It must prove it started the login (its own PKCE pair), so a stolen
  code is useless. Only loopback addresses are accepted as the target.
- Session tokens are random; the database holds only their SHA-256. The app keeps its token in Credential Manager or
  Keychain.
- `ALLOWED_EMAILS` is required: otherwise anyone with a Google account could store files on the owner's server.
- Locally the issuer is `FakeGoogle`, which speaks the same protocol without passwords. It is selected only by the
  address in `GOOGLE_ISSUER`, listens on loopback, is not in the production build, and the server refuses a
  non-https issuer when its own address is https.

## Consequences

- The same code runs against the fake and the real Google.
- The mobile app will need another accepted return address (app link).
- Logins in progress live in memory: restarting the server during a login means starting it again.
