# mgkl-logkit

A small C++20 logging facade with a default logger, a named logger registry,
and optional adapters for existing logging libraries. Application code uses
one `Logger` API and logging macros; the composition root registers adapters
and chooses or switches the backend without changing business code.

## Architecture

- `Level`, `LevelToStr`, `Config`: public logging types.
- `Logger`: copyable handle to a shared mutable channel. `Init` selects an
  adapter by `Config::adapter` and initializes it in place; `Log`, `SetLevel`,
  `GetLevel`, `Flush`, and `Shutdown` operate on the current backend.
- `LoggerRegistry`: process-wide adapter factories, named logger handles, and
  the default logger. Existing handles follow in-place switches.
- `MGKL_LOGKIT_*_TO` macros: explicit-logger macros with lazy argument
  evaluation and source-location capture via `std::source_location`.
- `MGKL_LOGKIT_*` macros: shorthand macros using `LoggerRegistry::Default()`.
- `default_logger.h`: shorthand macros for the default logger.
- `adapter/`: optional spdlog and glog adapter registration functions. Their
  headers do not expose third-party types.

Internal implementation headers live under `src/internal/` and are not part of
the public include tree: `backend.h` defines the internal `LogRecord` /
`LogBackend` SPI, `default_backends.h` defines the built-in stream and file
backends, and `adapter_registry.h` holds the internal adapter factory registry.

The core library has no third-party dependencies and builds with
`-fno-exceptions`.

## Usage

### Logger::Init

```cpp
#include "mgkl/logkit/log.h"

int main() {
  mgkl::logkit::Config config;
  config.level = mgkl::logkit::Level::kDebug;
  config.file = "logs/app.log";  // optional; stderr only when omitted

  mgkl::logkit::Logger logger;
  if (!logger.Init(config)) return 1;

  MGKL_LOGKIT_INFO_TO(logger, "server started on port {}", 8080);
  MGKL_LOGKIT_DEBUG_TO(logger, "connected: {}", "127.0.0.1");

  logger.Flush();
  logger.Shutdown();
  return 0;
}
```

`Config::adapter` defaults to `"default"`, which is the built-in backend.
`Logger::Init` returns `false` when the named adapter is not registered and
leaves the logger unchanged. A logger with no output target is disabled and
`operator bool()` is false.

Output format:

```
2026-12-22 12:40:35.132 [INFO] [basic.cc:13] server started on port 8080
```

### Registry and default logger

```cpp
#include "mgkl/logkit/default_logger.h"
#include "mgkl/logkit/log.h"

mgkl::logkit::Config config;
config.level = mgkl::logkit::Level::kDebug;

mgkl::logkit::Logger logger;
logger.Init(config);
mgkl::logkit::LoggerRegistry::Register("app", logger);
mgkl::logkit::LoggerRegistry::SetDefault(logger);

MGKL_LOGKIT_INFO("server started on port {}", 8080);
```

### Switching backends

`Logger` copies share state, so `Init` on any handle switches every existing
copy:

```cpp
mgkl::logkit::Config next;
next.adapter = "spdlog";
next.level = mgkl::logkit::Level::kDebug;

// All existing handles, including registry entries, follow this switch.
logger.Init(next);
```

Named loggers and the default logger work the same way:

```cpp
mgkl::logkit::LoggerRegistry::Get("app").Init(next);
mgkl::logkit::LoggerRegistry::Default().Init(next);
```

`Register` and `SetDefault` also update existing shared state in place rather
than replacing map entries. The previous backend is flushed outside the state
lock and released once in-flight log calls finish.

### Injection

Components can accept `Logger` by value and use the explicit macros. Libraries
only need `mgkl/logkit/log.h`.

```cpp
void HandleRequest(mgkl::logkit::Logger logger) {
  MGKL_LOGKIT_INFO_TO(logger, "request started");
}
```

Tests can register a test adapter and inject a logger backed by a recording
backend without touching global logger state.

## Configuration

```cpp
struct Config {
  std::string adapter = "default";
  Level level = Level::kInfo;
  bool console = true;
  bool color = false;
  std::optional<std::filesystem::path> file;
  std::unordered_map<std::string, std::string> options;
};
```

`adapter` selects the registered adapter factory. The common fields are
interpreted by each adapter. `options` is the adapter-specific channel;
unknown keys are ignored.

## Adapters

Adapters are linked as optional targets and registered explicitly by the
composition root:

```cpp
#include "mgkl/logkit/adapter/spdlog.h"
#include "mgkl/logkit/adapter/glog.h"

mgkl::logkit::RegisterSpdlogAdapter();
mgkl::logkit::RegisterGlogAdapter();
```

Each adapter owns the initialization of its third-party library; application
code does not create `spdlog::logger` or touch glog flags directly. Custom
adapters can call `LoggerRegistry::RegisterAdapter(name, factory)` with a
factory that returns a `Logger` initialized from `Config`.

### spdlog

Supported `options`:

- `pattern`: formatter pattern applied to every sink
- `max_files` and `max_file_size`: when both are positive integers, use a
  rotating file sink; otherwise use a basic file sink

Console output uses stderr (color sink when `color` is true). The spdlog
logger level is set to trace so the frontend `Logger` owns level filtering.
Third-party exceptions are swallowed on write, flush, and creation; creation
failure returns a disabled logger.

### glog

Supported `options`:

- `log_dir`: directory passed to glog; otherwise `file`'s parent directory is
  used when present

glog initialization is process-wide and happens once. Console/file/color map
to glog's stderr and log-directory flags; the adapter does not call
`ShutdownGoogleLogging`. glog's output format is controlled by glog itself.

Formatting is backend-owned: the default backend uses a fixed format, spdlog
uses its own formatter (or the `pattern` option), and glog uses its native
format.

Adapters are disabled by default:

```bash
cmake -S . -B build -G Ninja \
  -DMGKL_LOGKIT_WITH_SPDLOG=ON -DMGKL_LOGKIT_WITH_GLOG=ON
```

## CMake

- Library target: `mgkl_logkit`, alias `mgkl::logkit`
- Adapter targets: `mgkl_logkit_spdlog`, `mgkl_logkit_glog`
- Options: `MGKL_LOGKIT_BUILD_TESTS`, `MGKL_LOGKIT_BUILD_EXAMPLES`,
  `MGKL_LOGKIT_WITH_SPDLOG`, `MGKL_LOGKIT_WITH_GLOG`

## Layout

```
include/mgkl/logkit/log.h             public types, Logger, registry, macros
include/mgkl/logkit/default_logger.h  shorthand default macros
include/mgkl/logkit/adapter/          optional adapter registration functions
src/internal/backend.h                internal SPI (not installed)
src/internal/default_backends.h       built-in backends (not installed)
src/internal/adapter_registry.h       internal adapter factory registry
src/internal/default_logger.h         internal default factory declaration
src/log.cc                            Logger implementation
src/registry.cc                       LoggerRegistry and adapter registry
src/default_logger.cc                 default backends and factory
src/adapter/                          optional adapter implementations
tests/log_test.cc                     unit tests
examples/basic.cc                     Logger::Init usage example
```

## Build and test

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

## Limitations

- No asynchronous queue or background worker.
- No default-backend file rotation; spdlog can provide rotation through
  options.
- No filters, fanout, callbacks, level inheritance, or hierarchical logger
  names.
- No default-logger alias chain; `SetDefault` copies the current backend into
  the persistent default handle.
- No dynamic plugin loading; adapters are linked and registered explicitly.
- No typed adapter configuration; `Config::options` is the adapter-specific
  channel.
- Formatting is owned by each backend rather than a core formatter interface.
