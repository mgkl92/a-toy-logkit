# mgkl-logkit

A small C++20 logging abstraction with a default logger and optional adapters
for existing logging libraries.

## Architecture

- `Level`, `SourceLocation`, `LogRecord`: logging data model.
- `LogBackend`: the only backend SPI with `Write(const LogRecord&)` and
  `Flush()`.
- `Logger`: copyable frontend handle with level filtering, `std::format`
  message formatting, and source-location capture.
- `MGKL_LOGKIT_*` macros: lazy argument evaluation and source-location capture.
- `StreamBackend` / `FileBackend`: built-in default outputs.
- `CreateDefaultLogger` / `SetDefaultLogger`: default logger setup.
- `adapter/`: optional spdlog and glog adapters.

## Usage

```cpp
#include "mgkl/logkit/default_logger.h"
#include "mgkl/logkit/log.h"

int main() {
  mgkl::logkit::LoggerConfig config;
  config.level = mgkl::logkit::Level::kDebug;
  config.file = "logs/app.log";  // optional; stderr only when omitted

  mgkl::logkit::SetDefaultLogger(
      mgkl::logkit::CreateDefaultLogger(config));

  MGKL_LOGKIT_INFO("server started on port {}", 8080);
  MGKL_LOGKIT_DEBUG("connected: {}", "127.0.0.1");

  mgkl::logkit::DefaultLogger().Flush();
  return 0;
}
```

Output format:

```
2026-12-22 12:40:35.132 [INFO] [basic.cc:13] server started on port 8080
```

The macros check `ShouldLog` before evaluating arguments, and format strings
are validated at compile time through `std::format_string`.

For a custom logger:

```cpp
mgkl::logkit::Logger logger(mgkl::logkit::Level::kInfo, backend);
MGKL_LOGKIT_INFO_TO(logger, "value={}", 42);
```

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
include/mgkl/logkit/log.h             core types, Logger, macros
include/mgkl/logkit/default_logger.h  default backends and factory
include/mgkl/logkit/adapter/          optional third-party adapters
src/log.cc                            Logger implementation
src/default_logger.cc                 default backends and factory
src/adapter/                          optional adapter implementations
tests/log_test.cc                     unit tests
examples/basic.cc                     usage example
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
