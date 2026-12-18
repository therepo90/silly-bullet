#!/usr/bin/env bash
# Checks everything: server typecheck and tests, desktop build and tests, and an end-to-end test in which app windows
# talk through real Postgres and upload-api. Usage: scripts/selftest.sh
# The end-to-end test gets its own server, database and fake mailer: it never sends mail nor touches your messages.
source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"
[[ "$PLATFORM" != unsupported ]] || fail "Only Windows (Git Bash) and macOS are supported"
ensure_node_modules "$SERVER_DIR"

TEST_SERVER=http://localhost:4110
TEST_MAILER=http://localhost:4111
TEST_DATABASE=sillybullet_test

"$ROOT_DIR/scripts/deps.sh"
"$ROOT_DIR/scripts/upload-api.sh"

step "Server typecheck, server tests and the desktop build, in parallel"
(cd "$SERVER_DIR" && npm run typecheck) >"$LOG_DIR/typecheck.log" 2>&1 &
typecheck=$!
(cd "$SERVER_DIR" && npm test) >"$LOG_DIR/server-test.log" 2>&1 &
server_tests=$!
"$ROOT_DIR/scripts/build.sh" debug &
build=$!
wait "$typecheck" || fail "Typecheck failed; see $LOG_DIR/typecheck.log"
wait "$server_tests" || fail "Server tests failed; see $LOG_DIR/server-test.log"
ok "Server typecheck and tests pass"
wait "$build" || fail "Desktop build failed"

stop_test_servers() {
  stop_background test-server
  stop_background test-mailer
}
trap stop_test_servers EXIT
stop_test_servers >/dev/null # left over from an interrupted run
docker compose -f "$SERVER_DIR/docker-compose.yml" exec -T postgres \
  createdb -U sillybullet "$TEST_DATABASE" >/dev/null 2>&1 || true # exists already
export MAILER_URL="$TEST_MAILER/api/google/send-email" MAILER_PASSWORD=selftest
start_background test-mailer "$TEST_MAILER/" "$SERVER_DIR" node --import tsx src/dev/fake-mailer.main.ts
export PORT="$(port_of "$TEST_SERVER")" DATABASE_URL="postgres://sillybullet:sillybullet@localhost:5491/$TEST_DATABASE"
export DATABASE_SCHEMA=silly_bullet ALLOWED_EMAILS='*' AUTH_RATE_LIMIT=1000
start_background test-server "$TEST_SERVER/health" "$SERVER_DIR" \
  node --env-file-if-exists=.env --import tsx src/server.main.ts

step "Desktop tests, with the end-to-end test"
export SILLYBULLET_E2E_SERVER="$TEST_SERVER" SILLYBULLET_E2E_INBOX="$TEST_MAILER/mails"
(cd "$DESKTOP_DIR" && ctest --preset "$PLATFORM-debug" --parallel 5) >"$LOG_DIR/desktop-test.log" 2>&1 ||
  fail "Desktop tests failed; see $LOG_DIR/desktop-test.log"
ok "All checks pass"
