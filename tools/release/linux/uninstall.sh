#!/usr/bin/env bash
set -euo pipefail

PREFIX="${1:-}"
if [ -z "$PREFIX" ]; then
    SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
    # Expect $PREFIX/share/melody/uninstall.sh
    PREFIX="$(cd "$SCRIPT_DIR/../.." && pwd)"
fi

rm -f "$PREFIX/bin/melody" "$PREFIX/bin/melody-chat" "$PREFIX/bin/melody-gemini" "$PREFIX/bin/melody-draft"
rm -f "$PREFIX/share/applications/melody-chat.desktop"
rm -rf "$PREFIX/share/melody"
echo "Uninstalled Melody from $PREFIX"
