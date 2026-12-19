# Architecture decision records

New decision: copy [template.md](template.md) to `NNNN-kebab-title.md` and add it here. Accepted records are not
rewritten; mark them `Superseded by NNNN` or `Amended by NNNN`.

| No. | Decision | Status |
| --- | --- | --- |
| [0001](0001-stack-and-live-delivery.md) | Qt desktop, Node server, Postgres, live delivery over SSE | Accepted |
| [0002](0002-files-in-parts-through-upload-api.md) | Files go straight to upload-api, in parts | Accepted |
| [0003](0003-google-login-through-the-server.md) | Google login through the server, with a fake Google for development | Superseded by 0004 |
| [0004](0004-accounts-with-email-and-password.md) | Accounts with e-mail and password, confirmed by a mailed code | Accepted |
| [0005](0005-own-schema-in-a-shared-database.md) | Own schema in a shared database | Accepted |
| [0006](0006-folder-per-account.md) | A folder per account in upload-api | Accepted |
| [0007](0007-edits-and-deletions-by-revision.md) | Edits and deletions by revision | Accepted |
| [0008](0008-push-to-phones.md) | Push to phones through Firebase | Accepted |
