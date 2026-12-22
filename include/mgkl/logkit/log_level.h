#ifndef MGKL_LOGKIT_LOG_LEVEL_H_
#define MGKL_LOGKIT_LOG_LEVEL_H_

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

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

// Parses a level name case-insensitively. Returns std::nullopt if unknown.
inline std::optional<Level> ParseLevel(std::string_view name) noexcept {
  auto equals_ignore_case = [](std::string_view lhs,
                               std::string_view rhs) noexcept {
    if (lhs.size() != rhs.size()) return false;
    for (std::size_t i = 0; i < lhs.size(); ++i) {
      const auto left = static_cast<unsigned char>(lhs[i]);
      const auto right = static_cast<unsigned char>(rhs[i]);
      if (std::tolower(left) != std::tolower(right)) return false;
    }
    return true;
  };

  if (equals_ignore_case(name, "trace")) return Level::kTrace;
  if (equals_ignore_case(name, "debug")) return Level::kDebug;
  if (equals_ignore_case(name, "info")) return Level::kInfo;
  if (equals_ignore_case(name, "warn") ||
      equals_ignore_case(name, "warning")) {
    return Level::kWarn;
  }
  if (equals_ignore_case(name, "error")) return Level::kError;
  if (equals_ignore_case(name, "critical") ||
      equals_ignore_case(name, "fatal")) {
    return Level::kCritical;
  }
  if (equals_ignore_case(name, "off")) return Level::kOff;
  return std::nullopt;
}

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_LOG_LEVEL_H_
