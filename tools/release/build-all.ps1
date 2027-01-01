param(
    [string]$Version = "0.1.0",
    [switch]$Rebuild
)

$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
Push-Location $Root
try {
    $OutDir = Join-Path $Root 'build\release'
    New-Item -ItemType Directory -Path $OutDir -Force | Out-Null

    # 1. Windows installers & VSIX
    & (Join-Path $PSScriptRoot 'build-windows.ps1') -Version $Version -Rebuild:$Rebuild
    if ($LASTEXITCODE -ne 0) { throw 'build-windows.ps1 failed' }

    # 2. Cross-compile Linux WebSocket extension via bundled Zig CC if available
    $LinuxWsExt = Join-Path $OutDir 'ws_server-linux.mdyext'
    $Zig = Join-Path $Root 'build\toolchain\ziglang\zig.exe'
    if (Test-Path -LiteralPath $Zig) {
        & $Zig cc -target x86_64-linux-gnu.2.31 -std=c11 -O2 -shared -fPIC -Isrc/core chat-app/ws_server.c -o $LinuxWsExt
        if ($LASTEXITCODE -ne 0) { throw 'Linux ws_server.mdyext cross-compile failed' }
    }

    # 3. Build Linux .tar.gz and .deb via Ubuntu WSL
    try {
        wsl -d Ubuntu -- bash tools/release/build-linux.sh $Version build/linux/melody build/release/ws_server-linux.mdyext
        if ($LASTEXITCODE -ne 0) { throw 'build-linux.sh failed inside WSL' }
    } finally {
        Remove-Item -LiteralPath $LinuxWsExt -ErrorAction SilentlyContinue
    }

    # 4. Generate SHA256SUMS.txt
    $Assets = Get-ChildItem -LiteralPath $OutDir -File | Where-Object { $_.Name -ne 'SHA256SUMS.txt' } | Sort-Object Name
    $Lines = foreach ($a in $Assets) {
        $h = (Get-FileHash -LiteralPath $a.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
        "$h  $($a.Name)"
    }
    $SumFile = Join-Path $OutDir 'SHA256SUMS.txt'
    $Lines | Set-Content -LiteralPath $SumFile -Encoding ascii
    Write-Host "Wrote checksums: $SumFile"
} finally {
    Pop-Location
}
