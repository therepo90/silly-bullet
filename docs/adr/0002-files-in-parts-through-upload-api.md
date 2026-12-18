# 0002. Files go straight to upload-api, in parts

- Status: Accepted, amended by 0006
- Date: 2026-12-18

## Context

Files must keep their original quality and be stored by the owner's upload-api. It accepts at most 50 MB per file and
reads each whole file into memory; films are far bigger. It is shared by other projects and deployed separately.

## Decision

- As in the resume project, the server issues a short-lived upload token and the app talks to upload-api directly.
- The app cuts a file into parts (45 MB, set by the server) and uploads them one by one. The message lists the parts,
  the size and the SHA-256 of the original. The receiving app joins the parts and refuses a file whose digest differs.
- Nothing is ever recompressed. upload-api is not changed.

## Consequences

- No size limit in practice, and constant memory use on both sides. A failed part is retried alone.
- A film in several parts cannot be watched from its address in a browser; it has to go through the app.
- upload-api serves files to anyone who knows their address (random UUIDs). Private files would need a change there.
- upload-api cannot delete, so neither can SillyBullet yet. Cancelled uploads leave parts behind.
