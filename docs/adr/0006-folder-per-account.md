# 0006. A folder per account in upload-api

- Status: Accepted (amends 0002)
- Date: 2026-12-18

## Context

upload-api put every file into the root of its bucket. The owner wants to see in MinIO whose files are whose.

## Decision

- upload-api accepts an optional `folder` claim in the upload token and stores the file under it. The SillyBullet server sets
  it to `sillybullet/<e-mail>`; being signed, it cannot be changed by the app or the user.
- upload-api looks for duplicates within the folder only, so no account refers to a file in the folder of another.
- Characters other than letters, digits and `. - _ @ +` become `_`.
- Single-piece files keep their extension, and media and PDFs their type, so that MinIO can preview them.

## Consequences

- The address of a file contains the e-mail of its owner. Only people who already have the address see it, but a shared address
  now also tells whose it is.
- Files uploaded before stay in the root and keep working.
- Tokens without the claim, i.e. those of other projects, behave as before.
