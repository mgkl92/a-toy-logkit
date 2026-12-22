# mgkl-logkit

A small C++20 logging facade: business code uses `Logger` and `LOG_*` macros,
while backend factories create ready-to-use logger instances from pure-data
configs. The backend is selected at CMake configure time, so only that backend
is compiled and linked.

## Public API

- `logger.h`: `Level`, `LevelToStr`, `Logger`
- `logger_factory.h`: `LoggerFactory<Config>` customization point
- `logger_macros.h`: `LOG_AT` and
  `LOG_TRACE`/`LOG_DEBUG`/`LOG_INFO`/`LOG_WARN`/`LOG_ERROR`/`LOG_CRITICAL`
- `logkit.h`: umbrella header for the core API
- `Logger`: `ShouldLog`, `Log`, per-level methods, `SetLevel`, `GetLevel`,
  `Flush`, `Close`, `operator bool`

`Logger` has no `Init`. Instances come from a backend factory and are already
usable when returned. If an optional is empty, creation failed.

## Usage

`default` backend:

```cpp
#include "mgkl/logkit/backend/default_backend.h"
#include "mgkl/logkit/logkit.h"

int main() {
  mgkl::logkit::DefaultConfig config;
  config.level = mgkl::logkit::Level::kDebug;
  config.file = "app.log";  // optional; stderr only when omitted

  auto logger =
      mgkl::logkit::LoggerFactory<mgkl::logkit::DefaultConfig>::Create(config);
  if (!logger) return 1;

  LOG_INFO(*logger, "server started on port {}", 8080);
  LOG_DEBUG(*logger, "connected: {}", "127.0.0.1");

  logger->Flush();
  logger->Close();
  return 0;
}
```

`Logger` is a copyable shared handle. Copies refer to the same channel, so
`SetLevel` and `Close` affect all copies. `Close()` is the explicit counterpart
of `Create`: it is idempotent, flushes the backend, detaches it, and turns all
copies into disabled no-ops. If `Close()` is not called, dropping the last
handle still destroys the backend (for example, closing a file); explicit
`Close()` makes flush/cleanup order deterministic.

## Backends

Backend selection happens at CMake configure time. Only the selected backend
source is compiled:

```bash
cmake -S . -B build -DMGKL_LOGKIT_BACKEND=default
cmake -S . -B build-spdlog -DMGKL_LOGKIT_BACKEND=spdlog
cmake -S . -B build-glog -DMGKL_LOGKIT_BACKEND=glog
```

Each backend provides a pure-data config type and a
`LoggerFactory<Config>` specialization. The factory owns all initialization
details (sinks, files, third-party setup) and returns
`std::optional<Logger>`.

```cpp
#include "mgkl/logkit/backend/spdlog_backend.h"
#include "mgkl/logkit/logkit.h"

mgkl::logkit::SpdlogConfig config;
config.level = mgkl::logkit::Level::kDebug;
config.pattern = "[%l] %v";
config.file = "app.log";
config.max_files = 3;
config.max_file_size = 10 * 1024 * 1024;

auto logger =
    mgkl::logkit::LoggerFactory<mgkl::logkit::SpdlogConfig>::Create(config);
if (logger) {
  LOG_INFO(*logger, "spdlog backend ready");
  logger->Close();
}
```

Available backend headers:

- `backend/default_backend.h`: `DefaultConfig` with `level`, `console`,
  `color`, `file`
- `backend/spdlog_backend.h`: `SpdlogConfig` with `level`, `console`,
  `color`, `file`, `pattern`, `max_files`, `max_file_size`
- `backend/glog_backend.h`: `GlogConfig` with `level`, `console`, `color`,
  `file`, `log_dir`

Backends isolate third-party headers and initialization in their `.cc` files.
Formatting is backend-owned: the default backend uses a fixed format, spdlog
uses its formatter/pattern, and glog uses its native format.

## CMake

- Library target: `mgkl_logkit`, alias `mgkl::logkit`
- Backend selection: `MGKL_LOGKIT_BACKEND` = `default` (default), `spdlog`, or
  `glog`
- Options: `MGKL_LOGKIT_BUILD_TESTS`, `MGKL_LOGKIT_BUILD_EXAMPLES`

## Layout

```
include/mgkl/logkit/logger_factory.h          LoggerFactory<Config>
include/mgkl/logkit/logger.h                  Level, LevelToStr, Logger
include/mgkl/logkit/logger_macros.h           LOG_AT and LOG_<LEVEL>
include/mgkl/logkit/logkit.h                  core umbrella header
include/mgkl/logkit/backend/default_backend.h DefaultConfig and factory
include/mgkl/logkit/backend/spdlog_backend.h  SpdlogConfig and factory
include/mgkl/logkit/backend/glog_backend.h    GlogConfig and factory
src/internal/backend.h                        internal LoggerBackend SPI
src/logger.cc                                 Logger implementation
src/backend/default_backend.cc                built-in stderr/file backends
src/backend/spdlog_backend.cc                 spdlog backend
src/backend/glog_backend.cc                   glog backend
tests/logger_test.cc                          core tests
tests/default_backend_test.cc                 default backend test
examples/basic.cc                             default backend example
```

## Build and test

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

## Limitations

- No asynchronous queue, background worker, file rotation in the default
  backend, filters, fanout, callbacks, or hierarchical logger names.
- No runtime backend registry, named logger table, or global default logger.
- One backend is compiled per build; backend choice is the CMake option
  `MGKL_LOGKIT_BACKEND`.
- No core formatter abstraction; formatting is owned by each backend.
