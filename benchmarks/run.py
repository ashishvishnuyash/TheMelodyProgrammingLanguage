"""Run from the repository root. Timings include process startup and I/O."""
from pathlib import Path
from statistics import median
from time import perf_counter_ns
import os
import shutil
import subprocess
import sys

from checksum import checksum

build = Path("build").resolve()
suffix = ".exe" if os.name == "nt" else ""
melody = build / ("melody" + suffix)
native = build / ("checksum" + suffix)
reference = build / ("checksum-c" + suffix)


def run(command, n):
    start = perf_counter_ns()
    proc = subprocess.run(command, input=f"{n}\n", capture_output=True, text=True, timeout=60, check=True)
    return int(proc.stdout.strip()), (perf_counter_ns() - start) / 1_000_000


def compare(commands, n, rounds):
    expected = checksum(n)
    samples = {name: [] for name in commands}
    order = list(commands)
    for sample in range(rounds + 1):
        for name in order:
            result, ms = run(commands[name], n)
            if result != expected:
                raise RuntimeError(f"{name} returned {result}, expected {expected}")
            if sample:
                samples[name].append(ms)
        order = order[1:] + order[:1]
    print(f"{n:,} iterations, checksum {expected}, median of {rounds} runs including startup")
    for name, values in samples.items():
        print(f"  {name:22} {median(values):8.2f} ms")


if __name__ == "__main__":
    subprocess.run([melody, "build", "benchmarks/checksum.mdy", "-o", native], check=True)
    subprocess.run(["gcc", "-std=c11", "-O3", "-fwrapv", "benchmarks/checksum.c", "-o", reference], check=True)
    fast = {"Melody native": [native], "C": [reference]}
    go = shutil.which("go") or build / "toolchain" / "go" / "bin" / ("go"+suffix)
    if Path(go).is_file():
        program = build / ("checksum-go"+suffix)
        print(subprocess.check_output([go, "version"], text=True).strip())
        subprocess.run([go,"build","-o",program,"benchmarks/checksum.go"], check=True)
        fast["Go"] = [program]
    if shutil.which("zig") or (build/"toolchain/ziglang/zig.exe").exists():
        llvm = build / ("checksum-llvm"+suffix)
        subprocess.run([melody, "build", "benchmarks/checksum.mdy", "-o", llvm, "--llvm"],check=True)
        fast["Melody LLVM"] = [llvm]
    if shutil.which("rustc"):
        rust = build / ("checksum-rust" + suffix)
        obj = build / "rust-bench.o"
        print(subprocess.check_output(["rustc", "--version"], text=True).strip())
        subprocess.run(["rustc", "--crate-type=lib", "--emit=obj", "-C", "opt-level=3",
                        "-C", "panic=abort", "benchmarks/checksum.rs", "-o", obj], check=True)
        subprocess.run(["gcc", "-O3", "-fwrapv", "-DUSE_RUST", "benchmarks/checksum.c",
                        obj, "-o", rust], check=True)
        fast["Rust (C I/O)"] = [rust]
    elif os.getenv("MELODY_RUST_BENCH_OBJECT"):
        rust = build / ("checksum-rust" + suffix)
        subprocess.run(["gcc","-O3","-fwrapv","-DUSE_RUST","benchmarks/checksum.c",
                        os.environ["MELODY_RUST_BENCH_OBJECT"],"-o",rust],check=True)
        fast["Rust (cached object)"] = [rust]
    else:
        print("Rust comparison skipped (rustc unavailable)")
    print("GCC", subprocess.check_output(["gcc", "-dumpfullversion"], text=True).strip())
    print("Python", sys.version.split()[0])
    compare({**fast, "Melody interpreter": [melody, "benchmarks/checksum.mdy"],
             "Python": [sys.executable, "benchmarks/checksum.py"]}, 150_000, 7)
    compare(fast, 20_000_000, 9)
