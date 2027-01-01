# Melody engineering roadmap

The goal is to let people start with a short script, reuse the same code in applications and compile the parts that benefit from native performance. The implementation stays in C. The command line, parser and language rules should stay consistent across execution modes.

## Current implementation

See [commands and limitations](examples/DEVELOPMENT.md) for reproducible examples.

| Area | Available now | Remaining work |
| --- | --- | --- |
| Runtime and systems | Tracing GC, managed handles, bounded recursive formatting, cycle-aware list comparison, small integer reuse, checked buffers and C extensions | More resource stress tests, stable extension ABI, ownership analysis and hardware drivers |
| Compilation | Typed numeric C output via GCC or Zig's LLVM toolchain. Application builds bundle resolved imports and emit C blocks linked to dynamic operations. | Direct LLVM IR, complete static inference, native specialization of dynamic calls, full parity for optional backends and computed imports |
| Types and concurrency | Runtime interfaces, single-type generics, string-tag enums, equality cases, isolated CPU workers, cancellable HTTP tasks | Exhaustive structural patterns, higher-kinded types, task scheduler and nonblocking suspension |
| Editor and packages | CLI type diagnostics and debugger, local symbol completion, stdio language server, offline registry resolver and source locks | Semantic cross-file indexing, graphical debugger integration, extension-host testing, publisher authentication and hosted registry |
| Web and database | Local HTTP router, client TLS, WebSocket text client, SSR components, middleware, SQLite mapping and dashboard | Concurrent production HTTP server, server TLS, WebSocket server, request streaming and deployment testing |
| Data and ML | Melody training and autograd, two hidden layers, single-head transformer forward pass, data frames, charts, optional vectorized CPU and CUDA matrix operations | Accelerator-resident training, general tensor differentiation, pretrained checkpoint compatibility, large-scale training and distributed datasets |
| Desktop and agents | Win32 and GTK controls, live updates, timer, tool approval and streamed local provider support | Full styling and animation toolkit, macOS UI validation, live provider testing and broader accessibility testing |
| Mobile, games and browser | ARM64 Android library and Apple objects, scalar WebAssembly exports, playable Pulse Court browser demo | Device UI, packaging and signing, on-device verification and a native 3D rendering and audio engine |

## Verification

- The same 42 Melody tests passed on Windows x64 and Ubuntu 24.04 under WSL. The eight Windows [integration tests](tests/integration.py) check standalone applications in clean folders, checker and debugger behavior, native parity, REPL closures, import and call locations, offline package tampering, the web app and a simulated agent exchange.
- [HTTP tests](tests/http.mjs) use local peers to exercise eight simultaneous requests, a binary round trip, timeouts, disconnects, untrusted certificate rejection, streamed responses and cancellation. External model downloads are unnecessary.
- Both desktop builds passed hidden control checks with UTF-8 text and accessible names. WSL printed Mesa graphics warnings. Full visual and assistive technology testing remains open. The archives include the same Draft desktop and ML sources.
- The C client, Node and a browser returned 61 seconds for 201 words and 4.5 for the scale check. Numeric inputs and outputs are passed by value.
- Neural training reproduced all four XOR labels after a JSON round trip. The custom gradient example fit a slope of 3 and intercept of 2. These examples validate implementation behavior on small data.

- The NVIDIA T1200 and CPU paths both fit weights 3 and 2 on the small regression exercise. GCC reported 16-byte vectorization. The two-hidden-layer example reached a summed squared error below 0.01 on four training observations. Attention tests cover stable softmax, masked attention and residual shapes.
- Node tests exercised the WebSocket client and language server. Browser testing confirmed a served ball, a scored return and replay prompt. The mobile builds were inspected for exported symbols only.

## Performance evidence

A follow-up Windows checksum run included Go 1.27.5 and Zig's Clang/LLVM driver. Each implementation returned the same checksum. Rust used the previous optimized object with C input and output because rustc was unavailable. This test preceded the small-integer cache change. Timings include process startup.

| Iterations | Melody GCC | Melody LLVM | C | Rust | Go | Melody interpreter | Python |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 150,000 | 9.30 ms | 9.90 ms | 9.44 ms | 9.20 ms | 13.81 ms | 371.87 ms | 81.49 ms |
| 20,000,000 | 96.95 ms | 111.90 ms | 95.90 ms | 104.63 ms | 99.52 ms | — | — |

### Earlier baseline

One local Windows x64 run using GCC 15.2.0, rustc 1.101.0 and Python 3.12.5. All four implementations read the iteration count at runtime and print the same integer checksum. The Rust function shares its input and output code with the C comparison. The native Melody executable uses generated C. Both C builds use `-O3 -fwrapv`. The optional Rust function uses optimization level 3.

| Iterations | Native Melody | Handwritten C | Rust with C I/O | Melody interpreter | Python |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 150,000 | 7.60 ms | 6.60 ms | 7.50 ms | 76.82 ms | 49.94 ms |
| 20,000,000 | 76.85 ms | 77.36 ms | 86.36 ms | — | — |

Run `python -B benchmarks/run.py` after building Melody. It checks the output of every run against a Python reference, discards one warm-up per program, rotates the run order and reports the median of seven short or nine long samples. The expected checksums are `1253549989` and `892166655`. Compilation time is excluded. Process startup, stdin and stdout are included. The long run compares only native builds. Rust is optional and never links into Melody itself.

These measurements cover a single integer recurrence. Startup costs dominate short runs, machine load varies and the two C results on the longer run are very close. No conclusion about overall language speed, safety, memory use or server throughput follows from this test.

### Local web server

An earlier Windows build with the collector completed 100,000 checked loopback requests from four clients using [server.py](benchmarks/server.py). Throughput was 362.30 requests per second. Latencies were 15.263 ms at p50, 17.959 ms at p95 and 19.394 ms at p99. Resident memory sampled every 5,000 requests ranged from 6.45 to 6.84 MiB and finished at 6.81 MiB. This predates the optional HTTP client and route table. Sampling can miss short peaks. Use the script with psutil to repeat the run.

### Collection and allocation workloads

A single Windows run of `./benchmarks/workloads.ps1` checked each output and measured process elapsed time and peak working set, including startup. Build measurements cover the Melody driver and elapsed time waiting for GCC. Memory excludes child compiler processes.

| Workload | Interpreter ms / MiB | Native build ms / MiB | Native run ms / MiB |
| --- | --- | --- | --- |
| 50,000 array updates | 220.52 / 7.72 | 331.47 / 7.48 | 106.26 / 3.32 |
| 50,000 record calls | 321.30 / 7.90 | 324.84 / 8.04 | 106.22 / 2.55 |
| 10,000 JSON round trips | 106.80 / 7.52 | Unsupported | Unsupported |

These short examples are sensitive to launch overhead and system load. Native optimization may eliminate intermediate allocations. Measure a representative project before drawing performance conclusions.
