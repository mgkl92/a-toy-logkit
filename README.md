# mgkl-logkit

A small C++20 logging library with a stable abstraction layer, a default
implementation, and optional adapters for existing logging libraries.

## Architecture

```
Application code
  |  MGKL_LOGKIT_INFO("port={}", 8080)
  v
Logger (copyable handle)        filtering, std::format, record construction
  |  shared_ptr<LogBackend>
  v
LogBackend (SPI)                Write(record) / Flush()
  |-- StreamBackend             console output
  |-- RotatingFileBackend       size-based file rotation
  |-- FanoutBackend             forwards to multiple backends
  |-- FilterBackend             per-branch level filtering
  |-- AsyncBackend              bounded queue + background thread
  |-- CallbackBackend           bridge to callbacks or existing systems
  |-- NullBackend
  |-- SpdlogBackend             optional adapter
  `-- GlogBackend               optional adapter

Formatter                       rendering strategy used by text backends
LogManager                      default logger and named logger registry
```

Key properties:

- `LogBackend` is the only backend SPI. Implementing `Write` and `Flush` is
  enough to integrate any logging library.
- The frontend handles level filtering, message formatting, source location,
  timestamp, and thread id. Backends only deliver records.
- Line layout is owned by `Formatter`, so adapters can keep the third-party
  library's own pattern and formatting.
- Fanout, filtering, and async delivery are `LogBackend` decorators and can be
  nested freely.
- `Logger` is a cheap value handle. A default-constructed `Logger` is a no-op,
  which makes it safe to embed in library classes and inject later.
- Named loggers share a backend while keeping independent atomic levels.
- The default logger is assembled from backends by `CreateDefaultLogger`.

## Usage

```cpp
#include "mgkl/logkit/default_logger.h"
#include "mgkl/logkit/log.h"
#include "mgkl/logkit/log_manager.h"

int main() {
  mgkl::logkit::LoggerConfig config;
  config.level = mgkl::logkit::Level::kDebug;
  config.file = "logs/app.log";  // optional; stderr only when omitted
  config.async = true;           // optional

  mgkl::logkit::LogManager::SetDefault(
      mgkl::logkit::CreateDefaultLogger(config));

  MGKL_LOGKIT_INFO("server started on port {}", 8080);

  mgkl::logkit::Logger http = mgkl::logkit::LogManager::Get("net.http");
  MGKL_LOGKIT_DEBUG_TO(http, "connected: {}", "127.0.0.1");
  MGKL_LOGKIT_WARN_TO(http, "slow request: {} ms", 120);

  mgkl::logkit::LogManager::Shutdown();
  return 0;
}
```

Default output format:

```
2026-12-22 12:40:35.132 [INFO] [basic.cc:14] server started on port 8080
2026-12-22 12:40:35.133 [WARN] [net.http] [basic.cc:18] slow request: 120 ms
```

The `MGKL_LOGKIT_*` macros check `ShouldLog` before evaluating arguments, so
filtered calls do not pay for argument evaluation or formatting. Format strings
use `std::format_string` and are validated at compile time.

## Default logger

`mgkl::logkit::CreateDefaultLogger(const LoggerConfig&)` supports:

- `console`: write to stderr (enabled by default)
- `color`: `ColorMode::kAuto`, `kAlways`, or `kNever`
- `file`: optional path; adds a `RotatingFileBackend`
- `max_file_bytes` / `max_files`: rotation size and backup count
- `async` / `async_queue_capacity`: bounded async queue; new records are
  dropped and counted when full

When `SetDefault` is not called, `LogManager::Default()` lazily creates a
stderr + INFO logger, so `MGKL_LOGKIT_INFO(...)` works out of the box.

## Adapters

Core headers do not include third-party headers. To integrate another logging
library, implement `LogBackend`:

```cpp
class MyBackend final : public mgkl::logkit::LogBackend {
 public:
  void Write(const mgkl::logkit::LogRecord& record) override {
    // Map record.level, timestamp, location, logger_name, and message to the
    // target library.
  }
  void Flush() override {}
};
```

Provided adapters:

- `include/mgkl/logkit/adapter/spdlog_backend.h`: wraps a
  `std::shared_ptr<spdlog::logger>` and forwards level, `source_loc`, and
  message; spdlog owns sinks, pattern, and rotation.
- `include/mgkl/logkit/adapter/glog_backend.h`: maps records to
  `google::LogMessage`.

Adapters are optional and disabled by default:

```bash
cmake -S . -B build -G Ninja \
  -DMGKL_LOGKIT_WITH_SPDLOG=ON -DMGKL_LOGKIT_WITH_GLOG=ON
```

Adapters only map fields. They do not configure or own the third-party logger.
For example, set the spdlog logger level to trace (or disable its filtering)
so the frontend level check is the only filter.

## CMake targets

- Library: `mgkl_logkit`, alias `mgkl::logkit`
- Adapters: `mgkl_logkit_spdlog` / `mgkl::logkit_spdlog`,
  `mgkl_logkit_glog` / `mgkl::logkit_glog`
- Options: `MGKL_LOGKIT_BUILD_TESTS`, `MGKL_LOGKIT_BUILD_EXAMPLES`,
  `MGKL_LOGKIT_WITH_SPDLOG`, `MGKL_LOGKIT_WITH_GLOG`

## Build and test

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

## Layout

```
include/mgkl/logkit/           public facade headers
include/mgkl/logkit/backend/   built-in backend headers
include/mgkl/logkit/formatter/ formatter headers
include/mgkl/logkit/adapter/   optional third-party adapters
include/mgkl/logkit/testing/   test helper backend
src/                           logger, manager, and default logger factory
src/backend/                   built-in backend implementations
src/formatter/                 formatter implementations
src/adapter/                   optional adapter implementations
tests/                         unit and concurrency tests
examples/                      usage example
```

## Limitations

- Structured fields are not part of `LogRecord` yet.
- `AsyncBackend` drops new records when the queue is full and counts drops;
  `Flush()` waits for records queued before the call.
- File rotation assumes a single process per file. Use external log rotation
  or per-process files for multi-process logging.
- Crash and signal handling are not implemented.
- Do not rely on `LogManager` during static destruction; call `Shutdown()`
  before returning from `main`.
