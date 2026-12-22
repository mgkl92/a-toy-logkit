#ifndef MGKL_LOGKIT_LOG_H_
#define MGKL_LOGKIT_LOG_H_

#include <chrono>
#include <cstdint>
#include <format>
#include <memory>
#include <string>
#include <thread>
#include <utility>

namespace mgkl::logkit {

enum class Level : std::uint8_t {
  kTrace = 0,
  kDebug,
  kInfo,
  kWarn,
  kError,
  kCritical,
  kOff,
};

constexpr const char* ToString(Level level) noexcept {
  switch (level) {
    case Level::kTrace:
      return "TRACE";
    case Level::kDebug:
      return "DEBUG";
    case Level::kInfo:
      return "INFO";
    case Level::kWarn:
      return "WARN";
    case Level::kError:
      return "ERROR";
    case Level::kCritical:
      return "CRITICAL";
    case Level::kOff:
      return "OFF";
  }
  return "UNKNOWN";
}

struct SourceLocation {
  const char* file = "";
  std::uint32_t line = 0;
  const char* function = "";
};

struct LogRecord {
  Level level = Level::kInfo;
  std::chrono::system_clock::time_point timestamp;
  SourceLocation location;
  std::thread::id thread_id;
  std::string message;
};

// Backend SPI. Implementations must be thread-safe and must not retain
// references to the record after Write() returns.
class LogBackend {
 public:
  virtual ~LogBackend() = default;

  virtual void Write(const LogRecord& record) = 0;
  virtual void Flush() = 0;
};

// Copyable handle to a logging channel. A default-constructed Logger is a
// disabled no-op and safe to embed in library classes.
class Logger {
 public:
  Logger();
  Logger(Level level, std::shared_ptr<LogBackend> backend);

  bool ShouldLog(Level level) const noexcept;
  void SetLevel(Level level) noexcept;
  Level GetLevel() const noexcept;
  void Flush() const;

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

  explicit operator bool() const noexcept { return state_ != nullptr; }

 private:
  struct State;

  void Emit(LogRecord record) const;

  std::shared_ptr<State> state_;
};

// Process-wide default logger used by the MGKL_LOGKIT_* macros.
Logger DefaultLogger();
void SetDefaultLogger(Logger logger);

}  // namespace mgkl::logkit

#define MGKL_LOGKIT_LOG_TO(logger, level, ...) \
  do { \
    auto&& mgkl_logger_ref = (logger); \
    const ::mgkl::logkit::Level mgkl_level = (level); \
    if (mgkl_logger_ref.ShouldLog(mgkl_level)) { \
      mgkl_logger_ref.Log( \
          mgkl_level, \
          ::mgkl::logkit::SourceLocation{__FILE__, __LINE__, __func__}, \
          __VA_ARGS__); \
    } \
  } while (0)

#define MGKL_LOGKIT_TRACE(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::DefaultLogger(), \
                     ::mgkl::logkit::Level::kTrace, __VA_ARGS__)
#define MGKL_LOGKIT_DEBUG(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::DefaultLogger(), \
                     ::mgkl::logkit::Level::kDebug, __VA_ARGS__)
#define MGKL_LOGKIT_INFO(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::DefaultLogger(), \
                     ::mgkl::logkit::Level::kInfo, __VA_ARGS__)
#define MGKL_LOGKIT_WARN(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::DefaultLogger(), \
                     ::mgkl::logkit::Level::kWarn, __VA_ARGS__)
#define MGKL_LOGKIT_ERROR(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::DefaultLogger(), \
                     ::mgkl::logkit::Level::kError, __VA_ARGS__)
#define MGKL_LOGKIT_CRITICAL(...) \
  MGKL_LOGKIT_LOG_TO(::mgkl::logkit::DefaultLogger(), \
                     ::mgkl::logkit::Level::kCritical, __VA_ARGS__)

#define MGKL_LOGKIT_TRACE_TO(logger, ...) \
  MGKL_LOGKIT_LOG_TO(logger, ::mgkl::logkit::Level::kTrace, __VA_ARGS__)
#define MGKL_LOGKIT_DEBUG_TO(logger, ...) \
  MGKL_LOGKIT_LOG_TO(logger, ::mgkl::logkit::Level::kDebug, __VA_ARGS__)
#define MGKL_LOGKIT_INFO_TO(logger, ...) \
  MGKL_LOGKIT_LOG_TO(logger, ::mgkl::logkit::Level::kInfo, __VA_ARGS__)
#define MGKL_LOGKIT_WARN_TO(logger, ...) \
  MGKL_LOGKIT_LOG_TO(logger, ::mgkl::logkit::Level::kWarn, __VA_ARGS__)
#define MGKL_LOGKIT_ERROR_TO(logger, ...) \
  MGKL_LOGKIT_LOG_TO(logger, ::mgkl::logkit::Level::kError, __VA_ARGS__)
#define MGKL_LOGKIT_CRITICAL_TO(logger, ...) \
  MGKL_LOGKIT_LOG_TO(logger, ::mgkl::logkit::Level::kCritical, __VA_ARGS__)

#endif  // MGKL_LOGKIT_LOG_H_
