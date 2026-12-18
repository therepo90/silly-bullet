#!/usr/bin/env bash
# Runs the fake mailer when server/.env points at it; its inbox shows the codes. Usage: scripts/fake-mailer.sh [stop]
source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"

if [[ "${1:-}" == stop ]]; then
  stop_background fake-mailer
  exit 0
fi

URL="$(envval MAILER_URL)"
[[ "$URL" == http://localhost:* ]] || { ok "server/.env sends real mails"; exit 0; }
INBOX="$(echo "$URL" | cut -d/ -f1-3)/"
ensure_node_modules "$SERVER_DIR"
start_background fake-mailer "$INBOX" "$SERVER_DIR" node --env-file-if-exists=.env --import tsx src/dev/fake-mailer.main.ts
