#!/usr/bin/env bash
# Deploys the server to CapRover: the last commit on main, not the working tree. Needs CAPROVER_PW.
# Run by the owner only. Usage: scripts/deploy.sh
source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"

: "${CAPROVER_PW:?Set CAPROVER_PW first}"
cd "$ROOT_DIR"
[[ -z "$(git status --porcelain -- server captain-definition .dockerignore)" ]] ||
  echo "! Uncommitted changes in server/ will NOT be deployed"
step "Typecheck"
(cd "$SERVER_DIR" && npm run typecheck) >"$LOG_DIR/typecheck.log" 2>&1 || fail "Typecheck failed; see $LOG_DIR/typecheck.log"
step "Deploy $(git log --oneline -1 main)"
caprover deploy -a silly-bullet-api -b main -n captain-01 -p "$CAPROVER_PW"
