#!/usr/bin/env bash
# Runs the owner's upload-api locally for SillyBullet, without changing a file in it. Usage: scripts/upload-api.sh [stop]
# The variables below win over upload-api's own .env (dotenv never overrides), so its real secrets are not needed.
source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"

UPLOAD_API_DIR="${UPLOAD_API_DIR:-$(cd "$ROOT_DIR/../.." && pwd)/upload-api}"
URL="$(envval UPLOAD_API_URL)"

if [[ "${1:-}" == stop ]]; then
  stop_background upload-api
  exit 0
fi

# upload-api does not start on Node 25+ (its old jsonwebtoken needs the removed SlowBuffer): take 22 or 20 from nvm.
older_node() {
  local candidate nvm_dir
  if command -v cygpath >/dev/null && [[ -n "${NVM_HOME:-}" ]]; then nvm_dir="$(cygpath "$NVM_HOME")"; else nvm_dir="${NVM_DIR:-$HOME/.nvm}/versions/node"; fi
  for candidate in "${UPLOAD_API_NODE:-}" "$nvm_dir"/v22.*/node.exe "$nvm_dir"/v22.*/bin/node "$nvm_dir"/v20.*/node.exe "$nvm_dir"/v20.*/bin/node; do
    [[ -x "$candidate" ]] && { echo "$candidate"; return 0; }
  done
  fail "upload-api needs Node 22 or 20: nvm install 22 (or set UPLOAD_API_NODE)"
}

[[ -f "$UPLOAD_API_DIR/package.json" ]] || fail "upload-api not found in $UPLOAD_API_DIR (set UPLOAD_API_DIR)"
[[ "$URL" == http://localhost:* ]] || { ok "UPLOAD_API_URL is $URL, nothing to run locally"; exit 0; }
ensure_docker
ensure_node_modules "$UPLOAD_API_DIR"

# Its containers have fixed names; start the existing ones rather than letting compose recreate them.
step "Start upload-api's MinIO and Postgres"
docker start minio local_upload-api-pgdb >"$LOG_DIR/upload-api-deps.log" 2>&1 ||
  (cd "$UPLOAD_API_DIR" && docker compose up -d) >>"$LOG_DIR/upload-api-deps.log" 2>&1 ||
  fail "MinIO or Postgres did not start; see $LOG_DIR/upload-api-deps.log"
wait_http http://localhost:9000/minio/health/live 40 MinIO "$LOG_DIR/upload-api-deps.log"

export APP_PORT="$(port_of "$URL")" UPLOAD_SERVING_API="$URL" NODE_ENV=development
export ALLOWED_CLIENT_ID="$(envval UPLOAD_API_CLIENT_ID)" JWT_SECRET="$(envval UPLOAD_API_JWT_SECRET)"
export SENTRY_DSN="http://local@localhost:9/1" # local errors stay out of the real Sentry
start_background upload-api "$URL/" "$UPLOAD_API_DIR" "$(older_node)" --import tsx src/index.ts
