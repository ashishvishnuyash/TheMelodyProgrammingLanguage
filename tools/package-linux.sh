#!/bin/sh
set -eu
stage=$(mktemp -d build/package-linux.XXXXXX)
mkdir -p "$stage/build" "$stage/examples"
cp "${1:-build/melody}" "$stage/build/melody"
chmod +x "$stage/build/melody"
cp -R lib LICENSE "$stage/"
cp -R examples/ml examples/draft examples/application.mdy examples/dashboard.mdy "$stage/examples/"
cat > "$stage/Draft" <<'EOF'
#!/bin/sh
cd "$(dirname "$0")" || exit 1
exec ./build/melody examples/draft/desktop.mdy
EOF
chmod +x "$stage/Draft"
(cd "$stage" && ./build/melody examples/ml/agent.mdy)
tar -czf build/Melody-linux.tar.gz -C "$stage" build examples lib LICENSE Draft
