# mgkl-logkit

A small C++20 logging facade: one public `Logger` API, a built-in default
backend, and optional adapters for existing logging libraries. Business code
only depends on `log.h` and logging macros; adapter initialization stays in the
adapter layer.

## Public API

- `Level`, `LevelToStr`, `Config`
- `Logger`: `Init`, `Log`, per-level `Trace`/`Debug`/`Info`/`Warn`/`Error`/
  `Critical`, `SetLevel`, `GetLevel`, `Flush`, `Shutdown`
- `LoggerRegistry`: named handles, default logger, flush, shutdown
- `MGKL_LOGKIT_*_TO` macros: explicit logger, lazy argument evaluation, source
  location via `std::source_location`
- `MGKL_LOGKIT_*` macros: shorthand using `LoggerRegistry::Default()`

## Usage

```cpp
#include "mgkl/logkit/log.h"

int main() {
  mgkl::logkit::Config config;
  config.level = mgkl::logkit::Level::kDebug;
  config.file = "app.log";  // optional; stderr only when omitted

  mgkl::logkit::Logger logger;
  if (!logger.Init(config)) return 1;

  MGKL_LOGKIT_INFO_TO(logger, "server started on port {}", 8080);
  MGKL_LOGKIT_DEBUG_TO(logger, "connected: {}", "127.0.0.1");

  logger.Flush();
  logger.Shutdown();
  return 0;
}
```

`Logger::Init(config)` calls `config.CreateLogger()`. The default `Config`
creates the built-in stderr/file backend. A default-constructed `Logger` is a
disabled no-op; copies share mutable state, so `Init` on any handle switches
all existing copies.

### Registry

```cpp
mgkl::logkit::LoggerRegistry::Register("app", logger);
mgkl::logkit::LoggerRegistry::SetDefault(logger);

MGKL_LOGKIT_INFO("server started on port {}", 8080);
mgkl::logkit::LoggerRegistry::Flush();
mgkl::logkit::LoggerRegistry::Shutdown();
```

`Logger::Flush()` flushes one handle; `LoggerRegistry::Flush()` proactively flushes
all named loggers and the default logger.

Named and default loggers can be switched in place:

```cpp
mgkl::logkit::LoggerRegistry::Get("app").Init(next_config);
mgkl::logkit::LoggerRegistry::Default().Init(next_config);
```

## Adapters

Adapters provide their own config type with a `CreateLogger()` method. The
composition root includes the adapter header; business code does not.

```cpp
#include "mgkl/logkit/adapter/spdlog.h"

mgkl::logkit::SpdlogConfig config;
config.level = mgkl::logkit::Level::kDebug;
config.pattern = "[%l] %v";
config.file = "app.log";
config.max_files = 3;
config.max_file_size = 10 * 1024 * 1024;

mgkl::logkit::Logger logger;
logger.Init(config);
```

Available adapters:

- `adapter/spdlog.h`: `SpdlogConfig` with `level`, `console`, `color`, `file`,
  `pattern`, `max_files`, `max_file_size`
- `adapter/glog.h`: `GlogConfig` with `level`, `console`, `color`, `file`,
  `log_dir`

Adapters isolate third-party headers and initialization in their `.cc` files.
Formatting is backend-owned: the default backend uses a fixed format, spdlog
uses its formatter/pattern, and glog uses its native format.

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
include/mgkl/logkit/log.h             public API and macros
include/mgkl/logkit/default_logger.h  shorthand default macros
include/mgkl/logkit/adapter/          optional adapter configs
src/internal/backend.h                internal SPI
src/internal/default_backends.h       built-in backends
src/log.cc                            Logger implementation
src/registry.cc                       LoggerRegistry implementation
src/default_logger.cc                 default backend factory
src/adapter/                          optional adapter implementations
tests/log_test.cc                     unit tests
examples/basic.cc                     Logger::Init example
```

## Build and test

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

## Limitations

- No asynchronous queue, background worker, file rotation in the default
  backend, filters, fanout, callbacks, or hierarchical logger names.
- No runtime adapter registry or string adapter names; adapter choice is the
  config type passed to `Logger::Init`.
- No core formatter abstraction; formatting is owned by each backend.
