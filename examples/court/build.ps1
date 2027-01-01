$ErrorActionPreference='Stop'
$code = & .\build\melody.exe export-c examples/court/physics.mdy
if ($LASTEXITCODE) { throw 'Cannot export physics' }
$code | Set-Content build/court.c -Encoding ascii
& .\build\toolchain\ziglang\zig.exe cc -target wasm32-freestanding -O3 -fwrapv -nostdlib '-Wl,--no-entry' '-Wl,--export=mdy_project' '-Wl,--export=mdy_step' '-Wl,--export=mdy_bounce' '-Wl,--export=mdy_contact' '-Wl,--export=mdy_deflect' '-Wl,--export=mdy_pace' '-Wl,--export=mdy_clamp' build/court.c -o build/court.wasm
if ($LASTEXITCODE) { throw 'Cannot compile WebAssembly' }
$bytes = [Convert]::ToBase64String([IO.File]::ReadAllBytes((Resolve-Path build/court.wasm)))
(Get-Content examples/court/index.html -Raw).Replace('MELODY_WASM',$bytes) | Set-Content build/court.html -Encoding utf8
node -e "const a=new WebAssembly.Instance(new WebAssembly.Module(require('fs').readFileSync('build/court.wasm'))).exports; if(a.mdy_project(3,9)!==100 || a.mdy_bounce(3.9,2)!==-2 || !a.mdy_contact(0,0) || a.mdy_contact(2,0)) process.exit(1)"
if ($LASTEXITCODE) { throw 'Physics tests failed' }
