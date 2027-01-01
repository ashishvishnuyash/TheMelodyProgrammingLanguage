# Run after build.bat to package the self-contained Windows runtime.
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path .).Path
$stage = Join-Path $root ('build/package-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path "$stage/build","$stage/examples","$stage/extension" | Out-Null
$sources = Get-ChildItem src -Recurse -Filter *.c | Where-Object { $_.Name -ne 'sqlite3.c' } | Select-Object -ExpandProperty FullName
gcc -std=c11 -O2 -fwrapv -Isrc/core -Isrc/frontend -Isrc/runtime -Isrc/stdlib -Isrc/pm -Isrc/test_runner -Isrc/formatter -Isrc/compiler -o "$stage/build/melody.exe" $sources build/obj/sqlite3.o -lm -lws2_32 -luser32 -lgdi32 -lole32 -static -lwinpthread
if ($LASTEXITCODE) { throw 'Portable Windows build failed' }
Copy-Item -LiteralPath lib,LICENSE -Destination $stage -Recurse
Copy-Item -LiteralPath examples/ml,examples/draft,examples/application.mdy,examples/dashboard.mdy -Destination "$stage/examples" -Recurse
$commands = '@echo off','cd /d "%~dp0"','build\melody.exe examples/draft/desktop.mdy'
$commands | Set-Content -LiteralPath "$stage/Draft.cmd" -Encoding ascii
Push-Location $stage
try {
    & .\build\melody.exe examples/ml/agent.mdy
    if ($LASTEXITCODE) { throw 'Portable training failed' }
    Compress-Archive -LiteralPath build,examples,lib,LICENSE,Draft.cmd -DestinationPath "$root/build/Melody-windows.zip" -Force
} finally { Pop-Location }
Copy-Item -Path editor/vscode/* -Destination "$stage/extension" -Recurse
Copy-Item -LiteralPath LICENSE -Destination "$stage/extension"
Copy-Item -LiteralPath editor/extension.vsixmanifest,'editor/[Content_Types].xml' -Destination $stage
Compress-Archive -LiteralPath "$stage/extension","$stage/extension.vsixmanifest","$stage/[Content_Types].xml" -DestinationPath "$stage/extension.zip"
Copy-Item -LiteralPath "$stage/extension.zip" -Destination build/melody.vsix -Force
