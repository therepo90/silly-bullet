#!/usr/bin/env bash
# Checks the desktop sources with clang-tidy (rules in desktop/.clang-tidy). Usage: scripts/tidy.sh
source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"

TIDY="${CLANG_TIDY:-/c/Program Files/Microsoft Visual Studio/18/Community/VC/Tools/Llvm/x64/bin/clang-tidy.exe}"
[[ -x "$TIDY" ]] || TIDY="$(command -v clang-tidy || true)"
[[ -n "$TIDY" ]] || fail "clang-tidy not found (set CLANG_TIDY)"

cd "$DESKTOP_DIR"
QT_INCLUDE="$(echo deps/qt-*/include)"
FLAGS=(-std=c++20 -x c++ -Isrc "-isystem$QT_INCLUDE" -DUNICODE -D_UNICODE -DWIN32 -D_WIN64)
for module in QtCore QtGui QtWidgets QtNetwork QtConcurrent; do FLAGS+=("-isystem$QT_INCLUDE/$module"); done

# main.cpp needs definitions from CMake; the Mac file needs a Mac; tests follow Qt Test's own idioms.
step "clang-tidy, four files at a time (log: $LOG_DIR/tidy.log)"
if find src/core src/ui src/platform -name '*.cpp' ! -name '*.test.cpp' ! -name '*_mac.cpp' -print0 |
  xargs -0 -P 4 -I{} "$TIDY" --quiet {} -- "${FLAGS[@]}" >"$LOG_DIR/tidy.log" 2>&1; then
  ok "clang-tidy found nothing"
else
  fail "clang-tidy found problems; see $LOG_DIR/tidy.log"
fi
