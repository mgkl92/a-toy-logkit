# mgkl-logkit

A small C++20 module-level logging facade. Business code only includes
`logkit.h` and writes logs through `LOG_*` macros. The composition root
includes one backend header and calls `Logger::Init(cfg)`. The backend is
selected at CMake configure time, so only that backend is compiled and linked.

## Public API

`logkit.h` provides:

- `Level`, `LevelToStr`
- `Logger` static methods:
  `Init`, `Shutdown`, `IsEnabled`, `ShouldLog`, `SetLevel`, `GetLevel`,
  `Flush`, `Log`
- `LOG_TRACE`/`LOG_DEBUG`/`LOG_INFO`/`LOG_WARN`/`LOG_ERROR`/`LOG_CRITICAL`
  macros

`Logger` is a module-level singleton API and cannot be constructed or copied;
there is no public logger handle, registry, or factory object. `MGKL_LOG_IMPL`
checks `Logger::IsEnabled()` and `Logger::ShouldLog()` before evaluating log
arguments.

## Usage

```cpp
#include "mgkl/logkit/backend/default_backend.h"
#include "mgkl/logkit/logkit.h"

int main() {
  mgkl::logkit::DefaultConfig cfg;
  cfg.level = mgkl::logkit::Level::kDebug;
  cfg.file = "app.log";  // optional; stderr only when omitted

  if (!mgkl::logkit::Logger::Init(cfg)) return 1;

  LOG_INFO("server started on port {}", 8080);
  LOG_DEBUG("connected: {}", "127.0.0.1");

  mgkl::logkit::Logger::Flush();
  mgkl::logkit::Logger::Shutdown();
  return 0;
}
```

Lifecycle:

- Logging before `Logger::Init()` or after `Logger::Shutdown()` is a no-op.
- `Logger::Init(cfg)` prepares and installs the active backend. On failure it
  returns `false` and leaves the current logger unchanged.
- `Logger::Shutdown()` flushes and destroys the active logger; it is idempotent
  and can be followed by another `Logger::Init()`.
- `Logger::Init()`/`Shutdown()` are lifecycle operations for the module
  boundary. Do not call them concurrently with logging threads; the backend
  handles concurrent `Write`/`Flush` calls while the logger is active.
- `Logger::IsEnabled()` reports whether a backend is active.

## Backends

Backend selection happens at CMake configure time. Only the selected backend
source is compiled:

```bash
cmake -S . -B build -DMGKL_LOGKIT_BACKEND=default
cmake -S . -B build-spdlog -DMGKL_LOGKIT_BACKEND=spdlog
cmake -S . -B build-glog -DMGKL_LOGKIT_BACKEND=glog
```

Each backend header provides a pure-data config type and a
`LoggerInit<LoggerConfig>` specialization used by `Logger::Init(cfg)`:

```cpp
#include "mgkl/logkit/backend/spdlog_backend.h"
#include "mgkl/logkit/logkit.h"

mgkl::logkit::SpdlogConfig cfg;
cfg.level = mgkl::logkit::Level::kDebug;
cfg.pattern = "[%l] %v";
cfg.file = "app.log";
cfg.max_files = 3;
cfg.max_file_size = 10 * 1024 * 1024;

if (mgkl::logkit::Logger::Init(cfg)) {
  LOG_INFO("spdlog backend ready");
  mgkl::logkit::Logger::Shutdown();
}
```

Available backends:

- `backend/default_backend.h`: `DefaultConfig` with `level`, `console`,
  `color`, `file`
- `backend/spdlog_backend.h`: `SpdlogConfig` with `level`, `console`, `color`,
  `file`, `pattern`, `max_files`, `max_file_size`
- `backend/glog_backend.h`: `GlogConfig` with `level`, `console`, `color`,
  `file`, `log_dir`

Backend implementation isolates third-party headers and initialization in its
`.cc` file. Formatting is backend-owned: the default backend uses a fixed
format, spdlog uses its formatter/pattern, and glog uses its native format.

## CMake

- Library target: `mgkl_logkit`, alias `mgkl::logkit`
- Backend selection: `MGKL_LOGKIT_BACKEND` = `default` (default), `spdlog`, or
  `glog`
- Options: `MGKL_LOGKIT_BUILD_TESTS`, `MGKL_LOGKIT_BUILD_EXAMPLES`

## Layout

```
include/mgkl/logkit/logkit.h                  public Logger static API and LOG_* macros
include/mgkl/logkit/backend/default_backend.h DefaultConfig and LoggerInit
include/mgkl/logkit/backend/spdlog_backend.h  SpdlogConfig and LoggerInit
include/mgkl/logkit/backend/glog_backend.h    GlogConfig and LoggerInit
src/internal/backend.h                        internal backend contract
src/logger.cc                                 module state and public static methods
src/backend/default_backend.cc                built-in stderr/file backends
src/backend/spdlog_backend.cc                 spdlog backend
src/backend/glog_backend.cc                   glog backend
tests/logger_test.cc                          core module API tests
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

- One module-level logger per linked library; no public handles or multiple
  named loggers.
- No asynchronous queue, background worker, file rotation in the default
  backend, filters, fanout, callbacks, or hierarchical logger names.
- One backend is compiled per build; backend choice is the CMake option
  `MGKL_LOGKIT_BACKEND`.
- No core formatter abstraction; formatting is owned by each backend.
