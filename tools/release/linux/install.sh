#!/usr/bin/env bash
set -euo pipefail

VERSION="0.1.0"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
PREFIX=""
FORCE_USER=0
ASSUME_YES=0

while [ $# -gt 0 ]; do
    case "$1" in
        --prefix)
            PREFIX="${2:-}"
            shift 2
            ;;
        --user)
            FORCE_USER=1
            shift
            ;;
        -y|--yes)
            ASSUME_YES=1
            shift
            ;;
        -h|--help)
            echo "Usage: $0 [--prefix DIR] [--user] [--yes]"
            exit 0
            ;;
        *)
            echo "Unknown option: $1" >&2
            exit 1
            ;;
    esac
done

if [ -z "$PREFIX" ]; then
    if [ "$FORCE_USER" -eq 0 ] && [ "$(id -u)" -eq 0 ]; then
        PREFIX="/usr/local"
    else
        PREFIX="$HOME/.local"
    fi
fi

BIN_DIR="$PREFIX/bin"
SHARE_DIR="$PREFIX/share/melody"
APP_DIR="$PREFIX/share/applications"

echo "Installing Melody v$VERSION to $PREFIX ..."
mkdir -p "$BIN_DIR" "$SHARE_DIR"

for item in melody lib examples chat-app gemini-web docs-site LICENSE Readme.MD; do
    if [ -e "$SCRIPT_DIR/$item" ]; then
        rm -rf "$SHARE_DIR/$item"
        cp -R "$SCRIPT_DIR/$item" "$SHARE_DIR/$item"
    fi
done
chmod +x "$SHARE_DIR/melody"

cp "$SCRIPT_DIR/uninstall.sh" "$SHARE_DIR/uninstall.sh"
chmod +x "$SHARE_DIR/uninstall.sh"

ln -sf "$SHARE_DIR/melody" "$BIN_DIR/melody"

cat > "$BIN_DIR/melody-chat" <<EOF
#!/usr/bin/env sh
cd "$SHARE_DIR" || exit 1
exec "$SHARE_DIR/melody" run chat-app/server.mdy "\$@"
EOF
chmod +x "$BIN_DIR/melody-chat"

cat > "$BIN_DIR/melody-gemini" <<EOF
#!/usr/bin/env sh
cd "$SHARE_DIR" || exit 1
exec "$SHARE_DIR/melody" run gemini-web/server.mdy "\$@"
EOF
chmod +x "$BIN_DIR/melody-gemini"

cat > "$BIN_DIR/melody-draft" <<EOF
#!/usr/bin/env sh
cd "$SHARE_DIR" || exit 1
exec "$SHARE_DIR/melody" run examples/draft/desktop.mdy "\$@"
EOF
chmod +x "$BIN_DIR/melody-draft"

if mkdir -p "$APP_DIR" 2>/dev/null; then
    cat > "$APP_DIR/melody-chat.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Melody Chat (WebSocket)
Comment=Start the Melody Real-Time WebSocket Chat Server
Exec=$BIN_DIR/melody-chat
Terminal=true
Categories=Development;Network;
EOF
fi

"$BIN_DIR/melody" version
echo "Installed Melody to $SHARE_DIR"
echo "Binary linked at $BIN_DIR/melody"
case ":$PATH:" in
    *":$BIN_DIR:"*) ;;
    *) echo "Add to your shell profile if needed: export PATH=\"$BIN_DIR:\$PATH\"" ;;
esac
