# Building and debugging Melody programs

Run from the repository root. Use `./build/melody` on Linux. The portable archives include the runtime and examples. Building applications requires the source checkout, GCC, pthreads and the SQLite object from the local build.

## Execution modes

```powershell
.\build\melody.exe run examples/application.mdy
.\build\melody.exe check examples/application.mdy
.\build\melody.exe debug examples/application.mdy
.\build\melody.exe build examples/typed.mdy -o build/typed.exe
.\build\melody.exe build examples/typed.mdy -o build/typed-llvm.exe --llvm
.\build\melody.exe build examples/application.mdy -o build/application.exe --app
.\build\application.exe
.\build\melody.exe build examples/ml/tensor.mdy -o build/train-xor.exe --app
.\build\train-xor.exe
```

The numeric compiler generates typed C for GCC. The LLVM option sends that C through Zig's Clang/LLVM driver. Use Zig on PATH or the Windows copy in `build/toolchain/ziglang`. Compiler optimizations such as inlining and constant folding come from the host compiler.

Application mode emits C statement blocks and retains precompiled syntax metadata with direct callbacks to dynamic runtime operations. The executable includes the garbage collector and runtime. It supports classes, exceptions, dynamic collections, closures and up to 256 source modules, including the entry point. Literal imports resolved at build time are bundled. Computed imports and unresolved optional dependencies still need runtime files. Local source paths can appear in diagnostics. Native extensions, input data and assets stay separate. The trainer writes `build/xor.json` relative to the working directory. Create a writable `build` directory when moving the executable. The application linker currently selects basic HTTP and the default UI. Use the interpreter build for libcurl or Linux GTK.

## Language features

```text
enum State { Ready, Waiting }
interface Named { name: string }
fn first<T>(x: T, y: T): T { return x }
fn describe(item: Named, state: State) {
    match (state) {
        case State.Ready { return item.name + " ready" }
        else { return "Waiting" }
    }
}
print(describe({"name":"Melody"}, State.Ready))
```

Enums use named string tags. Interfaces check required fields or method types on binding. A generic function binds one type parameter to the outer runtime type of its first matching argument on each call. Match evaluates the subject once and compares each case for equality in source order. See [application.mdy](application.mdy).

```text
fn square(n: int): int { return n * n }
let a = async(square, 12)
let b = async(square, 5)
print(await(a) + await(b))
```

CPU tasks use separate native threads and heaps. Pass data explicitly. Workers take one argument, can call themselves and can import math and JSON. They have no captured environment. Values cross the boundary as finite, acyclic JSON data with string keys. Up to 16 CPU jobs may be outstanding. Use `import("task")` for `spawn`, `join`, `ready` and `cancel`. Cancellation interrupts execution at expression boundaries. Await blocks the caller. Keep task handles reachable until joined. Collection cancels and joins abandoned workers. These threads share process resources.

## Developer tools

- The checker inspects literals, annotations and direct calls without executing imports or scripts. Unknown expressions stay dynamic. In the debugger use `s` to step, `b 12` to run to a statement at line 12, `p answer` to inspect a variable and `c` to continue.
- Install the generated VSIX for same-file symbols, definitions, completion and hover. Set the machine-level `melody.compiler` option to an absolute trusted compiler path for diagnostics on save in trusted workspaces. Other editors can launch `node editor/vscode/server.js` over stdio. This basic language server uses textual declarations and full-document synchronization.
- Run `.\build\melody.exe tools/resolve.mdy --index examples/registry.json --manifest examples/offline/melody.json --out build/resolved` with a fresh output directory. The local resolver tries newer versions first and backtracks across transitive dependencies. It checks single-file releases against the trusted index. Review the sources, run `.\build\melody.exe tools/packages.mdy --project build/resolved --lock`, then repeat without `--lock` to verify.

## Data and hardware

[deep.mdy](ml/deep.mdy) trains two hidden layers with scalar automatic differentiation. [transformer.mdy](../lib/ml/transformer.mdy) implements stable softmax, scaled dot-product attention and a single-head forward block with optional causal masking, residual normalization and feed-forward projections. Supply the weight matrices yourself.

The optional [tensor extension](../platform/tensor/tensor.c) provides double-precision matrices, shared row views and CPU or CUDA matrix multiplication. The default [ML library](ml/README.md) works independently.

```powershell
.\platform\tensor\build.ps1
.\build\melody.exe examples/accelerated.mdy
# With a compatible NVIDIA driver and CUDA toolkit
.\platform\tensor\build.ps1 -Cuda
.\build\melody.exe examples/accelerated.mdy --gpu
```

The GPU version needs the toolkit's NVRTC DLL on PATH. Its kernel compiles on first use and transfers data for each multiplication. Training logic lives in Melody. Only load trusted extensions, which have native process access.

## Applications

- Run `.\build\melody.exe examples/dashboard.mdy` and open [the dashboard](http://127.0.0.1:8792/). The page and `/data` use the same temporary SQLite records. Inspect [site.mdy](../lib/site.mdy), [orm.mdy](../lib/orm.mdy) and [frame.mdy](../lib/frame.mdy) for middleware, escaped HTML, bar charts, record operations, filtering, joins, statistics and correlation.
- A WebSocket-enabled curl build provides `http.ws_open(url)`, `http.ws_send(socket,text)`, `http.ws_read(socket)` and `http.ws_close(socket)`. Text is limited to 65,535 bytes. The client waits up to five seconds per inactive socket interval. Test with `node tests/socket.mjs`.
- Draft uses a checkbox and timer for live updates. `ui.tick(ms)` schedules event 0. `ui.tick(0)` stops the timer. `ui.next()` returns a control ID on click or null on close.
- Run `.\examples\court\build.ps1` with the local Zig toolchain and Node, then open `build/court.html`. Melody WebAssembly handles movement, collision responses, paddle bounds and perspective projection. JavaScript drives canvas drawing, controls, score and synthesized audio.
- Run `.\tools\mobile.ps1 -Ndk 'path-to-your-ndk'` with the Android NDK and Zig to generate an ARM64 Android shared library, Apple object files and a C header under `build/mobile`. These are components for host applications. Device packaging, platform UI and signing remain separate.
