$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Push-Location $root
try {
    gcc -std=c11 -O2 -Wall -Wextra -shared -Isrc/core chat-app/ws_server.c -o chat-app/ws_server.mdyext -lws2_32
    if ($LASTEXITCODE -ne 0) { throw "ws_server extension build failed" }
    Write-Host "Built chat-app/ws_server.mdyext"
} finally {
    Pop-Location
}
