# 0008. Push to phones through Firebase

- Status: Accepted
- Date: 2026-12-19

## Context

A closed app on a phone has no live connection. The mobile project decided for Firebase (its ADR 0002).

## Decision

- A phone's push token is kept with its session and belongs to the last session that sent it.
- After saving a message the server notifies the user's other devices that have a token, through Firebase's HTTP v1 API with a
  service account (`FIREBASE_SERVICE_ACCOUNT`, base64 of its JSON file). It does not wait for the result.
- Without the variable nothing is sent and everything else works. Tokens Firebase no longer knows are forgotten.

## Consequences

- The device name and up to 200 characters of every message pass through Google when this is switched on.
- Edits and deletions do not change a notification that was already shown.
