#!/usr/bin/env bash
# Builds the desktop app; fetches Qt first when it is missing. Usage: scripts/build.sh [debug|release]
source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"

CONFIG="${1:-release}"
[[ "$CONFIG" == debug || "$CONFIG" == release ]] || fail "Unknown configuration: $CONFIG (debug|release)"
[[ "$PLATFORM" != unsupported ]] || fail "Only Windows (Git Bash) and macOS are supported"
command -v cmake >/dev/null || fail "cmake is not on PATH"
"$ROOT_DIR/scripts/qt.sh"

LOG="$LOG_DIR/build.log"
cd "$DESKTOP_DIR"
step "Build the desktop app, $CONFIG (log: $LOG)"
{ cmake --preset "$PLATFORM" && cmake --build --preset "$PLATFORM-$CONFIG" --parallel; } >"$LOG" 2>&1 ||
  fail "Build failed (is SillyBullet still open?); see $LOG"
ok "Built in desktop/build/$PLATFORM"
