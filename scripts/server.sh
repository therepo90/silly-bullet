#!/usr/bin/env bash
# Runs the SillyBullet server in the background. Usage: scripts/server.sh [stop]
source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"

if [[ "${1:-}" == stop ]]; then
  stop_background server
  exit 0
fi

ensure_node_modules "$SERVER_DIR"
start_background server "http://localhost:$(envval PORT)/health" "$SERVER_DIR" \
  node --use-system-ca --env-file-if-exists=.env --import tsx src/server.main.ts
