# Project Architecture Blueprint

Generated: 2026-12-22

Project: `mgkl-logkit` (repository: `a-toy-logkit`)

## 1. Architecture Detection and Analysis

### Technology Stack

- **Language**: C++20 (`CMAKE_CXX_STANDARD 20`, extensions disabled)
- **Build system**: CMake 3.20+, Ninja or any CMake generator
- **Runtime dependencies**: C++ standard library and threads (`Threads::Threads`)
- **Optional dependencies**: spdlog, glog (only for optional adapters)
- **Test framework**: self-contained C++ test executable, no external test library
- **Artifact type**: static library plus optional adapter libraries, example, and tests

### Directory Structure

```
include/mgkl/logkit/           public facade and core headers
include/mgkl/logkit/backend/   built-in backend headers
include/mgkl/logkit/formatter/ formatter headers
include/mgkl/logkit/adapter/   optional third-party adapter headers
include/mgkl/logkit/testing/   test helper backend
src/                           logger, manager, and default logger factory
src/backend/                   built-in backend implementations
src/formatter/                 formatter implementations
src/adapter/                   optional adapter implementations
tests/                         unit and concurrency tests
examples/                      usage example
CMakeLists.txt                 build, targets, options, tests
README.md                      user-facing documentation
```

### Detected Architectural Style

The codebase uses a **layered, ports-and-adapters architecture** for an
in-process library, combined with several focused design patterns:

- **Ports and adapters**: `LogBackend` is the single output port. Concrete
  backends and third-party adapters implement it.
- **Layered dependency direction**: application code -> `Logger`/`LogManager`
  facade -> `LogBackend` SPI -> backend implementations/adapters.
- **Strategy**: `Formatter` is a rendering strategy used by text backends.
- **Decorator**: `FanoutBackend`, `FilterBackend`, and `AsyncBackend` wrap other
  `LogBackend` instances.
- **Factory**: `CreateDefaultLogger` assembles a default backend graph from
  `LoggerConfig`.
- **Registry**: `LogManager` owns the default logger and named loggers.
- **Adapter**: `SpdlogBackend` and `GlogBackend` translate `LogRecord` into
  third-party logging APIs.
- **Null Object**: `NullBackend` discards records; a default-constructed
  `Logger` is a disabled no-op handle.

### Dependency Boundaries

- Core public headers include only C++ standard library headers and other
  `mgkl/logkit` core headers.
- Third-party headers are included only by files under
  `include/mgkl/logkit/adapter/` and `src/adapter/`.
- Core implementation files do not depend on optional adapters.
- Adapters depend on core headers and third-party libraries, never the reverse.
- `LogManager` implementation depends on the default logger factory; the
  factory depends on concrete built-in backends.

## 2. Architectural Overview

`mgkl-logkit` provides a stable logging facade with a replaceable output
backend. Application code uses macros or a `Logger` handle; the frontend
performs level filtering, argument formatting, source-location capture, and
`LogRecord` construction; a `LogBackend` implementation delivers the record to
a destination.

Guiding principles visible in the implementation:

1. **One backend SPI**: all output mechanisms implement `LogBackend::Write` and
   `LogBackend::Flush`.
2. **Zero third-party dependencies in the core**: optional integrations live in
   separate adapter headers and CMake targets.
3. **Frontend/backend separation**: filtering and message formatting happen in
   the frontend; delivery and line layout happen in backends/formatters.
4. **Compile-time format validation**: the frontend uses
   `std::format_string<Args...>`.
5. **Lazy argument evaluation**: logging macros check `ShouldLog` before
   evaluating format arguments.
6. **Composable behavior**: fanout, per-branch filtering, and asynchronous
   delivery are decorators over `LogBackend`.
7. **Safe ownership**: `LogRecord` owns its strings; asynchronous delivery copies
   records into its queue.
8. **Thread safety at explicit boundaries**: backends serialize their own
   output; logger levels are atomic; the default logger pointer is atomic.

Architectural boundaries are enforced by:

- Header placement (`include/mgkl/logkit/` versus
  `include/mgkl/logkit/adapter/`).
- CMake target separation (`mgkl_logkit` versus `mgkl_logkit_spdlog` and
  `mgkl_logkit_glog`).
- The narrow two-method `LogBackend` contract.
- The absence of concrete backend types in `Logger` and `LogManager` APIs.

## 3. Architecture Visualization

### Component Diagram

```mermaid
flowchart TD
  App[Application code] --> Macros["MGKL_LOGKIT_* macros"]
  Macros --> Logger[Logger handle]
  Logger --> Record[LogRecord]
  Logger --> Backend["LogBackend SPI"]
  Manager[LogManager] --> Logger
  Manager --> Factory[CreateDefaultLogger]
  Factory --> Backend

  Backend --> Stream[StreamBackend]
  Backend --> Rotating[RotatingFileBackend]
  Backend --> Fanout[FanoutBackend]
  Backend --> Filter[FilterBackend]
  Backend --> Async[AsyncBackend]
  Backend --> Callback[CallbackBackend]
  Backend --> Null[NullBackend]
  Backend --> Recording[RecordingBackend - testing]
  Backend --> Spdlog[SpdlogBackend adapter]
  Backend --> Glog[GlogBackend adapter]

  Stream --> Formatter["Formatter / TextFormatter"]
  Rotating --> Formatter
  Fanout --> Backend
  Filter --> Backend
  Async --> Backend
```

### Log Call Flow

```mermaid
sequenceDiagram
  participant App as Application
  participant Macro as Logging macro
  participant Logger as Logger
  participant Backend as LogBackend
  participant Sink as Concrete output

  App->>Macro: MGKL_LOGKIT_INFO(fmt, args...)
  Macro->>Logger: ShouldLog(kInfo)
  alt disabled by level or null logger
    Logger-->>Macro: false
    Note over Macro: arguments are not evaluated
  else enabled
    Logger-->>Macro: true
    Macro->>Logger: Log(level, location, fmt, args...)
    Logger->>Logger: std::format message, timestamp, thread id
    Logger->>Backend: Write(LogRecord)
    Backend->>Sink: format, queue, or forward record
  end
```

### Default Logger Composition

```mermaid
flowchart LR
  Config[LoggerConfig] --> Factory[CreateDefaultLogger]
  Factory --> Console["StreamBackend(stderr)"]
  Factory --> File["RotatingFileBackend(file)"]
  Factory --> Null[NullBackend]
  Console --> Fanout[FanoutBackend]
  File --> Fanout
  Fanout --> Async["AsyncBackend (optional)"]
  Async --> Logger[Logger]
```

### Asynchronous Delivery Flow

```mermaid
flowchart LR
  Caller -->|"Write(const LogRecord&)"| Queue["bounded deque<LogRecord>"]
  Queue --> Worker[Worker thread]
  Worker --> Inner[Wrapped LogBackend]
  Caller -->|"Flush()"| Barrier["wait until queue empty and not busy"]
  Barrier --> Inner
```

## 4. Core Architectural Components

### 4.1 Logging Macros (`include/mgkl/logkit/log.h`)

- **Purpose**: provide the primary call-site API and capture source location.
- **Internal structure**: `MGKL_LOGKIT_LOG_TO` checks `ShouldLog`, then calls
  `Logger::Log` with `SourceLocation{__FILE__, __LINE__, __func__}`. Default
  macros use `LogManager::Default()`; `_TO` variants accept an explicit logger.
- **Interaction**: expands to a single `Logger` call inside a `do { } while (0)`
  block.
- **Evolution**: new levels require matching default and `_TO` macros.

### 4.2 Logger (`include/mgkl/logkit/logger.h`, `src/logger.cc`)

- **Purpose**: copyable frontend handle for a logging channel.
- **Internal structure**: `Logger` holds `std::shared_ptr<State>`. `State`
  contains a name, an atomic `Level`, and a `std::shared_ptr<LogBackend>`.
- **Responsibilities**:
  - `ShouldLog(Level)` checks for a valid backend, rejects `kOff`, and compares
    against the atomic level.
  - `Log(...)` is a header template that formats the message with
    `std::format`, stamps time, source location, and thread id, and calls
    `Emit`.
  - `Emit` fills `logger_name` and calls `LogBackend::Write`.
  - `SetLevel`/`GetLevel` access the atomic level.
  - `Flush` delegates to the backend.
  - `Derive` creates a named channel sharing the backend with a fresh level.
- **Lifecycle**: default-constructed `Logger` is disabled and safe to embed in
  library classes. Copies share the same `State`.
- **Interaction**: `LogManager` is a friend and uses `Derive` to create named
  loggers.

### 4.3 Log Record and Level (`log_record.h`, `log_level.h`)

- **`Level`**: `kTrace`, `kDebug`, `kInfo`, `kWarn`, `kError`, `kCritical`,
  `kOff`; `ToString` returns uppercase names; `ParseLevel` is case-insensitive
  and accepts `warning` and `fatal` aliases.
- **`SourceLocation`**: file, line, function.
- **`LogRecord`**: level, timestamp, source location, logger name, thread id,
  and message. All string fields are owning `std::string` values, which makes
  copying into an asynchronous queue safe.

### 4.4 LogBackend SPI (`include/mgkl/logkit/log_backend.h`)

- **Purpose**: the single output abstraction.
- **Interface**: `Write(const LogRecord&)` and `Flush()`.
- **Contract**: implementations are thread-safe; `Write` must not retain
  references to the record after returning and must not throw.
- **Evolution**: new outputs implement this interface without touching the
  frontend or registry.

### 4.5 LogManager (`log_manager.h`, `src/log_manager.cc`)

- **Purpose**: process-wide default logger and named logger registry.
- **Internal structure**: a function-local static `Registry` containing a mutex,
  an atomic `std::shared_ptr<const Logger>` for the default logger, and an
  unordered map of named loggers.
- **Behavior**:
  - `Default()` loads the atomic default pointer on the fast path; creates the
    built-in default lazily on first use.
  - `SetDefault(Logger)` replaces the default and clears the named logger cache.
  - `Get(name)` returns an existing named logger or derives a new one from the
    current default, sharing its backend and initial level.
  - `Shutdown()` flushes all registered loggers, clears the default and the
    named cache; existing handles remain valid.
- **Interaction**: named loggers share backend ownership; each named logger has
  its own `Logger::State` and atomic level.

### 4.6 Default Logger Factory (`default_logger.h`, `src/default_logger.cc`)

- **Purpose**: assemble the default backend graph from `LoggerConfig`.
- **Configuration fields**: level, console flag, color mode, optional file path,
  rotation size, backup count, async flag, async queue capacity.
- **Assembly order**:
  1. Add `StreamBackend(stderr, TextFormatter(...))` when `console` is enabled.
  2. Add `RotatingFileBackend(file, ..., TextFormatter(false))` when `file` is set.
  3. Use `NullBackend` if no output is configured.
  4. Wrap multiple outputs in `FanoutBackend`.
  5. Wrap the result in `AsyncBackend` when `async` is enabled.
  6. Return `Logger("", config.level, backend)`.
- **Color resolution**: `kAuto` uses `IsTty(stderr)`; `kAlways`/`kNever` force
  the choice.

### 4.7 Formatter and TextFormatter (`include/mgkl/logkit/formatter/formatter.h`, `include/mgkl/logkit/formatter/text_formatter.h`, `src/formatter/text_formatter.cc`)

- **Purpose**: presentation strategy used by text backends.
- **`Formatter`**: abstract `Format(const LogRecord&) const`.
- **`TextFormatter`**: renders
  `YYYY-MM-DD HH:MM:SS.mmm [LEVEL] [logger] [file:line] message`; omits the
  logger segment when empty; optionally wraps the level in ANSI color codes.
- **Platform handling**: uses `localtime_s` on Windows and `localtime_r`
  elsewhere; extracts the file basename from `/` or `\`.

### 4.8 Built-in Backends

| Backend | Responsibility | Concurrency / ownership |
|---|---|---|
| `StreamBackend` | Writes formatted lines to a non-owned `FILE*`; flushes on level >= `kWarn`; exposes `IsTty` | Per-instance mutex |
| `RotatingFileBackend` | Size-based rotation with `<path>.1` ... `<path>.N` backups; lazy open; stderr fallback on open failure | Per-instance mutex; owns `std::ofstream` |
| `FanoutBackend` | Sequentially forwards each record to child backends | Thread-safe if children are; owns shared child pointers |
| `FilterBackend` | Forwards only records at or above a minimum level | Delegates to wrapped backend |
| `AsyncBackend` | Bounded queue plus one worker thread; drops new records when full; counts drops; flush barrier | Owns worker thread, mutexes, condition variables |
| `CallbackBackend` | Invokes `std::function<void(const LogRecord&)>` | Callback must be thread-safe |
| `NullBackend` | Discards all records | Stateless |
| `RecordingBackend` | In-memory test backend; exposes `Records`, `Messages`, `Clear` | Internal mutex |

### 4.9 Optional Adapters

| Adapter | Mapping | Notes |
|---|---|---|
| `SpdlogBackend` | Level -> `spdlog::level::level_enum`; location -> `spdlog::source_loc`; message -> `logger->log(...)` | Catches third-party exceptions when exceptions are enabled; does not own spdlog configuration |
| `GlogBackend` | Trace/debug/info -> `GLOG_INFO`; warn -> `GLOG_WARNING`; error/critical -> `GLOG_ERROR`; skips `kOff` | Uses `google::LogMessage(...).stream()`; `Flush` calls `FlushLogFiles(GLOG_INFO)` |

### 4.10 Test Support

- `RecordingBackend` stores records for assertions.
- `CallbackBackend` provides controllable slow or gated callbacks for async
  tests.
- The test executable contains 15 test functions and 58 runtime checks.

## 5. Architectural Layers and Dependencies

| Layer | Components | Allowed dependencies |
|---|---|---|
| Application / call site | User code, `MGKL_LOGKIT_*` macros | Public headers |
| Facade / frontend | `Logger`, `LogManager`, `CreateDefaultLogger`, `LoggerConfig` | Core domain types, `LogBackend` SPI, built-in backends |
| Core domain | `Level`, `SourceLocation`, `LogRecord` | Standard library only |
| Backend SPI | `LogBackend` | Core domain |
| Presentation strategy | `Formatter`, `TextFormatter` | Core domain |
| Built-in backends | Stream, rotating file, fanout, filter, async, callback, null | SPI, core domain, formatter |
| Optional adapters | `SpdlogBackend`, `GlogBackend` | SPI, core domain, third-party libraries |
| Test utilities | `RecordingBackend`, test harness | SPI, core domain |

Dependency rules observed in the code:

- Core headers never include third-party headers.
- Concrete backends depend on the `LogBackend` interface, not on `Logger`.
- `Logger` depends on the `LogBackend` interface, not on concrete backends.
- `LogManager` uses constructor/factory injection through `Logger` and
  `CreateDefaultLogger`; it is the only process-wide registry.
- Decorators hold `std::shared_ptr<LogBackend>` and can wrap any backend.
- No circular dependencies exist between headers or source files.

## 6. Data Architecture

### Domain Model

- `LogRecord` is the central immutable input to backends (passed as
  `const LogRecord&`).
- `SourceLocation` is a value object embedded in `LogRecord`.
- `Level` is a scoped enum with `std::uint8_t` storage.
- `Logger::State` is the mutable channel state: name, atomic level, backend.
- `LogManager::Registry` is the process-wide state: default logger pointer and
  named logger map.

### Record Lifecycle

1. The macro checks `ShouldLog` before evaluating arguments.
2. `Logger::Log` formats the message into `LogRecord::message` and fills
   metadata.
3. `Logger::Emit` copies the logger name into the record and calls
   `LogBackend::Write`.
4. Synchronous backends consume the record during the call.
5. `AsyncBackend` copies the record into its bounded `std::deque<LogRecord>`;
   the worker moves records out before calling the wrapped backend.
6. `FanoutBackend` passes the same const reference to each child in order.

### Persistence and Output

- Console output is line-oriented text.
- File output is line-oriented text with size-based rotation; backup files use
  numeric suffixes.
- No database, repository layer, cache, schema migration, or external data
  store exists.
- The only file-system state is the rotating log file set and the temporary
  files created by tests.

### Validation and Transformation

- Format strings are validated at compile time via `std::format_string`.
- `ParseLevel` validates external level names and returns `std::nullopt` for
  unknown values.
- `LoggerConfig` values are normalized where needed: async capacity clamps to
  at least 1; negative `max_files` clamps to 0.
- Argument formatting happens in the frontend; line layout and color rendering
  happen in `TextFormatter`; third-party field mapping happens in adapters.

## 7. Cross-Cutting Concerns Implementation

### Authentication and Authorization

Not applicable: the project is an in-process logging library with no network
surface, identity model, or permission system.

### Error Handling and Resilience

- Core `LogBackend::Write`/`Flush` contract requires no exceptions to escape.
- Core implementations avoid explicit throws; file operations use
  `std::error_code` and stream state checks.
- `RotatingFileBackend` falls back to stderr if the log file cannot be opened
  or reopened.
- `SpdlogBackend` catches third-party exceptions when C++ exceptions are
  enabled.
- `AsyncBackend` uses a bounded queue with drop-new behavior and exposes
  `DroppedCount()`; the destructor drains queued records and joins the worker.
- `Logger` and `LogBackend` avoid RTTI and do not use dynamic casts.
- No signal handler, crash handler, or fatal log path is implemented.

### Logging and Monitoring

- The library itself is the logging infrastructure; it does not log about its
  own internal operations.
- Operational signals available to applications: `AsyncBackend::DroppedCount()`,
  stderr fallback output, and backend-specific output/flush behavior.
- Adapters delegate monitoring and diagnostics to the wrapped library.

### Validation

- Compile-time validation of message format strings.
- Case-insensitive level parsing with optional aliases.
- Defensive null checks for backends, streams, formatters, and callbacks.
- Backend contract enforcement relies on implementation discipline and tests.

### Configuration Management

- Configuration is programmatic through `LoggerConfig` and
  `LogManager::SetDefault`.
- No configuration file or environment-variable loader is implemented.
- Without explicit configuration, `LogManager::Default()` creates a stderr,
  INFO-level logger lazily.
- Third-party adapters leave configuration (sinks, patterns, rotation,
  levels) to the wrapped library.

## 8. Service Communication Patterns

Not applicable as a service architecture: there are no network protocols,
service boundaries, discovery mechanisms, or remote APIs.

In-process communication patterns:

- Synchronous virtual calls from `Logger` to `LogBackend`.
- Decorator forwarding from composite backends to wrapped backends.
- Asynchronous handoff through `AsyncBackend`'s mutex-protected queue and
  condition variables.
- Callback invocation through `CallbackBackend`.
- Field translation at adapter boundaries to spdlog or glog.

## 9. Technology-Specific Architectural Patterns

### C++20 Language and Library Usage

- `std::format` / `std::format_string` for compile-time checked formatting.
- `std::chrono::system_clock` for record timestamps.
- `std::filesystem` for file size and rotation operations.
- `std::shared_ptr` for shared backend ownership and logger state.
- `std::atomic` for logger levels and the default logger pointer.
- `std::mutex`, `std::condition_variable`, `std::thread`, and `std::deque` for
  asynchronous delivery.
- `enum class` with fixed underlying type for `Level`.
- `constexpr` and `noexcept` for simple accessors and level conversion.

### Interface and Polymorphism Patterns

- Abstract base classes with virtual destructors: `LogBackend`, `Formatter`.
- `final` on concrete implementations.
- Header-only template facade for formatting; runtime polymorphism only at the
  backend boundary.
- `explicit operator bool` for logger validity checks.

### Concurrency Model

- `Logger::State::level`: relaxed atomic load/store.
- `LogManager` default pointer: atomic `shared_ptr` load/store; registry mutex
  protects named loggers and slow-path initialization.
- `StreamBackend` / `RotatingFileBackend`: per-instance mutex around writes and
  flushes.
- `AsyncBackend`: mutex-protected deque, two condition variables, one worker
  thread, atomic dropped counter.
- `RecordingBackend`: mutex-protected vector.
- Backend implementations are required to be safe for concurrent `Write` and
  `Flush` calls.

### Build System Patterns

- Static library target `mgkl_logkit` with alias `mgkl::logkit`.
- Public include directories via generator expressions.
- Optional adapter targets guarded by CMake options.
- Compiler warnings: `/W4` for MSVC; `-Wall -Wextra -Wpedantic` for GCC/Clang.
- `Threads::Threads` linked publicly.
- Test registration through CTest.

## 10. Implementation Patterns

### Interface Design

- Narrow SPI: two methods on `LogBackend`.
- Separate presentation strategy: `Formatter` is not part of the backend SPI.
- Value-handle facade: `Logger` hides shared state and exposes value semantics.
- Null-object pattern for disabled logging.

### Object Lifetime and Composition

- `Logger` copies share `Logger::State` and therefore share level changes.
- Named loggers get independent `Logger::State` objects but share the default
  backend.
- `LogManager::SetDefault` clears cached named loggers; existing handles keep
  their own backend references alive through `shared_ptr`.
- `CreateDefaultLogger` composes concrete backends without subclassing.
- `AsyncBackend` owns its worker thread and joins it in the destructor.

### Concurrency and Locking

- Formatting happens before taking backend output locks where possible.
- `StreamBackend` locks only around the write and flush.
- `RotatingFileBackend` formats before locking, then performs open/rotation/write
  under the mutex.
- `AsyncBackend::Flush` waits for `queue_.empty() && !busy_` and then flushes
  the wrapped backend.
- `AsyncBackend::Write` drops new records when the queue is at capacity and
  increments the dropped counter.

### Error Handling

- Null checks before dereferencing optional collaborators.
- Stream fallback for failed file opens.
- Adapter exception guards around third-party calls when exceptions are
  enabled.
- Test harness reports failed checks to stderr and returns a non-zero exit code.

### Code Organization Conventions

- Public headers mirror implementation units under their subsystem
directories under `src/`.
- Adapters live in their own subdirectories and are compiled only when enabled.
- Header guards use `MGKL_LOGKIT_<PATH>_<FILE>_H_`.
- Namespace `mgkl::logkit`; types and functions use PascalCase; variables use
  snake_case; class members use trailing underscores; enum values use
  `kCamelCase`.
- Comments and documentation are written in English.
- Source lines stay within 80 columns.

## 11. Testing Architecture

### Test Harness

- Single executable target `mgkl_logkit_tests` built from
  `tests/logkit_test.cc`.
- Custom assertion macro `MGKL_LOGKIT_TEST_CHECK` records counts in a
  function-local static `TestState` and prints failures to stderr.
- `main` runs 15 test functions and returns non-zero on failure.
- The suite executes 58 runtime checks.

### Test Boundaries and Techniques

- **Frontend unit tests**: level filtering, field population, lazy argument
  evaluation, null logger behavior, dynamic level changes.
- **Backend tests**:
  - `RecordingBackend` for in-memory assertions.
  - `CallbackBackend` for callback behavior.
  - `StreamBackend` with `std::tmpfile()`.
  - `RotatingFileBackend` with temporary directories and backup-file checks.
- **Decorator tests**: fanout, per-branch filtering, async ordering, async queue
  overflow and drop count.
- **Factory tests**: default logger with file output and async enabled.
- **Manager tests**: default logger, named logger sharing, shutdown and lazy
  recreation.
- **Concurrency test**: four threads logging 200 records each into a shared
  logger.
- **Synchronization in tests**: condition variables gate the slow callback used
  to force async queue overflow deterministically.

### Test Doubles

- `RecordingBackend`: records every `LogRecord` for assertions.
- `CallbackBackend` with lambdas: captures invocations or blocks the worker.
- Temporary files and directories are scoped and removed after assertions to
  release file handles on Windows.

### Coverage Gaps

- Optional spdlog and glog adapters are not built in the default configuration
  and have no automated tests in the default build.
- No crash/signal-path tests.
- No install/export packaging tests.

### Commands

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

## 12. Deployment Architecture

- **Artifact**: static library `mgkl_logkit` (`libmgkl_logkit.a` or
  `mgkl_logkit.lib`), plus optional static adapter libraries.
- **Consumer integration**: add the project with `add_subdirectory` or
  `FetchContent` and link `mgkl::logkit`; include `include/mgkl/logkit/...`.
- **Install/export**: `INSTALL_INTERFACE` include generator expressions are
  present, but no `install()` or package export rules are implemented yet.
- **Runtime topology**: in-process library; no server, container, cloud
  service, or external daemon.
- **Configuration**: compile-time CMake options for tests, examples, and
  optional adapters; runtime configuration through `LoggerConfig` in
  application code.
- **Platform requirements**: C++20 compiler and thread support; Windows uses
  `_isatty`/`localtime_s`, POSIX uses `isatty`/`localtime_r`.

## 13. Extension and Evolution Patterns

### Adding a New Backend

1. Add a header under `include/mgkl/logkit/backend/` deriving from
   `LogBackend`.
2. Implement `Write(const LogRecord&)` and `Flush()`.
3. Ensure thread safety, no retained references, and no escaping exceptions.
4. Add the source file to the `mgkl_logkit` target in `CMakeLists.txt`.
5. Add tests using `RecordingBackend` or temporary files where applicable.
6. Document the backend in `README.md` and this blueprint.

### Adding a Third-Party Adapter

1. Add a header under `include/mgkl/logkit/adapter/`.
2. Include the third-party header only in adapter files.
3. Map `Level`, `SourceLocation`, `logger_name`, `message`, and timestamp to the
   target library.
4. Catch third-party exceptions at the boundary when exceptions are enabled.
5. Add an optional CMake option and adapter target following
   `MGKL_LOGKIT_WITH_SPDLOG` / `MGKL_LOGKIT_WITH_GLOG`.
6. Keep configuration and lifecycle ownership with the third-party library.
7. Add adapter tests guarded by the corresponding CMake option.

### Adding a New Formatter

1. Implement `Formatter::Format(const LogRecord&) const`.
2. Pass it to `StreamBackend` or `RotatingFileBackend`.
3. Keep formatting thread-safe and side-effect free.

### Adding a Decorator Backend

1. Derive from `LogBackend` and hold one or more
   `std::shared_ptr<LogBackend>` children.
2. Forward `Write` and `Flush` according to the desired policy.
3. Preserve the backend contract and avoid blocking the frontend unless
   explicitly intended.

### Adding a Level

1. Update `Level`, `ToString`, and `ParseLevel` in `log_level.h`.
2. Update `TextFormatter` color mapping.
3. Update adapter level mapping.
4. Add frontend and adapter tests.
5. Preserve enum ordering because level comparisons rely on numeric order.

### Structured Fields Extension

`LogRecord` currently carries a single formatted message. A future structured
field list should own its strings, be copied safely by `AsyncBackend`, be
ignored by existing backends by default, and be rendered by text/JSON formatters
or mapped by adapters.

### Compatibility and Deprecation

- Keep the `LogBackend` SPI stable; adding new virtual methods requires a
  default implementation or a new interface to avoid breaking existing
  backends.
- Preserve header paths and namespace `mgkl::logkit` for source compatibility.
- No formal API/ABI versioning policy or deprecation mechanism exists yet.

### Integration Patterns

- **Constructor injection**: pass a `Logger` or `shared_ptr<LogBackend>` into
  library classes.
- **Null default**: embed a default-constructed `Logger` and replace it when
  configured.
- **Callback bridge**: use `CallbackBackend` to forward records to legacy or
  platform-specific logging.
- **Anti-corruption layer**: adapters translate core records without leaking
  third-party types into core headers.

## 14. Architectural Pattern Examples

### 14.1 Port and Adapter: `LogBackend` and `StreamBackend`

```cpp
class LogBackend {
 public:
  virtual ~LogBackend() = default;
  virtual void Write(const LogRecord& record) = 0;
  virtual void Flush() = 0;
};

class StreamBackend final : public LogBackend {
 public:
  StreamBackend(FILE* stream, std::shared_ptr<Formatter> formatter);
  void Write(const LogRecord& record) override;
  void Flush() override;
};
```

The SPI depends only on the domain record. Concrete output classes implement
the port without exposing their details to `Logger`.

### 14.2 Frontend Template Formatting: `Logger::Log`

```cpp
template <class... Args>
void Log(Level level, SourceLocation location,
         std::format_string<Args...> fmt, Args&&... args) const {
  if (!ShouldLog(level)) return;
  LogRecord record;
  record.level = level;
  record.timestamp = std::chrono::system_clock::now();
  record.location = location;
  record.thread_id = std::this_thread::get_id();
  record.message = std::format(fmt, std::forward<Args>(args)...);
  Emit(std::move(record));
}
```

The template keeps format validation at compile time while `Emit` hides shared
state in the implementation file.

### 14.3 Decorator: `FilterBackend` and `FanoutBackend`

```cpp
class FilterBackend final : public LogBackend {
 public:
  FilterBackend(Level min_level, std::shared_ptr<LogBackend> backend)
      : min_level_(min_level), backend_(std::move(backend)) {}

  void Write(const LogRecord& record) override {
    if (backend_ && record.level != Level::kOff &&
        record.level >= min_level_) {
      backend_->Write(record);
    }
  }
  void Flush() override {
    if (backend_) backend_->Flush();
  }
};
```

Decorators implement the same SPI as the objects they wrap, enabling arbitrary
composition (for example, a filtered branch inside a fanout, or async wrapping
a file backend).

### 14.4 Async Queue and Worker: `AsyncBackend`

```cpp
void AsyncBackend::Write(const LogRecord& record) {
  if (!backend_) return;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (stop_) return;
    if (queue_.size() >= capacity_) {
      dropped_.fetch_add(1, std::memory_order_relaxed);
      return;
    }
    queue_.push_back(record);
  }
  cv_.notify_one();
}

void AsyncBackend::WorkerLoop() {
  for (;;) {
    LogRecord record;
    {
      std::unique_lock<std::mutex> lock(mutex_);
      cv_.wait(lock, [this] { return stop_ || !queue_.empty(); });
      if (stop_ && queue_.empty()) return;
      record = std::move(queue_.front());
      queue_.pop_front();
      busy_ = true;
    }
    if (backend_) backend_->Write(record);
    {
      std::lock_guard<std::mutex> lock(mutex_);
      busy_ = false;
      if (queue_.empty()) flushed_cv_.notify_all();
    }
  }
}
```

The queue owns copies of records, the worker drains in FIFO order, and `Flush`
uses the `busy_` flag to wait for the in-flight record.

### 14.5 Adapter Mapping: `SpdlogBackend`

```cpp
void SpdlogBackend::Write(const LogRecord& record) {
  if (!logger_) return;
  const spdlog::source_loc location(record.location.file,
                                    static_cast<int>(record.location.line),
                                    record.location.function);
  logger_->log(location, ToSpdlogLevel(record.level), "{}",
               record.message);
}
```

The adapter translates core fields into the third-party API and leaves sink,
pattern, and level configuration to spdlog.

### 14.6 Factory Composition: `CreateDefaultLogger`

```cpp
if (config.console) {
  const bool color = ResolveColor(config.color, stderr);
  backends.push_back(std::make_shared<StreamBackend>(
      stderr, std::make_shared<TextFormatter>(color)));
}
if (config.file.has_value()) {
  backends.push_back(std::make_shared<RotatingFileBackend>(
      *config.file, config.max_file_bytes, config.max_files,
      std::make_shared<TextFormatter>(false)));
}
if (backends.empty()) {
  backend = std::make_shared<NullBackend>();
} else if (backends.size() == 1) {
  backend = backends.front();
} else {
  backend = std::make_shared<FanoutBackend>(std::move(backends));
}
if (config.async) {
  backend = std::make_shared<AsyncBackend>(
      std::move(backend), config.async_queue_capacity);
}
return Logger("", config.level, std::move(backend));
```

The factory is the single place where built-in backends are wired into the
default configuration.

### 14.7 Registry and Dependency Injection: `LogManager`

```cpp
Logger LogManager::Default() {
  Registry& registry = GetRegistry();
  std::shared_ptr<const Logger> current =
      registry.default_logger.load(std::memory_order_acquire);
  if (current) return *current;

  std::lock_guard<std::mutex> lock(registry.mutex);
  return EnsureDefaultLocked(registry);
}

Logger LogManager::Get(std::string_view name) {
  Registry& registry = GetRegistry();
  std::lock_guard<std::mutex> lock(registry.mutex);
  Logger base = EnsureDefaultLocked(registry);
  std::string key(name);
  auto it = registry.named_loggers.find(key);
  if (it != registry.named_loggers.end()) return it->second;
  Logger logger = base.Derive(key);
  registry.named_loggers.emplace(std::move(key), logger);
  return logger;
}
```

`LogManager` is the only global registry; the fast path for the default logger
uses an atomic shared pointer.

### 14.8 Test Double: `RecordingBackend`

```cpp
class RecordingBackend final : public LogBackend {
 public:
  void Write(const LogRecord& record) override {
    std::lock_guard<std::mutex> lock(mutex_);
    records_.push_back(record);
  }
  void Flush() override {}
  std::vector<LogRecord> Records() const;
  std::vector<std::string> Messages() const;
  void Clear();
 private:
  mutable std::mutex mutex_;
  std::vector<LogRecord> records_;
};
```

## 15. Architectural Decision Records

### ADR-001: Single `LogBackend` SPI

- **Context**: The library needs to support console, file, composite, async, and
  third-party outputs without duplicating frontend logic.
- **Decision**: Define one backend interface with `Write` and `Flush`; make all
  outputs and decorators implement it.
- **Consequences**: Adapters are small; new outputs compose freely; all
  backends must independently satisfy the thread-safety and no-throw contract.
- **Alternatives considered**: Separate logger/sink/formatter interfaces (more
  concepts and overlap); templated backend policies (compile-time coupling and
  larger headers).

### ADR-002: Frontend Message Formatting, Backend Presentation

- **Context**: Format validation and lazy evaluation belong at the call site,
  while output layout belongs to the destination.
- **Decision**: The frontend formats arguments into `LogRecord::message` using
  `std::format`; text backends use `Formatter` for timestamps, levels, colors,
  and layout; adapters may delegate layout to the third-party library.
- **Consequences**: Filtered calls avoid formatting; compile-time checks are
  preserved; backend-specific presentation remains possible.
- **Alternatives considered**: Passing format strings and type-erased arguments
  to backends (complex, harder to keep compile-time checks and async safety).

### ADR-003: Copyable `Logger` Handle with Shared State

- **Context**: Loggers need to be stored in library classes, passed by value,
  and updated safely across threads.
- **Decision**: `Logger` holds `std::shared_ptr<State>`; copies share state and
  level; default-constructed `Logger` is a disabled no-op.
- **Consequences**: Cheap copies and safe injection; level updates are visible
  through all copies; lifetime is managed by shared ownership.
- **Alternatives considered**: Raw pointers to global loggers (lifetime risk);
  reference-counted per-call wrappers (more allocation and API noise).

### ADR-004: Decorators for Cross-Cutting Behavior

- **Context**: Fanout, per-output filtering, and asynchronous delivery should
  combine independently.
- **Decision**: Implement `FanoutBackend`, `FilterBackend`, and `AsyncBackend`
  as `LogBackend` decorators.
- **Consequences**: Arbitrary nesting; no changes to `Logger`; ordering and
  drop semantics are explicit in the composition.
- **Alternatives considered**: Subclassing `Logger` for each variant (class
  explosion); adding flags to a monolithic backend (harder to test and extend).

### ADR-005: Owning Strings in `LogRecord`

- **Context**: Records cross thread boundaries in `AsyncBackend`.
- **Decision**: `LogRecord` owns `std::string` fields for logger name and
  message; `Write` receives a const reference; async copies into its queue.
- **Consequences**: Safe lifetime in async mode; synchronous backends avoid
  copies; one allocation per non-SSO string on the logging path.
- **Alternatives considered**: `std::string_view` fields (dangling risk in
  async mode); pooled buffers (premature optimization).

### ADR-006: Factory-Assembled Default Logger and Lazy Manager Default

- **Context**: Applications need a zero-configuration default and a way to
  replace it at startup.
- **Decision**: `CreateDefaultLogger(LoggerConfig)` builds the backend graph;
  `LogManager::Default()` lazily creates a stderr/INFO default when unset.
- **Consequences**: `MGKL_LOGKIT_INFO` works without initialization; startup
  configuration is a single `SetDefault` call; default logger fast path is an
  atomic shared pointer.
- **Alternatives considered**: Requiring explicit initialization (more
  boilerplate); hard-coded global singleton (harder to test and replace).

### ADR-007: Optional Adapters with Isolated Dependencies

- **Context**: Integrating spdlog/glog must not force dependencies on all
  users.
- **Decision**: Keep core headers dependency-free; place adapters in separate
  headers/targets gated by CMake options; adapters map fields only.
- **Consequences**: Core builds with no third-party packages; adapter
  configuration remains with the third-party library; adapters need separate
  build/test jobs when enabled.
- **Alternatives considered**: Bundling a third-party logger in the core
  (dependency and ABI burden); compile-time backend templates in public headers
  (leaks third-party types).

### ADR-008: No-Throw Core Contract and Thread-Safe Backends

- **Context**: Logging failures must not destabilize application logic.
- **Decision**: Require backends to be thread-safe and not throw; catch
  third-party exceptions in adapters when exceptions are enabled; keep core
  free of explicit throws and RTTI.
- **Consequences**: Core works with `-fno-exceptions`; adapters isolate
  third-party failure modes; file-open failures fall back to stderr; async
  overflow is handled by dropping and counting.
- **Alternatives considered**: Propagating exceptions to call sites (logging
  could crash business logic); global locks in the frontend (contention).

### ADR-009: C++20 `std::format` at the Call Site

- **Context**: Format strings should be type-safe and validated early.
- **Decision**: Use `std::format` and `std::format_string` in the `Logger::Log`
  template; provide `MGKL_LOGKIT_*` macros for lazy evaluation.
- **Consequences**: No printf-style varargs; compile-time format checking;
  requires C++20 toolchains.
- **Alternatives considered**: iostreams (slower, verbose); printf-style
  varargs (type-unsafe); third-party formatting library (extra dependency).

### ADR-010: Built-In Rotation with Single-Process Assumption

- **Context**: The default file backend needs bounded disk usage without
  external dependencies.
- **Decision**: Rotate by size in `RotatingFileBackend`, keeping numbered
  backups; fall back to stderr on open failure; document single-process
  assumption.
- **Consequences**: No external dependency; multi-process writers require
  external rotation or per-process files; rotation operations occur under the
  backend mutex.
- **Alternatives considered**: External logrotate only (less convenient for
  zero-config use); daily rotation (additional timer/state complexity).

### ADR-011: Custom Test Harness and In-Memory Backends

- **Context**: The core has no third-party dependencies and tests should run
  with only a C++20 compiler and CMake.
- **Decision**: Use a small custom assertion harness and in-memory
  `RecordingBackend`/`CallbackBackend` test doubles.
- **Consequences**: Fast, dependency-free tests; no test discovery or rich
  assertion diagnostics; optional adapters require separate test coverage when
  dependencies are available.
- **Alternatives considered**: GoogleTest/Catch2 (extra dependency); relying
  only on manual example runs (no regression protection).

## 16. Architecture Governance

### Automated Checks Present

- Compiler warnings enabled for the library and tests.
- CTest target `mgkl_logkit_tests` covering frontend, built-in backends,
  decorators, factory, registry, and concurrency.
- Header dependency boundary: core headers contain no third-party includes.
- Optional adapters excluded from the default build unless explicitly enabled.
- Code formatting conventions: 80-column code lines, include grouping, naming
  conventions, English comments and documentation.

### Governance Gaps

- No CI configuration is present in the repository.
- No `clang-format` or `clang-tidy` configuration files are present.
- No sanitizer (ASan/TSan) build preset is defined.
- Optional adapters are not exercised by the default test run.
- No install/export or downstream-consumer test exists.
- No formal API/ABI versioning or deprecation policy exists.

### Recommended Practices

- Add CI jobs for GCC, Clang, and MSVC with C++20, plus an exceptions-disabled
  build.
- Build and test optional adapters in separate CI jobs with their dependencies
  installed.
- Run TSan for async/concurrency tests and ASan/UBSan for the test suite.
- Add `install()`/export rules and a consumer smoke test before publishing
  package artifacts.
- Update this blueprint whenever the SPI, layer boundaries, or extension points
  change.

## 17. Blueprint for New Development

### Development Workflow

1. Identify whether the change is frontend, backend, formatter, adapter, or
   build/test infrastructure.
2. Add or update the public header under `include/mgkl/logkit/` (core) or
   its subsystem directory (`backend/`, `formatter/`, `adapter/`).
3. Implement in the matching subsystem directory under `src/` (or header-only
   for small stateless types).
4. Wire the source into the appropriate CMake target.
5. Add focused tests using `RecordingBackend` or temporary files.
6. Run the build and CTest suite.
7. Update `README.md` and this blueprint if the architecture or public API
   changes.

### Templates

#### New Backend Skeleton

```cpp
// include/mgkl/logkit/backend/example_backend.h
#ifndef MGKL_LOGKIT_BACKEND_EXAMPLE_BACKEND_H_
#define MGKL_LOGKIT_BACKEND_EXAMPLE_BACKEND_H_

#include <mutex>

#include "mgkl/logkit/log_backend.h"

namespace mgkl::logkit {

class ExampleBackend final : public LogBackend {
 public:
  void Write(const LogRecord& record) override;
  void Flush() override;

 private:
  std::mutex mutex_;
};

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_BACKEND_EXAMPLE_BACKEND_H_
```

#### New Adapter Skeleton

```cpp
// include/mgkl/logkit/adapter/example_backend.h
#ifndef MGKL_LOGKIT_ADAPTER_EXAMPLE_BACKEND_H_
#define MGKL_LOGKIT_ADAPTER_EXAMPLE_BACKEND_H_

#include "mgkl/logkit/log_backend.h"

namespace mgkl::logkit {

class ExampleBackend final : public LogBackend {
 public:
  void Write(const LogRecord& record) override;
  void Flush() override;
};

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_ADAPTER_EXAMPLE_BACKEND_H_
```

#### New Test Pattern

```cpp
void TestExampleBackend() {
  auto backend = std::make_shared<RecordingBackend>();
  Logger logger("example", Level::kInfo, backend);
  MGKL_LOGKIT_INFO_TO(logger, "value={}", 42);
  const std::vector<std::string> messages = backend->Messages();
  MGKL_LOGKIT_TEST_CHECK(messages.size() == 1);
  if (messages.size() == 1) {
    MGKL_LOGKIT_TEST_CHECK(messages[0] == "value=42");
  }
}
```

### Common Pitfalls

- Do not include third-party headers from core headers or source files.
- Do not retain a `const LogRecord&` after `Write` returns; copy it for async
  or deferred work.
- Do not let exceptions escape `Write`/`Flush`; catch at adapter boundaries.
- Do not block in the logging hot path unless using an explicitly asynchronous
  backend.
- Do not call `AsyncBackend::Flush` from the worker thread or from inside a
  wrapped backend callback; it can deadlock waiting for itself.
- Do not add non-thread-safe callbacks to `CallbackBackend` when shared across
  threads.
- Do not reorder `Level` values; comparisons rely on their numeric order.
- Do not forget `LogManager::Shutdown()` at the end of `main` for deterministic
  flushing and worker join.
- On Windows, release file handles before deleting temporary log files in tests.
- Do not rely on the process-wide registry during static destruction.
- Do not change `LogBackend` without updating all built-in backends, adapters,
  and tests.

### Keeping This Blueprint Current

Update this document when adding a backend, adapter, decorator, formatter,
public macro, configuration field, CMake target, or concurrency mechanism.
Keep the component diagram, layer table, ADR list, and extension guidance
aligned with the implementation and test suite.
