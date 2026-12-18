#!/usr/bin/env bash
# Shared helpers: narrated steps, logs in logs/, background processes with pid files.
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SERVER_DIR="$ROOT_DIR/server"
DESKTOP_DIR="$ROOT_DIR/desktop"
LOG_DIR="$ROOT_DIR/logs"
mkdir -p "$LOG_DIR"

case "$(uname -s)" in
  MINGW* | MSYS* | CYGWIN*) PLATFORM=windows ;;
  Darwin) PLATFORM=macos ;;
  *) PLATFORM=unsupported ;;
esac

step() { echo "→ $*"; }
ok() { echo "✔ $*"; }
fail() {
  echo "✘ $*" >&2
  exit 1
}

[[ -f "$SERVER_DIR/.env" ]] || { cp "$SERVER_DIR/.env.example" "$SERVER_DIR/.env" && ok "Created server/.env from .env.example"; }

# Reads one value from server/.env without executing the file.
envval() { grep -E "^$1=" "$SERVER_DIR/.env" | tail -n1 | cut -d= -f2- | tr -d '\r' || true; }

# The port of an address such as http://localhost:4100
port_of() { echo "${1##*:}" | tr -dc '0-9'; }

answers() { curl --silent --output /dev/null --max-time 2 "$1"; }

# wait_http <url> <seconds> <name> <log file>
wait_http() {
  for _ in $(seq 1 "$2"); do
    answers "$1" && { ok "$3 answers on $1"; return 0; }
    sleep 1
  done
  fail "$3 does not answer on $1 after $2 s; see $4"
}

# start_background <name> <url to wait for> <folder> <command...>
start_background() {
  local name="$1" url="$2" folder="$3" log="$LOG_DIR/$1.log"
  shift 3
  if answers "$url"; then
    ok "$name already runs on $url"
    return 0
  fi
  step "Start $name (log: $log)"
  (cd "$folder" && exec "$@") >"$log" 2>&1 &
  echo $! >"$LOG_DIR/$name.pid"
  wait_http "$url" 40 "$name" "$log"
}

stop_background() {
  local pid_file="$LOG_DIR/$1.pid" pid
  [[ -f "$pid_file" ]] || { ok "$1 is not running"; return 0; }
  pid="$(cat "$pid_file")"
  if [[ "$PLATFORM" == windows ]]; then
    # $! is Git Bash's own pid; Windows knows the process under another number.
    pid="$(cat "/proc/$pid/winpid" 2>/dev/null || true)"
    [[ -z "$pid" ]] || taskkill //PID "$pid" //T //F >/dev/null 2>&1 || true
  else
    kill "$pid" 2>/dev/null || true
  fi
  rm -f "$pid_file"
  ok "$1 stopped"
}

ensure_node_modules() {
  [[ -d "$1/node_modules" ]] && return 0
  step "npm install in $1"
  (cd "$1" && npm install --no-fund --no-audit) >"$LOG_DIR/npm-install.log" 2>&1 || fail "npm install failed; see $LOG_DIR/npm-install.log"
}

# Docker Desktop is not always on Git Bash's PATH, nor running.
ensure_docker() {
  local desktop="/c/Program Files/Docker/Docker"
  command -v docker >/dev/null || export PATH="$PATH:$desktop/resources/bin"
  command -v docker >/dev/null || fail "Docker is not installed"
  docker info >/dev/null 2>&1 && return 0
  step "Start Docker Desktop"
  if [[ "$PLATFORM" == windows ]]; then "$desktop/Docker Desktop.exe" >/dev/null 2>&1 & else open -a Docker; fi
  for _ in $(seq 1 60); do
    docker info >/dev/null 2>&1 && { ok "Docker is ready"; return 0; }
    sleep 2
  done
  fail "Docker did not start"
}
