#!/usr/bin/env bash
set -euo pipefail

VERSION="${1:-0.1.0}"
MELODY_BIN="${2:-}"
WS_EXT="${3:-}"
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"

if [ -z "$MELODY_BIN" ]; then
    if [ -x "build/linux/melody" ]; then
        MELODY_BIN="build/linux/melody"
    elif [ -x "build/melody" ]; then
        MELODY_BIN="build/melody"
    else
        echo "Error: missing Linux melody binary (build/linux/melody or build/melody)" >&2
        exit 1
    fi
fi

is_elf() {
    python3 -c 'import sys; d=open(sys.argv[1],"rb").read(4); sys.exit(0 if d==b"\x7fELF" else 1)' "$1"
}

if ! is_elf "$MELODY_BIN"; then
    echo "Error: $MELODY_BIN is not a Linux ELF binary" >&2
    exit 1
fi

if [ -n "$WS_EXT" ] && [ -f "$WS_EXT" ] && ! is_elf "$WS_EXT"; then
    echo "Error: $WS_EXT is not a Linux ELF extension" >&2
    exit 1
fi

mkdir -p "$ROOT/build/release"
WORK="$(mktemp -d "/tmp/melody-linux-pkg.XXXXXX")"
trap 'rm -rf "$WORK"' EXIT

TAR_STAGE="$WORK/Melody-$VERSION-linux-x86_64"
mkdir -p "$TAR_STAGE/examples" "$TAR_STAGE/chat-app" "$TAR_STAGE/gemini-web"

cp "$MELODY_BIN" "$TAR_STAGE/melody"
chmod 755 "$TAR_STAGE/melody"

cp -R lib LICENSE Readme.MD "$TAR_STAGE/"
if [ -d docs-site ]; then
    cp -R docs-site "$TAR_STAGE/"
fi
cp -R examples/hello.mdy examples/features.mdy examples/application.mdy examples/dashboard.mdy examples/ml examples/draft "$TAR_STAGE/examples/"

for f in server.mdy store.mdy client.mdy index.html ws_server.c build.sh README.md; do
    if [ -f "chat-app/$f" ]; then
        cp "chat-app/$f" "$TAR_STAGE/chat-app/$f"
    fi
done
if [ -n "$WS_EXT" ] && [ -f "$WS_EXT" ]; then
    cp "$WS_EXT" "$TAR_STAGE/chat-app/ws_server.mdyext"
    chmod 755 "$TAR_STAGE/chat-app/ws_server.mdyext"
elif [ -f "chat-app/ws_server.mdyext" ] && is_elf "chat-app/ws_server.mdyext"; then
    cp "chat-app/ws_server.mdyext" "$TAR_STAGE/chat-app/ws_server.mdyext"
    chmod 755 "$TAR_STAGE/chat-app/ws_server.mdyext"
fi

# Never bundle local .env secrets
for f in server.mdy index.html README.md; do
    if [ -f "gemini-web/$f" ]; then
        cp "gemini-web/$f" "$TAR_STAGE/gemini-web/$f"
    fi
done

cp tools/release/linux/install.sh "$TAR_STAGE/install.sh"
cp tools/release/linux/uninstall.sh "$TAR_STAGE/uninstall.sh"
chmod 755 "$TAR_STAGE/install.sh" "$TAR_STAGE/uninstall.sh"

# Normalize permissions cleanly in native /tmp ext4 before archiving
find "$TAR_STAGE" -type d -exec chmod 755 {} +
find "$TAR_STAGE" -type f ! -name melody ! -name '*.sh' ! -name '*.mdyext' -exec chmod 644 {} +

TAR_OUT="$ROOT/build/release/Melody-$VERSION-linux-x86_64.tar.gz"
tar -czf "$TAR_OUT" -C "$WORK" "Melody-$VERSION-linux-x86_64"

# Build Debian/Ubuntu .deb package cleanly via dpkg-deb
DEB_OUT="$ROOT/build/release/melody_${VERSION}_amd64.deb"
if command -v dpkg-deb >/dev/null 2>&1; then
    DEB_STAGE="$WORK/deb"
    mkdir -p "$DEB_STAGE/DEBIAN" "$DEB_STAGE/usr/local/bin" "$DEB_STAGE/usr/local/share/melody" "$DEB_STAGE/usr/local/share/applications"

    cp -a "$TAR_STAGE/." "$DEB_STAGE/usr/local/share/melody/"
    ln -s "/usr/local/share/melody/melody" "$DEB_STAGE/usr/local/bin/melody"

    cat > "$DEB_STAGE/usr/local/bin/melody-chat" <<'EOF'
#!/usr/bin/env sh
cd /usr/local/share/melody || exit 1
exec /usr/local/share/melody/melody run chat-app/server.mdy "$@"
EOF
    chmod 755 "$DEB_STAGE/usr/local/bin/melody-chat"

    cat > "$DEB_STAGE/usr/local/bin/melody-gemini" <<'EOF'
#!/usr/bin/env sh
cd /usr/local/share/melody || exit 1
exec /usr/local/share/melody/melody run gemini-web/server.mdy "$@"
EOF
    chmod 755 "$DEB_STAGE/usr/local/bin/melody-gemini"

    cat > "$DEB_STAGE/usr/local/share/applications/melody-chat.desktop" <<'EOF'
[Desktop Entry]
Type=Application
Name=Melody Chat (WebSocket)
Comment=Start the Melody Real-Time WebSocket Chat Server
Exec=/usr/local/bin/melody-chat
Terminal=true
Categories=Development;Network;
EOF
    chmod 644 "$DEB_STAGE/usr/local/share/applications/melody-chat.desktop"

    INST_KB=$(du -sk "$DEB_STAGE/usr" | awk '{print $1}')
    cat > "$DEB_STAGE/DEBIAN/control" <<EOF
Package: melody
Version: $VERSION
Section: devel
Priority: optional
Architecture: amd64
Installed-Size: $INST_KB
Depends: libc6, libcurl4t64 | libcurl4, libgtk-3-0t64 | libgtk-3-0
Maintainer: Melody Programming Language
Description: Melody Programming Language runtime, stdlib, chat server, and docs
 Melody is a C-implemented programming language with interpreter, native compiler,
 SQLite, libcurl HTTPS/WebSocket client, GTK 3 UI, and bundled web applications.
EOF
    chmod 644 "$DEB_STAGE/DEBIAN/control"

    dpkg-deb --root-owner-group --build "$DEB_STAGE" "$DEB_OUT" >/dev/null
    echo "Built Linux installers:"
    echo " - $DEB_OUT"
    echo " - $TAR_OUT"
else
    echo "Built Linux installer tarball (dpkg-deb not found, skipped .deb):"
    echo " - $TAR_OUT"
fi
