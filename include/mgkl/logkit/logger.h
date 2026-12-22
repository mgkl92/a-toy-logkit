#ifndef MGKL_LOGKIT_LOGGER_H_
#define MGKL_LOGKIT_LOGGER_H_

#include <cstdint>
#include <format>
#include <memory>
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

namespace detail {
struct LoggerAccess;
}  // namespace detail

class Logger {
 public:
  Logger();

  bool ShouldLog(Level level) const;

  void SetLevel(Level level);

  Level GetLevel() const;

  void Flush() const noexcept;

  void Close() noexcept;

  explicit operator bool() const noexcept;

  template <class... Args>
  void Log(Level level, std::source_location location,
           std::format_string<Args...> fmt, Args&&... args) const {
    if (!ShouldLog(level)) return;
    Dispatch(level, location.file_name(),
             static_cast<std::uint32_t>(location.line()),
             location.function_name(),
             std::format(fmt, std::forward<Args>(args)...));
  }

  template <class... Args>
  void Log(Level level, std::format_string<Args...> fmt, Args&&... args) const {
    Log(level, std::source_location{}, fmt, std::forward<Args>(args)...);
  }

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

 private:
  friend struct detail::LoggerAccess;

  struct State;

  void Dispatch(Level level, const char* file, std::uint32_t line,
                const char* function, std::string message) const;

  std::shared_ptr<State> state_;
};

}  // namespace mgkl::logkit

#endif
