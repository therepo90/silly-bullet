<img src="docs/media/icon.png" width="96" alt="">

# SillyBullet

**One chat between your computers and your phone.** Send yourself a link, a note, a photo or a whole film, and it is there on
the other device a moment later, in its original quality. Like Pushbullet, but on your own server.

<p>
  <img src="docs/media/desktop-chat.png" width="420" alt="The chat with links, a photo, a PDF and an edited message">
  <img src="docs/media/desktop-media.png" width="420" alt="The gallery of all photos and films">
</p>

| | |
| --- | --- |
| **Desktop app** (`desktop/`) | C++20 and Qt 6; Windows, macOS prepared |
| **Server** (`server/`) | Node 26, TypeScript, Postgres; one Docker image |
| **Android app** | [silly-bullet-mobile](https://github.com/therepo90/silly-bullet-mobile) |

## What it does

- **Live**: messages appear on your other devices at once; a device that was away catches up by itself.
- **Originals**: nothing is ever recompressed. Files of any size travel in parts, and the receiving device checks the SHA-256
  of the result before it gives the file out.
- **Simple to send**: type, paste (also pictures), drop files on the window, or press +.
- **Edit and delete**: the ⋯ beside a message. It changes on every device.
- **Media**: a gallery of all photos and films, with ← and →.
- **Search** in the whole history, by text and file name (Ctrl+F).
- **Yours**: accounts with e-mail and password on your server, open only to the addresses you list.

## How it works

```
apps ──JSON + live events──▶ server ──▶ Postgres        (accounts, messages)
  └──────file parts────────▶ file service ──▶ MinIO     (files)
```

Live messages are server-sent events. Every change gets a number, and a device that comes back asks for everything after the
last one it has seen. The reasons behind this and the other choices are in [docs/adr](docs/adr/README.md).

## The server

`docker build -f server/Dockerfile .` makes the image; on CapRover the repository deploys as it is. Run one instance behind
https, container port 3000. [`server/.env.example`](server/.env.example) explains every variable. You need:

- **Postgres.** The server makes its own schema in it, so the database may be shared.
- **A file service**: `POST /upload` takes a multipart `file` and a JWT (HS256, claims `clientId` and `folder`) as
  `Authorization: Bearer`, answers `{ "id", "size" }`, and `GET /file/<id>` gives the file back.
- **A mail service** for the confirmation codes: `POST` of `{ "to", "subject", "body", "pw" }`.
- **Firebase**, only for notifications on phones.

List your own addresses in `ALLOWED_EMAILS`: with `*` anybody could keep files on your server.

## Build the desktop app

On Windows with Visual Studio 2026 (C++), CMake and Git Bash:

```sh
./scripts/build.sh                # downloads Qt on the first run
./desktop/build/windows/Release/sillybullet.exe --server https://your-server.example
```

`cmake -S desktop --preset windows -DSILLYBULLET_SERVER_URL=https://your-server.example` builds the address in.

## Develop

```sh
./scripts/dev.sh         # Postgres, the file service and the server on this computer; `dev.sh stop` ends them
./scripts/desktop.sh     # builds the app and starts it against them; --profile second plays another computer
./scripts/selftest.sh    # all tests, including app windows talking through a real server
./scripts/tidy.sh        # clang-tidy
```

`dev.sh` expects the file service in `../../upload-api` (or `UPLOAD_API_DIR`). With the values from `.env.example` no real mail
is sent: the codes appear in a fake inbox on http://localhost:4101. The database has a web UI on http://localhost:4102.

## Good to know

- A file can be opened by anybody who knows its address, which contains a random UUID and the owner's e-mail.
- Deleting a message removes its text and the reference to its file; the file itself stays in the file service.

## License

Copyright © 2026 RepoGamesStudio. **All rights reserved** – see [LICENSE](LICENSE). The source code is public so it can be
read, but it may not be used, copied, modified or distributed without written permission from RepoGamesStudio (contact:
[therepo90.github.io](https://therepo90.github.io)).
