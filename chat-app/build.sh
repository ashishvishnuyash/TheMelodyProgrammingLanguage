#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
gcc -std=c11 -O2 -Wall -Wextra -shared -fPIC -Isrc/core chat-app/ws_server.c -o chat-app/ws_server.mdyext
echo "Built chat-app/ws_server.mdyext"
