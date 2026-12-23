#ifndef MGKL_LOGKIT_LOGKIT_H_
#define MGKL_LOGKIT_LOGKIT_H_

#include <concepts>
#include <cstdint>
#include <format>
#include <source_location>
#include <string>
#include <type_traits>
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

template <class LoggerConfig>
struct LoggerInit;

namespace detail {
void Dispatch(Level level, const char* file, std::uint32_t line_number,
              const char* function_name, std::string message);
}  // namespace detail

class Logger {
 public:
  Logger() = delete;

  template <class LoggerConfig>
    requires requires(const LoggerConfig& cfg) {
      {
        LoggerInit<std::remove_cvref_t<LoggerConfig>>::Run(cfg)
      } noexcept -> std::same_as<bool>;
    }
  static bool Init(const LoggerConfig& cfg) noexcept {
    return LoggerInit<std::remove_cvref_t<LoggerConfig>>::Run(cfg);
  }

  static void Shutdown() noexcept;

  static bool IsEnabled() noexcept;

  static bool ShouldLog(Level level) noexcept;

  static void SetLevel(Level level) noexcept;

  static Level GetLevel() noexcept;

  static void Flush() noexcept;

  template <class... Args>
  static void Log(Level level, std::source_location location,
                  std::format_string<Args...> fmt, Args&&... args) {
    if (!ShouldLog(level)) return;
    detail::Dispatch(level, location.file_name(),
                     static_cast<std::uint32_t>(location.line()),
                     location.function_name(),
                     std::format(fmt, std::forward<Args>(args)...));
  }

  template <class... Args>
  static void Log(Level level, std::format_string<Args...> fmt,
                  Args&&... args) {
    Log(level, std::source_location{}, fmt, std::forward<Args>(args)...);
  }
};

}  // namespace mgkl::logkit

#define MGKL_LOG_IMPL(level, ...)                                      \
  do {                                                                 \
    const ::mgkl::logkit::Level mgkl_level = (level);                  \
    if (::mgkl::logkit::Logger::IsEnabled() &&                         \
        ::mgkl::logkit::Logger::ShouldLog(mgkl_level)) {               \
      ::mgkl::logkit::Logger::Log(                                     \
          mgkl_level, ::std::source_location::current(), __VA_ARGS__); \
    }                                                                  \
  } while (0)

#define LOG_TRACE(...) MGKL_LOG_IMPL(::mgkl::logkit::Level::kTrace, __VA_ARGS__)
#define LOG_DEBUG(...) MGKL_LOG_IMPL(::mgkl::logkit::Level::kDebug, __VA_ARGS__)
#define LOG_INFO(...) MGKL_LOG_IMPL(::mgkl::logkit::Level::kInfo, __VA_ARGS__)
#define LOG_WARN(...) MGKL_LOG_IMPL(::mgkl::logkit::Level::kWarn, __VA_ARGS__)
#define LOG_ERROR(...) MGKL_LOG_IMPL(::mgkl::logkit::Level::kError, __VA_ARGS__)
#define LOG_CRITICAL(...) \
  MGKL_LOG_IMPL(::mgkl::logkit::Level::kCritical, __VA_ARGS__)

#endif
