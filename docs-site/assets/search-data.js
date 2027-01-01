window.MELODY_SEARCH_INDEX = [
  {
    title: "Welcome & Downloads (v0.1.0)",
    category: "Overview",
    url: "index.html",
    keywords: "overview home download installer windows exe zip linux deb tar.gz vsix checksums showcase v0.1.0",
    summary: "Melody showcase landing page with direct Windows & Linux installer downloads, code demos, apps, and documentation portal."
  },
  {
    title: "Download & Install Installers (Windows & Linux)",
    category: "Download",
    url: "index.html#download",
    keywords: "download installer setup.exe .deb .tar.gz .zip .vsix sha256 ubuntu debian windows install.sh uninstall",
    summary: "Direct v0.1.0 GitHub Release downloads for Windows x64 (.exe/.zip), Ubuntu/Debian (.deb), Linux (.tar.gz), and VS Code (.vsix)."
  },
  {
    title: "Download, Install & REPL",
    category: "Tutorial",
    url: "tutorials/getting-started.html",
    keywords: "download install deb tar.gz exe zip build.bat make gcc mingw linux gtk curl repl setup-curl",
    summary: "Install Melody from prebuilt Windows/Linux packages or build from C11 source, then run scripts and the REPL."
  },
  {
    title: "Real-Time WebSocket Chat App Showcase",
    category: "Showcase",
    url: "index.html#showcase",
    keywords: "websocket chat-app ws_server.mdyext sqlite rooms presence typing melody-chat gemini-web",
    summary: "Multi-room WebSocket chat hub using native C11 plugin + SQLite, plus Gemini 3.8 Flash web app showcase."
  },
  {
    title: "Tour of Melody",
    category: "Tutorial",
    url: "tutorials/tour-of-melody.html",
    keywords: "variables let strings lists dicts loops functions closures classes self super try catch enum interface match todo",
    summary: "Hands-on walkthrough of Melody syntax, collections, control flow, closures, classes, contracts, and a full TODO CLI app."
  },
  {
    title: "Building Apps (Web, UI, Agent)",
    category: "Tutorial",
    url: "tutorials/building-apps.html",
    keywords: "draft web server desktop ui win32 gtk agent ollama dashboard sqlite orm frame site",
    summary: "Build a web server, native desktop GUI, SQLite/ORM dashboard, and tool-calling AI agent sharing one Melody library."
  },
  {
    title: "Offline Machine Learning",
    category: "Tutorial",
    url: "tutorials/machine-learning.html",
    keywords: "ml csv table linear logistic network multiclass kmeans autograd transformer tensor cuda gpu",
    summary: "Train neural networks, logistic/linear/multiclass classifiers, K-means, autograd graphs, attention blocks, and optional CUDA tensors."
  },
  {
    title: "Native, WebAssembly & C Plugins",
    category: "Tutorial",
    url: "tutorials/native-and-interop.html",
    keywords: "build native --app --llvm export-c wasm targets.py mobile.ps1 pulse court plugin mdyext",
    summary: "Check types, debug line-by-line, compile native binaries and dynamic apps, export WebAssembly/mobile C ABI, and write C plugins."
  },
  {
    title: "Lexical Rules & Data Types",
    category: "Language",
    url: "language/syntax-and-types.html",
    keywords: "lexer comments semicolons strings escapes char literal numbers scientific notation 14 value types truthiness equality scoping let",
    summary: "Comments, tokens, contextual keywords, all 14 runtime types, integer caching, truthiness, structural vs identity equality, and scoping."
  },
  {
    title: "Operators & Control Flow",
    category: "Language",
    url: "language/operators-and-control-flow.html",
    keywords: "precedence arithmetic floor division power bitwise logical and or not if elif while for-in break continue match del",
    summary: "Operator precedence, int/float promotion, string coercion and repetition, loops, match statements, and del."
  },
  {
    title: "Functions, Classes & Contracts",
    category: "Language",
    url: "language/functions-and-oop.html",
    keywords: "fn lambda closures classes init self super extends annotations enum interface generics @schema @type",
    summary: "Function forms, lexical closures, single-inheritance classes with explicit self, runtime type checks, enums, interfaces, and generics."
  },
  {
    title: "Modules, Errors & GC",
    category: "Language",
    url: "language/modules-and-errors.html",
    keywords: "import resolve_module melody_modules lib namespace return cycles try catch throw assert gc collect heap",
    summary: "6-step module resolution, private library exports vs include scripts, cycle detection, exceptions, and tracing garbage collection."
  },
  {
    title: "Built-ins & Type Methods",
    category: "Stdlib",
    url: "stdlib/builtins.html",
    keywords: "print input scan len type int float str bool abs min max round range open close read write append pop keys values sort reverse list dict assert bytes collect async await native string methods",
    summary: "All 32 global built-in functions plus string (18 methods), list (7 methods), dict (5 methods), and bytes indexing."
  },
  {
    title: "string methods",
    category: "Stdlib",
    url: "stdlib/builtins.html#string-methods",
    keywords: "upper lower strip trim_left trim_right split find replace len startswith endswith contains count substring pad_left pad_right join format",
    summary: "18 built-in string methods including split, replace, substring, pad_left/right, join, and {} format."
  },
  {
    title: "list & dict methods",
    category: "Stdlib",
    url: "stdlib/builtins.html#list-methods",
    keywords: "append pop insert sort reverse len join keys values get has",
    summary: "In-place list mutation, string joining, and dictionary lookup/inspection methods."
  },
  {
    title: "bytes() & binary data",
    category: "Stdlib",
    url: "stdlib/builtins.html#fn-bytes",
    keywords: "bytes blob binary indexing 16 mib",
    summary: "Create mutable byte buffers up to 16 MiB from strings, sizes, or integer lists in 0..255."
  },
  {
    title: "math module",
    category: "Stdlib",
    url: "stdlib/core-modules.html#mod-math",
    keywords: "sin cos tan asin acos atan atan2 sqrt log log10 floor ceil pow exp abs pi e inf",
    summary: "Trigonometry, logarithms, rounding, powers, and constants pi, e, inf (available inside CPU workers)."
  },
  {
    title: "random module",
    category: "Stdlib",
    url: "stdlib/core-modules.html#mod-random",
    keywords: "random randint choice shuffle seed",
    summary: "Pseudo-random floats, integer ranges, list sampling, and in-place Fisher-Yates shuffle."
  },
  {
    title: "file module",
    category: "Stdlib",
    url: "stdlib/core-modules.html#mod-file",
    keywords: "file read write append exists readlines",
    summary: "Convenience whole-file text reading, writing, appending, existence checks, and line splitting."
  },
  {
    title: "json module",
    category: "Stdlib",
    url: "stdlib/core-modules.html#mod-json",
    keywords: "json parse stringify unicode surrogate depth 128 finite",
    summary: "Strict JSON parser (with UTF-16 surrogates, max depth 128) and serializer (available inside CPU workers)."
  },
  {
    title: "task module & async/await",
    category: "Stdlib",
    url: "stdlib/core-modules.html#mod-task",
    keywords: "task spawn join ready cancel async await worker pthread 16 json boundary",
    summary: "Isolated pthread CPU workers (up to 16 concurrent) with JSON-copied inputs/outputs and cancellation."
  },
  {
    title: "os module",
    category: "Stdlib",
    url: "stdlib/system-and-text.html#mod-os",
    keywords: "os exec capture env setenv cwd chdir exit platform mkdir remove listdir",
    summary: "Shell commands, environment variables, directories, process exit, and OS platform detection."
  },
  {
    title: "path module",
    category: "Stdlib",
    url: "stdlib/system-and-text.html#mod-path",
    keywords: "path join basename dirname ext exists isfile isdir abs",
    summary: "Cross-platform path joining, decomposition, filesystem type checks, and absolute resolution."
  },
  {
    title: "time module",
    category: "Stdlib",
    url: "stdlib/system-and-text.html#mod-time",
    keywords: "time now clock sleep format millis strftime benchmark",
    summary: "Unix timestamps, millisecond epochs, high-resolution monotonic clocks, sleep, and strftime formatting."
  },
  {
    title: "env & log modules",
    category: "Stdlib",
    url: "stdlib/system-and-text.html#mod-env",
    keywords: "env load get set all dotenv log debug info warn error level stderr",
    summary: ".env configuration file loader, process environment map, and stderr leveled logging."
  },
  {
    title: "cli module",
    category: "Stdlib",
    url: "stdlib/system-and-text.html#mod-cli",
    keywords: "cli args option flag parse command run reset _positional subcommands",
    summary: "Define typed CLI flags, integer/string options, positional arguments, and subcommand dispatchers."
  },
  {
    title: "regex module",
    category: "Stdlib",
    url: "stdlib/system-and-text.html#mod-regex",
    keywords: "regex match search findall replace split character class quantifiers",
    summary: "Zero-dependency bundled regex engine supporting ^, $, ., character classes, and *, +, ?."
  },
  {
    title: "crypto, uuid & url modules",
    category: "Stdlib",
    url: "stdlib/system-and-text.html#mod-crypto",
    keywords: "crypto md5 sha256 sha512 hmac_sha256 base64_encode base64_decode uuid v4 url parse build encode decode",
    summary: "Pure-C MD5, SHA-256/512, HMAC-SHA256, Base64, UUID v4 generation, and URL parsing/encoding."
  },
  {
    title: "net module",
    category: "Stdlib",
    url: "stdlib/network-and-data.html#mod-net",
    keywords: "net connect send send_all timeout recv recv_bytes close listen accept tcp socket",
    summary: "IPv4 TCP client and server sockets with binary byte buffers and millisecond socket timeouts."
  },
  {
    title: "http & WebSocket module",
    category: "Stdlib",
    url: "stdlib/network-and-data.html#mod-http",
    keywords: "http get post put delete start await ready cancel next_line ws_open ws_send ws_read ws_close curl tls https",
    summary: "HTTP/1.1 TCP client plus optional libcurl HTTPS, 8-worker async streaming, and ws/wss WebSocket client."
  },
  {
    title: "sqlite module",
    category: "Stdlib",
    url: "stdlib/network-and-data.html#mod-sqlite",
    keywords: "sqlite open exec query close database sql blob parameters",
    summary: "Bundled SQLite 3 database handle API with parameterized ? bindings for text, numbers, and bytes."
  },
  {
    title: "ui desktop GUI module",
    category: "Stdlib",
    url: "stdlib/network-and-data.html#mod-ui",
    keywords: "ui window spacing accessible label input checkbox checked tick button read set next close win32 gtk",
    summary: "Cross-platform native desktop GUI (Win32 and GTK 3) with vertical layout, timers, and accessibility names."
  },
  {
    title: "web & site libraries",
    category: "Melody Lib",
    url: "libraries/web-and-data.html#lib-web",
    keywords: "lib/web.mdy router serve response json html lib/site.mdy page element escape render bars middleware",
    summary: "Loopback HTTP server, route dispatcher, HTML-escaped SSR components, SVG/CSS bar charts, and middleware."
  },
  {
    title: "orm, data, table & frame libraries",
    category: "Melody Lib",
    url: "libraries/web-and-data.html#lib-orm",
    keywords: "lib/orm.mdy model insert find update remove all data summary table parse_csv read_csv group_by describe frame join summarize correlation",
    summary: "SQLite table ORM, RFC-style CSV parsing, descriptive statistics, and relational DataFrame views."
  },
  {
    title: "ml & regression libraries",
    category: "Melody Lib",
    url: "libraries/ml-and-agents.html#lib-ml",
    keywords: "lib/ml fit predict cluster register save load accuracy split scores matrix text autograd transformer regression",
    summary: "Pure-Melody ML suite (melody.ml/1), scalar reverse-mode autograd, self-attention blocks, and OLS regression."
  },
  {
    title: "agent & versions libraries",
    category: "Melody Lib",
    url: "libraries/ml-and-agents.html#lib-agent",
    keywords: "lib/agent.mdy run run_approved ollama ollama_stream side_effect versions solve accepts semver",
    summary: "Tool-calling agent loop with approval guards and Ollama streaming, plus semver backtracking dependency solver."
  },
  {
    title: "CLI, Checker, Debugger, Test Runner, Formatter & VS Code",
    category: "Tooling",
    url: "tools/cli-and-devtools.html",
    keywords: "melody check debug test fmt watch repl vscode server.js lsp extension diagnostics",
    summary: "Complete CLI usage, static type checker rules, interactive statement debugger, test discovery, formatter, and VS Code LSP."
  },
  {
    title: "Native Compiler, App Bundler, C ABI, Plugins & Packages",
    category: "Tooling",
    url: "tools/compilers-and-packages.html",
    keywords: "native.c app.c llvm zig export-c targets.py mobile.ps1 melody_plugin.h tensor.mdyext cuda pm init install resolve.mdy packages.mdy lock",
    summary: "Numeric native C/LLVM compilation, 256-module app bundling, C/Wasm/Mobile exports, native C extensions, and offline lockfiles."
  },
  {
    title: "Examples, Test Suites & Benchmarks",
    category: "Guides",
    url: "guides/examples-and-benchmarks.html",
    keywords: "examples draft court dashboard ml accelerated offline tests integration.py http.mjs socket.mjs editor.mjs benchmarks",
    summary: "Directory of runnable examples, automated test harnesses, and verified performance measurements."
  }
];
