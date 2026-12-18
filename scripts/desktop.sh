#!/usr/bin/env bash
# Builds the desktop app and starts it against the local stack (scripts/dev.sh). Usage: scripts/desktop.sh [debug|release] [app options, e.g. --server https://…]
source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"

CONFIG="${1:-release}"
[[ $# -eq 0 ]] || shift
"$ROOT_DIR/scripts/build.sh" "$CONFIG"

FOLDER="$([[ "$CONFIG" == debug ]] && echo Debug || echo Release)"
if [[ "$PLATFORM" == windows ]]; then
  APP="$DESKTOP_DIR/build/windows/$FOLDER/sillybullet.exe"
else
  APP="$DESKTOP_DIR/build/macos/$FOLDER/sillybullet.app/Contents/MacOS/sillybullet"
fi
[[ -x "$APP" ]] || fail "Not found: $APP"
"$APP" --server "http://localhost:$(envval PORT)" "$@" &
ok "SillyBullet started"
