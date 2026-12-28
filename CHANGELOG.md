# Changelog

Format: [Keep a Changelog](https://keepachangelog.com), newest first.

## 2026-12-28 – chore: no log of /metrics

### Changed

- Requests for `/metrics` are no longer in the log.

## 2026-12-24 – docs: to-do list for free accounts and Cloudflare R2

### Added

- A to-do list (`docs/todo.md`): free accounts with expiring files, Cloudflare R2 and what it costs.

## 2026-12-19 – feat: edit and delete messages, push to phones

### Changed

- New icon with the handwritten "silly", as SillyNotes has.
- Licence: all rights reserved.

### Added

- The ⋯ beside a message edits or deletes it on every device, also on those that were offline. Edited messages say so.
- The server can notify phones while their app is closed, once a Firebase project is set up.

## 2026-12-18 – feat: accept the mobile app

### Added

- The server accepts the mobile app (project `sillybullet-mobile`).

## 2026-12-18 – feat: search, media gallery and a folder per account

### Added

- Search at the top of the chat (Ctrl+F, Esc to leave): finds messages by text and files by name in the whole history.
- Media: a gallery of all photos and films. A click shows a photo big; ← and → go through them, Esc goes back.

### Changed

- In MinIO the files of every account are in their own folder, `sillybullet/<e-mail>/`.
- The chat loads the last 200 messages, and 200 older ones whenever you scroll to the top. Photos are downloaded only
  when they come into view.
- Photos, films, sounds and PDFs up to 45 MB keep their type in MinIO, so its browser can preview them. Bigger files are
  still stored as `.bin` parts. Files sent before stay as they are.

## 2026-12-18 – feat: own database schema and CapRover deployment

### Changed

- The app connects to the server on the VPS by default; `./scripts/desktop.sh` starts it against the local one.

### Added

- `./scripts/deploy.sh` deploys the server to CapRover.
- The server keeps its tables in its own schema, so it can share a Postgres database with other projects.

## 2026-12-18 – feat: SillyBullet desktop app and server

### Added

- Desktop app for Windows: one chat shared by all your computers.
- Accounts with e-mail and password. A code sent by e-mail confirms the address, and resets a forgotten password.
- Text with clickable links; photos with a preview; films and any other files. Send with the + button, drag and drop,
  or paste (also a copied picture).
- Files of any size arrive byte for byte as they were sent; the app checks them with SHA-256.
- Messages appear live on the other computers; after a lost connection the app catches up by itself. A failed message
  can be sent again without creating a duplicate.
- Notification when a message comes while the app is in the background.
- Server for CapRover, open only to the e-mails you list.
- Scripts that run everything locally, if you like with a fake mail inbox instead of real e-mails.
