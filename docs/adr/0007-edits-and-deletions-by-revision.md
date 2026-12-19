# 0007. Edits and deletions by revision

- Status: Accepted (amends 0001)
- Date: 2026-12-19

## Context

Messages can be edited and deleted. A device that is offline at that moment must learn about it later, and the position in the
event stream was the id of the last message, which an edit does not change.

## Decision

- Every insert, edit and deletion takes the next number of one sequence, the message's `revision`. The history tells the
  current revision, and `GET /api/events?since=<revision>` continues from there with `message` and `deleted` events.
- Deleting empties the row (text, attachment) and keeps it as a marker, so that absent devices hear of it.
- Apps apply a change only when its revision is newer than the one they know for that message, deleted ones included. An edited
  message older than the loaded history is ignored until the user scrolls to it.
- Any device of the account may edit and delete any of its messages.
- `?after=<message id>` stays for apps from before: they get new messages only.

## Consequences

- Files stay in upload-api, which cannot delete. Whoever knows the address of a deleted message's file can still open it.
- Markers of deleted messages accumulate; they are tiny.
