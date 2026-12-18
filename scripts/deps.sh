#!/usr/bin/env bash
# The server's dependencies in docker: Postgres and Adminer (its web UI). Usage: scripts/deps.sh [stop]
source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"
ensure_docker

if [[ "${1:-}" == stop ]]; then
  docker compose -f "$SERVER_DIR/docker-compose.yml" stop
  ok "Dependencies stopped (data is kept)"
  exit 0
fi

step "Start Postgres and Adminer"
docker compose -f "$SERVER_DIR/docker-compose.yml" up -d --wait >"$LOG_DIR/deps.log" 2>&1 || fail "docker compose failed; see $LOG_DIR/deps.log"
ok "Postgres on localhost:5491 · Adminer on http://localhost:4102 (sillybullet / sillybullet)"
