param(
    [string]$Source = 'examples/interop/math.mdy',
    [string]$Ndk = $env:ANDROID_NDK_HOME,
    [string]$Zig = 'build/toolchain/ziglang/zig.exe'
)
$ErrorActionPreference = 'Stop'
if (!$Ndk) {
    $Ndk = (Get-ChildItem -Directory -Path "$env:ANDROID_HOME/ndk" | Sort-Object Name -Descending | Select-Object -First 1).FullName
}
$tools = Join-Path $Ndk 'toolchains/llvm/prebuilt/windows-x86_64/bin'
$prefix = [IO.Path]::GetFileNameWithoutExtension($Source)
New-Item -ItemType Directory -Path build/mobile -Force | Out-Null
$code = & .\build\melody.exe export-c $Source
if ($LASTEXITCODE) { throw 'Expected a portable scalar Melody library' }
$base = "build/mobile/$prefix"
$code | Set-Content -LiteralPath "$base.c" -Encoding ascii
$header = @('#pragma once', 'typedef long long I;') + @($code | Where-Object { $_ -match '^(I|double|int) mdy_\w+\(.*\);' })
$header | Set-Content -LiteralPath "$base.h" -Encoding ascii
& "$tools/clang.exe" --target=aarch64-linux-android24 -O3 -fwrapv -shared -fPIC "$base.c" -o "build/mobile/lib$prefix.so"
if ($LASTEXITCODE) { throw 'Android library build failed' }
& "$tools/llvm-readelf.exe" --dyn-syms "build/mobile/lib$prefix.so" | Select-String 'mdy_'
foreach ($target in 'ios','macos') {
    & $Zig cc -target "aarch64-$target" -O3 -fwrapv -ffreestanding -c "$base.c" -o "$base-$target.o"
    if ($LASTEXITCODE) { throw "Apple object build failed for $target" }
    & "$tools/llvm-nm.exe" "$base-$target.o" | Select-String 'mdy_'
}
