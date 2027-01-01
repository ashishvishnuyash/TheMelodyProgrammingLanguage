"""Compile freestanding numeric Melody exports for C and WebAssembly."""
from pathlib import Path
import os, sys, subprocess, shutil, re

out = Path("build/interop")
out.mkdir(exist_ok=True, parents=True)
exe = Path("build/melody.exe" if os.name == "nt" else "build/melody")
src = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("examples/interop/math.mdy")
code = subprocess.check_output([exe, "export-c", src])
base = out/src.stem
c = base.with_suffix(".c")
c.write_bytes(code)
names = re.findall(rb"^(?:I|double|int) (mdy_\w+)\([^)]*\);",code,re.M)
base.with_suffix(".h").write_bytes(b"#pragma once\ntypedef long long I;\n"+b"\n".join(
    line for line in code.splitlines() if re.match(rb"^(?:I|double|int) mdy_\w+\([^)]*\);",line))+b"\n")
if not names:
    raise RuntimeError("No exported functions")
exports = ["-Wl,--export="+name.decode("ascii") for name in names]
shared = base.with_suffix(".dll" if os.name == "nt" else ".so")
subprocess.run(["gcc","-O3","-fwrapv","-fPIC","-shared",c,"-o",shared],check=True)
zig = shutil.which("zig") or Path("build/toolchain/ziglang/zig.exe")
subprocess.run([zig,"cc","-target","wasm32-freestanding","-nostdlib","-O3","-fwrapv",
                "-Wl,--no-entry",*exports,c,"-o",base.with_suffix(".wasm")],check=True)
if len(sys.argv)==1:
    client = out/("client.exe" if os.name=="nt" else "client")
    subprocess.run(["gcc","examples/interop/client.c",shared,"-o",client],check=True)
    subprocess.run([client.resolve()],check=True)
    shutil.copyfile("examples/interop/index.html",out/"index.html")
    subprocess.run(["node","-e","""const data = require('fs').readFileSync('build/interop/math.wasm');
const api = new WebAssembly.Instance(new WebAssembly.Module(data)).exports;
if (api.mdy_reading_seconds(201n)!==61n || api.mdy_scale(1.5,3)!==4.5) process.exit(1);
console.log("Wasm: 61 4.5");"""], check=True)
