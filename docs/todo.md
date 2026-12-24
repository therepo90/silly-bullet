# To do

Ideas and planned work; nothing here is decided until it has an ADR.

## Public free accounts without going bankrupt

Idea: text stays, files of free accounts expire after a time; a paid "Pro" keeps them. Assumed need: **100 MB per user**.

### Files in Cloudflare R2 instead of MinIO on the VPS

Prices of R2 Standard, checked on 2026-12-19 in the [R2 docs](https://developers.cloudflare.com/r2/pricing/):
0.015 USD per GB-month, downloads (egress) free, 4.50 USD per million writes, 0.36 USD per million reads. Free every month:
10 GB, 1 million writes, 10 million reads.

**100 MB kept for a month costs 0.0015 USD**, so 0.018 USD per user and year.

| Users, each with a full 100 MB | Stored | Storage per month |
| ---: | ---: | ---: |
| 100 | 10 GB | 0 USD (within the free 10 GB) |
| 1,000 | 100 GB | 1.35 USD |
| 10,000 | 1,000 GB | 14.85 USD |
| 100,000 | 10,000 GB | 149.85 USD |

**A user with 1 GB costs 0.015 USD per month**, 0.18 USD per year:

| Users, each with a full 1 GB | Stored | Storage per month |
| ---: | ---: | ---: |
| 1 | 1 GB | 0 USD alone (free 10 GB), 0.015 USD above them |
| 100 | 100 GB | 1.35 USD |
| 1,000 | 1,000 GB | 14.85 USD |
| 10,000 | 10,000 GB | 149.85 USD |

The free 10 GB are subtracted in both tables. Not included: tax, and reads and writes above the free ones.

- [ ] upload-api: make the S3 client configurable for R2 (it has `useSSL: false` and a fixed region) and try it with a test bucket.
- [ ] upload-api passes every download through the VPS (`GET /file/:id`), so R2's free egress does not save the VPS's
  traffic. Let clients download straight from R2, e.g. by short-lived signed addresses.
- [ ] Move the existing files from MinIO.

### Deleting and limits (before registration is opened)

- [x] upload-api: `DELETE /file/:id`, for tokens with `canDelete` signed for the file's folder.
- [ ] Server: delete the files of a deleted message. Only when no other message of the account uses the same file id: equal
  files in one folder are stored once. The token with `canDelete` stays on the server, never goes to a client.
- [ ] Server: delete the files of free accounts after a time (7 days?). For equal files the newest message counts.
  A lifecycle rule of the bucket is not enough: upload-api would go on answering a new upload with the deleted file.
- [ ] A limit of 100 MB per account, and one for the whole server. upload-api has to enforce them too: files go straight to it.
- [ ] Apps: "expires in 3 days", and "expired" instead of an error.
- [ ] Terms, privacy policy, a contact for reporting abuse.

### Pro (last, when somebody wants to pay)

- [ ] Files that do not expire, a bigger limit (still a limit).
- [ ] Payments through a merchant of record (Paddle or similar), which settles VAT.
