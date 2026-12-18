#!/usr/bin/env bash
# Downloads the prebuilt Qt (qtbase only) into desktop/deps/. Skips it when it is there. Usage: scripts/qt.sh
source "$(dirname "${BASH_SOURCE[0]}")/lib.sh"

QT_VERSION="6.11.3"
DEPS_DIR="$DESKTOP_DIR/deps"
QT_DIR="$DEPS_DIR/qt-$QT_VERSION-msvc2022_64"
QT_REPO="https://download.qt.io/online/qtsdkrepository/windows_x86/desktop/qt6_6113/qt6_6113_msvc2022_64/qt.qt6.6113.win64_msvc2022_64"
QT_ARCHIVE="6.11.3-0-202610220312qtbase-Windows-Windows_11_24H2-MSVC2022-Windows-Windows_11_24H2-X86_64.7z"

if [[ "$PLATFORM" == macos ]]; then
  [[ -d "$DEPS_DIR/qt-$QT_VERSION-macos" ]] || fail "Put Qt $QT_VERSION for macOS in $DEPS_DIR/qt-$QT_VERSION-macos (not scripted yet)"
  exit 0
fi
[[ -d "$QT_DIR" ]] && exit 0

LOG="$LOG_DIR/qt.log"
ARCHIVE="$DEPS_DIR/downloads/qtbase.7z"
PYTHON="$DEPS_DIR/.python/Scripts/python.exe"
mkdir -p "$DEPS_DIR/downloads"

# HTTPS is intercepted on the owner's machine; --ca-native makes curl trust the Windows certificate store.
step "Download Qt $QT_VERSION (log: $LOG)"
curl --fail --location --silent --show-error --ca-native --output "$ARCHIVE" "$QT_REPO/$QT_ARCHIVE" 2>"$LOG" || fail "Download failed; see $LOG"
expected="$(curl --fail --silent --ca-native "$QT_REPO/$QT_ARCHIVE.sha1" | cut -c1-40)"
[[ "$(sha1sum "$ARCHIVE" | cut -d' ' -f1)" == "$expected" ]] || fail "Qt archive checksum mismatch"

step "Extract Qt (Python's py7zr; Windows' tar cannot read these archives)"
{
  [[ -x "$PYTHON" ]] || py -3 -m venv "$DEPS_DIR/.python"
  "$PYTHON" -m pip install --quiet --disable-pip-version-check py7zr
  "$PYTHON" -c 'import py7zr, sys; py7zr.SevenZipFile(sys.argv[1]).extractall(sys.argv[2])' "$ARCHIVE" "$QT_DIR"
} >>"$LOG" 2>&1 || fail "Extraction failed; see $LOG"
ok "Qt $QT_VERSION in $QT_DIR"
