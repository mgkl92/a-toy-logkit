# mgkl-logkit

A small C++20 logging facade with a default logger, a named logger registry,
and optional adapters for existing logging libraries. Application code uses
one `Logger` API and logging macros; the composition root chooses and switches
the backend without changing business code.

## Architecture

- `Level`, `LevelToStr`, `Config`: public logging types.
- `Logger`: copyable handle to a shared mutable channel. Supports
  `Log`, `SetLevel`, `GetLevel`, `Flush`, and `Shutdown`.
- `LoggerRegistry`: process-wide named handles, the default logger, and
  in-place backend switching. Existing handles follow a switch.
- `MGKL_LOGKIT_*_TO` macros: explicit-logger macros with lazy argument
  evaluation and source-location capture via `std::source_location`.
- `MGKL_LOGKIT_*` macros: shorthand macros using `LoggerRegistry::Default()`.
- `default_logger.h`: `CreateDefaultLogger` factory and shorthand macros.
- `adapter/`: optional spdlog and glog factories. Their headers do not expose
  third-party types.

Internal implementation headers live under `src/internal/` and are not part of
the public include tree: `backend.h` defines the internal `LogRecord` /
`LogBackend` SPI, and `default_backends.h` defines the built-in stream and file
backends.

The core library has no third-party dependencies and builds with
`-fno-exceptions`.

## Usage

### Registry and default logger

```cpp
#include "mgkl/logkit/default_logger.h"
#include "mgkl/logkit/log.h"

int main() {
  mgkl::logkit::Config config;
  config.level = mgkl::logkit::Level::kDebug;
  config.file = "logs/app.log";  // optional; stderr only when omitted

  mgkl::logkit::LoggerRegistry::Register(
      "app", mgkl::logkit::CreateDefaultLogger(config));
  mgkl::logkit::LoggerRegistry::SetDefault(
      mgkl::logkit::LoggerRegistry::Get("app"));

  MGKL_LOGKIT_INFO("server started on port {}", 8080);
  MGKL_LOGKIT_DEBUG("connected: {}", "127.0.0.1");

  mgkl::logkit::LoggerRegistry::FlushAll();
  mgkl::logkit::LoggerRegistry::Shutdown();
  return 0;
}
```

Output format:

```
2026-12-22 12:40:35.132 [INFO] [basic.cc:13] server started on port 8080
```

### Injection

Components can accept `Logger` by value and use the explicit macros. Libraries
only need `mgkl/logkit/log.h`.

```cpp
void HandleRequest(mgkl::logkit::Logger logger) {
  MGKL_LOGKIT_INFO_TO(logger, "request started");
}
```

Tests can inject a logger backed by a recording backend without touching
global state.

### Switching backends

Re-registering an existing name switches the shared state in place, so all
handles already obtained from `Get` or the default registry keep working:

```cpp
mgkl::logkit::LoggerRegistry::Register(
    "app", mgkl::logkit::CreateSpdlogLogger(new_config));

// Previously obtained handles now write to spdlog.
```

`SetDefault` behaves the same way for handles returned by `Default()`:

```cpp
mgkl::logkit::LoggerRegistry::SetDefault(
    mgkl::logkit::CreateGlogLogger(new_config));
```

`Register` and `SetDefault` copy the new backend and level into the existing
shared state. The previous backend is flushed outside the registry lock and
released once in-flight log calls finish.

## Configuration

```cpp
struct Config {
  Level level = Level::kInfo;
  bool console = true;
  bool color = false;
  std::optional<std::filesystem::path> file;
  std::unordered_map<std::string, std::string> options;
};
```

The common fields are interpreted by each backend. `options` is the
adapter-specific channel; unknown keys are ignored.

## Adapters

Provided factories:

```cpp
// include/mgkl/logkit/adapter/spdlog.h
mgkl::logkit::Logger CreateSpdlogLogger(const mgkl::logkit::Config& config);

// include/mgkl/logkit/adapter/glog.h
mgkl::logkit::Logger CreateGlogLogger(const mgkl::logkit::Config& config);
```

Each adapter owns the initialization of its third-party library; application
code does not create `spdlog::logger` or touch glog flags directly.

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
include/mgkl/logkit/default_logger.h  default factory and shorthand macros
include/mgkl/logkit/adapter/          optional spdlog/glog factories
src/internal/backend.h                internal SPI (not installed)
src/internal/default_backends.h       built-in backends (not installed)
src/log.cc                            Logger implementation
src/registry.cc                       LoggerRegistry implementation
src/default_logger.cc                 default backends and factory
src/adapter/                          optional adapter implementations
tests/log_test.cc                     unit tests
examples/basic.cc                     registry usage example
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
- No adapter registry or typed adapter configuration; factories and `Config`
  options are sufficient for the current scope.
- Formatting is owned by each backend rather than a core formatter interface.
