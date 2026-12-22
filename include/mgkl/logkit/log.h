#ifndef MGKL_LOGKIT_LOG_H_
#define MGKL_LOGKIT_LOG_H_

#include <cstdint>
#include <filesystem>
#include <format>
#include <memory>
#include <optional>
#include <source_location>
#include <string>
#include <string_view>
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

constexpr const char* LevelToStr(Level level) noexcept {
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

class Logger;

// Configuration for the built-in default backend.
struct Config {
  Level level = Level::kInfo;
  bool console = true;
  bool color = false;
  std::optional<std::filesystem::path> file;

  Logger CreateLogger() const;
};

namespace detail {
struct LoggerAccess;
}  // namespace detail

// Copyable handle to a logging channel. Copies share mutable state, so Init
// and registry switches update every existing handle. A default-constructed
// Logger is a disabled no-op and safe to embed in library classes.
class Logger {
 public:
  Logger();

  // Initialize or reinitialize this handle in place. The config type owns
  // backend-specific initialization and provides CreateLogger().
  template <class ConfigT>
  bool Init(const ConfigT& config) {
    return Install(config.CreateLogger());
  }

  bool ShouldLog(Level level) const;
  void SetLevel(Level level);
  Level GetLevel() const;
  void Flush() const;
  void Shutdown();
  explicit operator bool() const;

  template <class... Args>
  void Trace(std::format_string<Args...> fmt, Args&&... args) const {
    Log(Level::kTrace, fmt, std::forward<Args>(args)...);
  }

  template <class... Args>
  void Debug(std::format_string<Args...> fmt, Args&&... args) const {
    Log(Level::kDebug, fmt, std::forward<Args>(args)...);
  }

  template <class... Args>
  void Info(std::format_string<Args...> fmt, Args&&... args) const {
    Log(Level::kInfo, fmt, std::forward<Args>(args)...);
  }

  template <class... Args>
  void Warn(std::format_string<Args...> fmt, Args&&... args) const {
    Log(Level::kWarn, fmt, std::forward<Args>(args)...);
  }

  template <class... Args>
  void Error(std::format_string<Args...> fmt, Args&&... args) const {
    Log(Level::kError, fmt, std::forward<Args>(args)...);
  }

  template <class... Args>
  void Critical(std::format_string<Args...> fmt, Args&&... args) const {
    Log(Level::kCritical, fmt, std::forward<Args>(args)...);
  }

  template <class... Args>
  void Log(Level level, std::source_location location,
           std::format_string<Args...> fmt, Args&&... args) const {
    if (!ShouldLog(level)) return;
    Emit(level, location.file_name(),
         static_cast<std::uint32_t>(location.line()),
         location.function_name(),
         std::format(fmt, std::forward<Args>(args)...));
  }

  template <class... Args>
  void Log(Level level, std::format_string<Args...> fmt,
           Args&&... args) const {
    Log(level, std::source_location{}, fmt, std::forward<Args>(args)...);
  }

 private:
  friend struct detail::LoggerAccess;

  struct State;

  bool Install(Logger created);

  void Emit(Level level, const char* file, std::uint32_t line,
            const char* function, std::string message) const;

  std::shared_ptr<State> state_;
};

// Process-wide named logger handles and default logger. Re-registering an
// existing name switches the shared state in place so existing handles follow.
class LoggerRegistry {
 public:
  static void Register(std::string name, Logger logger);
  static Logger Get(std::string_view name);
  static void SetDefault(Logger logger);
  static Logger Default();
  static void Flush();
  static void Shutdown();
};

}  // namespace mgkl::logkit

#define MGKL_LOGKIT_LOG_TO(logger, level, ...) \
  do { \
    auto&& mgkl_logger_ref = (logger); \
    const ::mgkl::logkit::Level mgkl_level = (level); \
    if (mgkl_logger_ref.ShouldLog(mgkl_level)) { \
      mgkl_logger_ref.Log( \
          mgkl_level, ::std::source_location::current(), __VA_ARGS__); \
    } \
  } while (0)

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
