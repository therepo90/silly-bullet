# 0001. Qt desktop, Node server, Postgres, live delivery over SSE

- Status: Accepted, amended by 0007
- Date: 2026-12-18

## Context

The owner wants a native desktop app (Windows, later macOS) in C++/Qt, a Node server on CapRover, and left the
database open. A mobile app follows. Messages must reach the other devices at once.

## Decision

- One repository: `desktop/` and `server/`.
- Postgres stores users, sessions and messages. A conversation is an ordered, append-only list per account; its
  `id` is also the position a device continues from.
- The server pushes messages with server-sent events over plain HTTP; devices send with ordinary requests.
- The chosen alternative to SSE would be WebSockets. Traffic that needs pushing goes one way only, SSE needs no
  additional Qt module and no WebSocket switch in CapRover, and catching up is just `?after=<last id>`.

## Consequences

- New messages are announced inside the server process, so it runs as **one instance**. More would need Postgres
  `LISTEN/NOTIFY` in `MessageHub`.
- The server sends a heartbeat; the app reconnects when it stops, e.g. after sleep.
