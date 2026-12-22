# mgkl-logkit

A small C++20 logging abstraction with a default logger and optional adapters
for existing logging libraries.

## Architecture

- `Level`, `SourceLocation`, `LogRecord`: logging data model.
- `LogBackend`: the only backend SPI with `Write(const LogRecord&)` and
  `Flush()`.
- `Logger`: copyable frontend handle with level filtering, `std::format`
  message formatting, and source-location capture.
- `MGKL_LOGKIT_*_TO` macros: explicit-logger macros with lazy argument
  evaluation and source-location capture.
- `StreamBackend` / `FileBackend`: built-in default outputs.
- `CreateDefaultLogger` / `SetDefaultLogger`: default logger setup.
- `adapter/`: optional spdlog and glog adapters.

`log.h` contains no global state. The process-wide default logger and the
shorthand `MGKL_LOGKIT_INFO(...)` macros live in `default_logger.h` and are
optional convenience APIs.

## Usage

Inject a `Logger` into application components and keep configuration in the
composition root:

```cpp
#include <utility>

#include "mgkl/logkit/default_logger.h"
#include "mgkl/logkit/log.h"

class Server {
 public:
  explicit Server(mgkl::logkit::Logger logger)
      : logger_(std::move(logger)) {}

  void Start() {
    MGKL_LOGKIT_INFO_TO(logger_, "server started on port {}", 8080);
    MGKL_LOGKIT_DEBUG_TO(logger_, "connected: {}", "127.0.0.1");
  }

 private:
  mgkl::logkit::Logger logger_;
};

int main() {
  mgkl::logkit::LoggerConfig config;
  config.level = mgkl::logkit::Level::kDebug;
  config.file = "logs/app.log";  // optional; stderr only when omitted

  mgkl::logkit::Logger logger =
      mgkl::logkit::CreateDefaultLogger(config);
  Server server(logger);
  server.Start();
  logger.Flush();
  return 0;
}
```

Libraries only include `mgkl/logkit/log.h`, accept a `Logger` by value, and use
the `_TO` macros. They do not need `LoggerConfig`, backends, or the global
default logger. Tests can inject a `Logger` backed by a test `LogBackend`
without touching global state.

For small programs, the shorthand global macros are available from
`default_logger.h`:

```cpp
mgkl::logkit::SetDefaultLogger(
    mgkl::logkit::CreateDefaultLogger(config));
MGKL_LOGKIT_INFO("server started on port {}", 8080);
```

Output format:

```
2026-12-22 12:40:35.132 [INFO] [basic.cc:13] server started on port 8080
```

The macros check `ShouldLog` before evaluating arguments, and format strings
are validated at compile time through `std::format_string`.

## Adapters

Core headers do not include third-party headers. An adapter only implements
`LogBackend`:

```cpp
class MyBackend final : public mgkl::logkit::LogBackend {
 public:
  void Write(const mgkl::logkit::LogRecord& record) override {
    // Map record.level, timestamp, location, and message to the target.
  }
  void Flush() override {}
};
```

Provided adapters:

- `include/mgkl/logkit/adapter/spdlog_backend.h`
- `include/mgkl/logkit/adapter/glog_backend.h`

They are disabled by default:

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
include/mgkl/logkit/log.h             core types, Logger, explicit macros
include/mgkl/logkit/default_logger.h  default backends, factory, global macros
include/mgkl/logkit/adapter/          optional third-party adapters
src/log.cc                            Logger implementation
src/default_logger.cc                 default backends and factory
src/adapter/                          optional adapter implementations
tests/log_test.cc                     unit tests
examples/basic.cc                     dependency-injection example
```

## Build and test

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

## Limitations

- No asynchronous backend or file rotation.
- No named logger registry; use explicit `Logger` handles.
- File rotation and advanced configuration belong to adapters such as spdlog.
