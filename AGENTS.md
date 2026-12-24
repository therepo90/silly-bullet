# AGENTS.md – SillyBullet

Pushbullet clone: every account has one conversation shared by its devices. `desktop/` is C++20 + Qt 6 Widgets,
`server/` is Node 26 + TypeScript + Postgres for CapRover, files live in the owner's **upload-api**
(`projects/upload-api`, a separate project: do not change it). The mobile app (`projects/claude/sillybullet-mobile`, Capacitor) uses the same API; its WebView needs `CORS_ORIGINS`.
The interface must stay dead simple: a login, then a chat. Decisions: [docs/adr](docs/adr/README.md).

## Build, test, run

`scripts/*.sh` are for the owner's zsh: `dev.sh` (local stack), `desktop.sh`, `selftest.sh`, `tidy.sh`; see
[README.md](README.md). From PowerShell:

```powershell
$root = (Get-Location).Path # the root of this repository
npm run typecheck --prefix "$root\server"; npm test --prefix "$root\server"
cmake -S "$root\desktop" --preset windows
cmake --build "$root\desktop\build\windows" --config Debug --parallel
ctest --test-dir "$root\desktop\build\windows" -C Debug --parallel 5 --output-on-failure
```

`EndToEndTest` is skipped unless `SILLYBULLET_E2E_SERVER` and `SILLYBULLET_E2E_INBOX` are set. Run it through
`scripts/selftest.sh`, which gives it its own server (4110), fake mailer (4111) and database; **never point it at a server
with the real mailer**. `SILLYBULLET_E2E_SCREENSHOTS=<folder>` makes it save pictures of the windows. From the agent's
PowerShell run scripts with `& 'C:\Program Files\Git\bin\bash.exe' --noprofile --norc scripts/selftest.sh`.

## Architecture

| Part | What |
| --- | --- |
| `server/src/auth` | `AccountService` (register, confirm by mailed code, sign in, reset), `PasswordHasher` (scrypt), `SessionService` (hashed random tokens) |
| `server/src/mail` | `HttpMailer`: the owner's `mailer` service |
| `server/src/messages` | `MessageService` (save, edit, remove, history, `follow` for the live stream by revision), `MessageHub` (in-process, so **one instance only**) |
| `server/src/push` | `PushService` (whom to notify), `FcmPushSender`; off without `FIREBASE_SERVICE_ACCOUNT` |
| `server/src/uploads` | `UploadTokenService`: the JWT upload-api expects, as `tmp-file-token` in resume-stuff |
| `server/src/dev` | `FakeMailer` with an inbox to read; not in the production build |
| `desktop/src/core` | `ApiClient`, `AccountClient`, `EventStream` (SSE, reconnects), `ChatSession` (history, sending, retries), `MessageFinder` (search and gallery, paged by the server), `FileUpload`/`FileDownload` (parts, SHA-256), `FileCache` |
| `desktop/src/platform` | `TokenStore`: Credential Manager / Keychain |
| `desktop/src/ui` | `MainWindow` → `LoginPage` / `ChatPage` → `ConversationView`, `Composer`, `MessageRow` (bubble with its ⋯ menu), `AttachmentView`, `MessageText`, `MediaGallery` → `PhotoViewer`; `Theme` (style sheet, icon) |

API: `POST /auth/register|verify|login|logout|password-reset/request|password-reset`, `POST /api/upload-token`,
`GET|POST /api/messages` (`?search=&kind=media&before=&limit=`), `PATCH|DELETE /api/messages/<id>`,
`POST /api/push-token`, `GET /api/events?since=<revision>` (SSE; `?after=<id>` for old apps). A message's `clientId` makes sending idempotent.

## Gotchas

- **upload-api**: refuses files over 50 MB (hence parts), needs a file extension, ignores `Range`, deduplicates by MD5,
  returns the id as `id` (not `filename`, as the code in resume-stuff assumes). It does not start on Node 25+
  (`SlowBuffer`), so `scripts/upload-api.sh` uses Node 22 from nvm and overrides its env instead of reading its `.env`.
- The upload token carries `folder` (`sillybullet/<e-mail>`), which upload-api puts before the file id; ids therefore contain
  `/` and `@` and are one encoded path segment in addresses (`%2F`, `%40`).
- Files sent in one piece are stored as `sillybullet-<uuid>.<extension>` with their type, for previews in MinIO; parts as
  `sillybullet-part-<uuid>.bin`. HTML, SVG and other types a browser could run go as `application/octet-stream`.
- What opens a file is decided by its **extension**, never by the sender's MIME type (`FileCache::kindOf`); only
  pictures and films are opened, everything else can only be saved.
- The session token must never go to upload-api; transfers use `ApiClient::network()` without it.
- `QTRY_*`/`qWait` sleep between event rounds and starve uploads (about 1 MB/s): wait for transfers in a real event loop.
- `QTextEdit` re-lays out its document to the widget's width on every change: measure on a clone (`MessageText`).
- Photos are fetched on first paint (`AttachmentView::paintEvent`) or when their tile is visible (`MediaGallery`).
- Test logs: `desktop/build/windows/tests/<Test>.txt`.
- A simulated drop needs a `QDragEnterEvent` first.
- AddressSanitizer is used in Debug builds only when Visual Studio has that component; it is not installed here.
- After changing `Theme::appIcon`, run `build/windows/tools/Debug/sillybullet-icon-export.exe assets/sillybullet.ico <mobile>/assets/icon.png <mobile>/assets/mark.png`,
  then `npm run icons` in the mobile project.

## Not done or not verified

macOS (the code is there, never built), deleting the files of a deleted message (upload-api has `DELETE /file/:id` for tokens
with `canDelete`; the server does not call it yet), film thumbnails, installer and code signing. Planned: [docs/todo.md](docs/todo.md).
