#!/usr/bin/env bash
# The whole local stack in the background: docker dependencies, upload-api, fake mailer (if used), server.
# Usage: scripts/dev.sh [stop]   Then start the app with scripts/desktop.sh.
source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"
SCRIPTS="$ROOT_DIR/scripts"

if [[ "${1:-}" == stop ]]; then
  for script in server fake-mailer upload-api deps; do "$SCRIPTS/$script.sh" stop; done
  exit 0
fi

for script in deps upload-api fake-mailer server; do "$SCRIPTS/$script.sh"; done
ok "Everything runs. Start the app: ./scripts/desktop.sh"
