# Optional Windows x64 client support. Run from the project root.
$ErrorActionPreference = 'Stop'
$name = 'curl-8.24.0_5-win64-mingw'
$expected = '601c5d07538d7dfe3350f4c73c6ed6a49b21a6cf2c8d072fb609fb1cb8340042'
New-Item -Path build -ItemType Directory -Force | Out-Null
$archive = "build/$name.zip"
Invoke-WebRequest "https://curl.se/windows/dl-8.24.0_5/$name.zip" -OutFile $archive
if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -ne $expected) { throw 'Unexpected curl archive digest' }
Expand-Archive -LiteralPath $archive -DestinationPath build -Force
New-Item -Path build/curl -ItemType Directory -Force | Out-Null
foreach ($item in 'include','lib','bin','COPYING.txt') {
    if (Test-Path -LiteralPath "build/$name/$item") {
        Copy-Item -LiteralPath "build/$name/$item" -Destination build/curl -Recurse -Force
    }
}
if (!(Test-Path build/curl/lib/libcurl.dll.a)) { throw 'Missing import library' }
Write-Output 'Run .\build.bat to enable HTTP workers and HTTPS.'
