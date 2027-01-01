# Melody

Melody is a general-purpose language implemented in C. Use the interpreter for scripts, libraries and applications. Use the experimental native compiler for the supported typed subset.

```text
fn factorial(n) {
    if (n <= 1) { return 1 }
    return n * factorial(n - 1)
}

print("6! =", factorial(6))
```

## Application builds and development tools

See the [development guide](examples/DEVELOPMENT.md) for the new application compiler, Clang/LLVM option, language features, CPU workers, debugger, local registry, data analysis, optional GPU kernels and browser game.

```powershell
.\build\melody.exe check examples/application.mdy
.\build\melody.exe build examples/application.mdy -o build/application.exe --app
.\build\application.exe
```

The expected output is `Melody ready 42`. The default numeric compiler and broader application mode have different tradeoffs. The compiler section below describes the numeric mode.

## Start on Windows

Use PowerShell in the project root with a MinGW-w64 GCC toolchain on `PATH`. SQLite is included. The interpreter and compiler build without Python, Rust or a package download.

```powershell
.\build.bat
.\build\melody.exe run examples/hello.mdy
.\build\melody.exe run examples/features.mdy
.\build\melody.exe help
```

On Linux use `make` and `./build/melody`. Optional flags `GTK=1` and `CURL=1` require GTK 3 development headers with pkg-config and libcurl 7.85+ with pthreads respectively. Use a fresh object directory after changing flags. On Windows, run `.\tools\setup-curl.ps1` before building to opt into the pinned curl distribution. The plain build is sufficient for all the local ML examples.

## Train your own model

Melody's [machine learning library](lib/ml) implements matrix operations, regression, binary and multiclass classification, clustering, neural networks and scalar automatic differentiation in ordinary `.mdy` files. It runs entirely offline. You can add a new model with `ml.register` or define a loss and get gradients with `ml.autograd`.

```text
let ml = import("ml")
let x = [[0,0], [0,1], [1,0], [1,1]]
let model = ml.fit("network", x, [0,1,1,0], {"epochs":500})
ml.save(model, "build/xor.json")
print(ml.predict(ml.load("build/xor.json"), x))
```

```powershell
.\build\melody.exe run examples/ml/tensor.mdy
.\build\melody.exe run examples/ml/analytics.mdy
.\build\melody.exe run examples/ml/predict.mdy
.\build\melody.exe run examples/ml/autograd.mdy
.\build\melody.exe run examples/ml/agent.mdy
```

The [training guide](examples/ml/README.md) explains how to use your own CSV files, change models, define a custom classifier and reuse learned weights. The text agent trains a two-intent classifier from examples and uses it to choose a tool.

## One library, three apps

[Draft](examples/draft) counts whitespace-separated words and UTF-8 bytes. It estimates reading time at 200 words per minute. A single [Melody library](examples/draft/metrics.mdy) powers three interfaces. Run the following examples from the repository root so that imports resolve.

| Interface | Command |
| --- | --- |
| Local web app and JSON API | `.\build\melody.exe run examples/draft/server.mdy` |
| Windows desktop app | `.\build\melody.exe run examples/draft/desktop.mdy` |
| Offline agent demo with a scripted planner | `.\build\melody.exe run examples/draft/agent.mdy --text "A short draft"` |
| Model-driven agent | `.\build\melody.exe run examples/draft/agent.mdy --model <installed-model-name>` |

### Web and networking

Open [the local page](http://127.0.0.1:8787/) after starting the server. HTML, CSS and JavaScript render the browser interface. Edits are sent to Melody on your machine. To call the API directly, run the following in a second terminal.

```powershell
Invoke-RestMethod -Method Post -Uri http://127.0.0.1:8787/api/metrics -ContentType text/plain -Body "Hello Melody"
```

The expected response contains `words = 2`, `bytes = 12` and `seconds = 1`. Use Ctrl+C to stop. The example accepts `--port` and `--limit` and exits after 200 connections by default.

[lib/web.mdy](lib/web.mdy) exposes `serve(port, handler, limit)`. The handler receives `method`, `path`, `headers` and `body` and returns `web.html(text)`, `web.json(value)` or `web.response(status, mime, text)`. It uses the TCP functions in `import("net")`, including `net.timeout(socket, ms)` and `net.send_all(socket, text)`.

Use this server for local development only. It binds to IPv4 loopback, processes one connection at a time, accepts up to 8 KiB of headers and 16 KiB of text body, and closes each connection. It serves plain HTTP. The interpreter automatically collects unreachable objects, including cycles. Use `web.router({"/": {"GET": home}})` to dispatch requests.

The optional libcurl client supports verified HTTPS, connection reuse and up to eight HTTP workers. Start a task with `async("GET", url, null, 5000)` and call `await(task)` for its status, headers, text body and binary bytes. The timeout is in milliseconds. The `http` module also provides `start`, `next_line`, `ready` and `cancel`. Responses are buffered up to 16 MiB, including when read one line at a time. Only those HTTP operations run on worker threads. Use `bytes([0,255])` for binary buffers and parameter lists such as `db.query(conn, "SELECT * FROM items WHERE id=?", [id])` for SQLite values.

### Desktop and AI

[desktop.mdy](examples/draft/desktop.mdy) shows how to create a window with `ui.window`, add labels, an editable text box and a button, and process clicks with `ui.next()`. Closing the window returns `null`. The first implementation supports one window at a time.

[lib/agent.mdy](lib/agent.mdy) takes a planner, a dictionary of callable tools and a goal. Each step requests an allowed tool or provides an answer. The agent stops after four steps and rejects unknown tools. The offline example is deterministic. For the optional external text generation adapter, run Ollama separately with a model that supports JSON responses. Replace `<installed-model-name>` with its name. The adapter uses `http://127.0.0.1:11434/api/generate` and accepts `--port` for a different local port. The supplied tool sends the measured statistics back to the planner. Use trusted local models and tools.

A plain tool callback runs directly. For a tool with side effects, pass a descriptor such as `{"run": edit, "side_effect": true}`. The agent will require `agent.run_approved(planner, tools, goal, approve)` with an approval function that explicitly returns true for the tool name and payload. For streamed Ollama responses use `agent.ollama_stream(model, port, on_chunk, timeout_ms)` with the curl build. Return false from the chunk callback to cancel.

The Win32 and GTK 3 backends share the same single-window vertical layout, `ui.spacing(pixels)` and `ui.accessible(control, name)`. Run `.\tools\package.ps1` after the Windows build to prepare the portable ZIP and editor extension. On Linux use `sh tools/package-linux.sh` after a GTK build. Extract the archive, then launch Draft or run the bundled examples. Linux needs the corresponding shared libraries.

## Write Melody

- Use `#` for line comments and `/* ... */` for block comments. Semicolons are optional after ordinary statements. C-style `for` headers use semicolons.
- Values include integers, floats, strings, booleans, `null`, lists, dictionaries, functions, classes and objects. `len(text)` measures bytes.
- Use `let x = value` to bind a name in the current function or module. Ordinary `x = value` updates the nearest existing binding, or creates one locally. Blocks share their enclosing scope.
- Use `if`, `elif`, `else`, `while`, `for`, `break`, `continue` and `return`. Functions can capture outer variables. `try`, `catch` and `throw` handle runtime errors.
- For two integers, `/` and `//` both truncate toward zero. With floating-point operands, `//` rounds down. `**` is exponentiation. See [features.mdy](examples/features.mdy) and [fibonacci.mdy](examples/fibonacci.mdy).

```text
let scores = [10, 20, 30]
let total = 0
for (score in scores) {
    total += score
}
let report = {"total": total, "count": len(scores)}
print(report.total)
```

### Create a library

Save this as `math_tools.mdy`.

```text
fn double(n) { return n * 2 }
return {"double": double}
```

Import it in a second file or in the REPL.

```text
let tools = import("math_tools.mdy")
print(tools.double(21))
```

A final top-level `return` opts into a private module scope. Return a dictionary of public functions and values. Each import creates a fresh instance. Older files without a final return still run in the caller's scope. Built-ins resolve first. Package directories and files resolve relative to the importing source, then the working directory. Bare names can also load `lib/<name>/main.mdy` or `lib/<name>.mdy` from the working directory. Parsed modules are cached and import cycles raise an error. Imported code runs with the same permissions as its caller.

Other useful modules include `file`, `path`, `time`, `json`, `sqlite`, `http`, `cli` and `regex`. Use `melody init` to create a package manifest, `melody fmt <file>` to format a script and `melody test <path>` for test discovery.

### Offline projects and editor support

Use the [offline example](examples/offline) for a flat source tree with vendored dependencies. `requires` in melody.json specifies an exact version, caret range or tilde range for three-component releases. The tool checks transitive requirements, normalizes CRLF and pins the manifests and Melody sources using SHA-256. Generate a lock only after reviewing the local files. Verification is a separate step. It checks for changes to pinned source, without authenticating the publisher or fetching files.

```powershell
.\build\melody.exe tools/packages.mdy --project examples/offline
.\build\melody.exe examples/offline/main.mdy
# After intentionally changing trusted sources, regenerate with --lock.
```

The [VS Code extension](editor/vscode) supports syntax highlighting, same-file declarations, hovers and definitions. Install `build/melody.vsix` via **Extensions → Install from VSIX**. Its hints use line patterns and may miss multiline declarations and shadowing.

## Build a native executable

```powershell
.\build\melody.exe run examples/native.mdy
.\build\melody.exe build examples/native.mdy -o build/primes.exe
.\build\primes.exe
```

Both commands that run the example should print `Primes up to 1000: 168`. The compiler reuses the [parser](src/frontend/parser.c), validates a subset of the language in [native.c](src/compiler/native.c), emits a temporary C file and invokes GCC with `-O3 -fwrapv`. The resulting program runs without the Melody interpreter. Use a writable working directory and a dedicated executable output path.

[typed.mdy](examples/typed.mdy) demonstrates optional annotations such as `let n: int = 2` and `fn scale(x: float): float`. The interpreter checks annotations at runtime. The compiler infers local types and checks the supported subset before generating C.

| Supported by the compiler | Use the interpreter for |
| --- | --- |
| Signed 64-bit arithmetic, basic floating point, booleans and comparisons | General dynamic expressions, exponentiation and shifts |
| Fixed homogeneous arrays, scalar records, string literals, equality and length | Growing lists, arbitrary dictionaries and string methods |
| Conditionals, loops, stepped ranges, scalar functions and recursion | Closures, classes, imports and exceptions |
| Scalar printing and integer input | Application libraries, ML and general I/O |

Initialize locals before branching and give functions explicit returns. Unannotated numeric signatures default to integers. Built-in names are reserved in native mode. Unsupported programs receive diagnostics.

Use `melody export-c examples/interop/math.mdy` to generate C for scalar library functions. `python -B tools/targets.py` builds the C shared library, header and WebAssembly demo with GCC and Zig, then checks C and Node clients. Serve `build/interop` over HTTP to run the browser example. Exported numeric arguments and returns pass by value with no ownership transfer. The separate experimental `native("./module.mdyext")` API runs trusted C plugins in process. See [melody_plugin.h](src/core/melody_plugin.h) for handle lifetimes.

## Verify

```powershell
.\build\melody.exe test tests
.\build\melody.exe tests/fixtures/ui.mdy
python -B tests/integration.py
python -B benchmarks/run.py
```

The Python scripts are optional test tools. Integration tests use loopback servers and a simulated model. The desktop check uses a hidden window. Run `node tests/http.mjs` with a curl build, Node and OpenSSL for the concurrent client and streaming tests. The benchmark includes a Rust comparison only when `rustc` is available. See the [measurements and roadmap](ROADMAP.md).

[MIT license](LICENSE)
