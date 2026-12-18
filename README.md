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

| App | What | Public |
| --- | --- | --- |
| `postgres-shared` | The shared PostgreSQL, default database `postgres`; the server creates its own schema `silly_bullet` there | no |
| `upload-api-shared` | The `upload-api` project, bucket `shared` in the common MinIO | yes, https://upload-api.idontknowhatimdoing.com: the app talks to it directly |
| `silly-bullet-api` | This repository (`server/`) | yes |

No Redis: nothing here needs a queue or a shared cache.

1. Both public apps: container HTTP port **3000**, force HTTPS, one instance.
2. Variables: `server/.env.example` lists those of `silly-bullet-api` (without `PORT`). Filled in for both apps they are kept
   in the git-ignored `caprover/` folder, for the dashboard's bulk edit. `UPLOAD_API_JWT_SECRET` equals upload-api's
   `JWT_SECRET`, `UPLOAD_API_CLIENT_ID` its `ALLOWED_CLIENT_ID`; `UPLOAD_API_URL` is the public https address.
3. `npm run deploy:shared` in `upload-api`, then `./scripts/deploy.sh` here. Both deploy the last commit on `main`.

The app uses this server by default (`SILLYBULLET_SERVER_URL` in `desktop/CMakeLists.txt`); `./scripts/desktop.sh` starts it
against the local stack. Accounts and messages of the two are separate.

## Good to know

- Files in upload-api are readable by anyone who knows their address (a random UUID). That is how upload-api works.
- There is no deleting yet, neither of messages nor of files.
