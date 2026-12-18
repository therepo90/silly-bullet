# SillyBullet

A Pushbullet-like chat with yourself: sign in on your computers, and text, photos and films you send from
one appear on the others, in their original quality. Native desktop app (Windows now, macOS prepared), own server.

```
desktop app ──JSON + live events──▶ SillyBullet server ──▶ Postgres   (messages, sessions)
     └────────file parts──────────▶ upload-api ──────────▶ MinIO      (files)
```

## Run it locally

```sh
./scripts/dev.sh        # Postgres, upload-api, server – all in the background
./scripts/desktop.sh    # builds and starts the app
./scripts/dev.sh stop   # stops everything
```

Create an account in the app and type the code that comes by e-mail. To play two computers on one:
`./scripts/desktop.sh release --profile second`.

| What | Where |
| --- | --- |
| Server, metrics | http://localhost:4100, http://localhost:4100/metrics |
| Database UI (Adminer) | http://localhost:4102 (system PostgreSQL, sillybullet / sillybullet / sillybullet) |
| upload-api | http://localhost:4109 |
| Logs | `logs/` |

Checks: `./scripts/selftest.sh` (everything, including two app windows talking through the real stack) and
`./scripts/tidy.sh` (clang-tidy).

## Mail

Codes are sent by the owner's mail service; `MAILER_URL` and `MAILER_PASSWORD` in `server/.env` say how. With the
values from `server/.env.example` nothing is really sent: the codes appear in the fake inbox, http://localhost:4101.

## Deploy to CapRover

Three apps, next to the MinIO that is already there. No Redis: nothing here needs a queue or a shared cache.

| App | What | Public |
| --- | --- | --- |
| `silly-bullet-postgres` | One-click PostgreSQL, used by both apps below (their tables do not clash) | no |
| `silly-bullet-upload-api` | The `upload-api` project, with its own bucket | yes, https |
| `silly-bullet-api` | This repository (`server/`) | yes, https |

For both public apps: container HTTP port **3000**, enable and force HTTPS, one instance.

Variables of `silly-bullet-upload-api`:

```
BUCKET=silly-bullet
MINIO_HOST=srv-captain--<the MinIO app>
MINIO_PORT=9000
MINIO_ROOT_USER=…
MINIO_ROOT_PASSWORD=…
POSTGRES_HOST=srv-captain--silly-bullet-postgres
POSTGRES_PORT=5432
POSTGRES_USER=…
POSTGRES_PASSWORD=…
POSTGRES_DB=…
ALLOWED_CLIENT_ID=sillybullet
JWT_SECRET=<new long random value>
UPLOAD_SERVING_API=https://silly-bullet-upload-api.<domain>
SENTRY_DSN=<as in the other upload-api apps>
```

Variables of `silly-bullet-api`:

```
DATABASE_URL=postgres://<user>:<password>@srv-captain--silly-bullet-postgres:5432/<database>
ALLOWED_EMAILS=<your addresses, comma-separated; not *>
MAILER_URL=https://mailer.financialpanda.pl/api/google/send-email
MAILER_PASSWORD=…
UPLOAD_API_URL=https://silly-bullet-upload-api.<domain>
UPLOAD_API_CLIENT_ID=sillybullet
UPLOAD_API_JWT_SECRET=<the same JWT_SECRET>
```

A password with characters such as `@`, `/` or `#` must be percent-encoded in `DATABASE_URL`. `openssl rand -hex 32`
makes a good secret.

Deploy what is committed on `main` (`caprover deploy -b main` in this repository, and in `upload-api`), then build the
app for that server:

```sh
cmake -S desktop --preset windows -DSILLYBULLET_SERVER_URL=https://silly-bullet-api.<domain>
./scripts/build.sh
```

(or start any build with `--server https://silly-bullet-api.<domain>`). Accounts and messages of the local stack stay
local.

## Good to know

- Files in upload-api are readable by anyone who knows their address (a random UUID). That is how upload-api works.
- There is no deleting yet, neither of messages nor of files.
