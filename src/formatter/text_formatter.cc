#include "mgkl/logkit/formatter/text_formatter.h"

#include <chrono>
#include <cstdio>
#include <ctime>
#include <format>
#include <string>
#include <string_view>

namespace mgkl::logkit {
namespace {

const char* BaseName(const char* path) {
  if (path == nullptr) return "";
  const char* base = path;
  for (const char* p = path; *p != '\0'; ++p) {
    if (*p == '/' || *p == '\\') base = p + 1;
  }
  return base;
}

const char* LevelColor(Level level) {
  switch (level) {
    case Level::kTrace:
      return "\x1b[90m";
    case Level::kDebug:
      return "\x1b[36m";
    case Level::kInfo:
      return "\x1b[32m";
    case Level::kWarn:
      return "\x1b[33m";
    case Level::kError:
      return "\x1b[31m";
    case Level::kCritical:
      return "\x1b[1;31m";
    case Level::kOff:
      return "";
  }
  return "";
}

}  // namespace

TextFormatter::TextFormatter(bool color) : color_(color) {}

std::string TextFormatter::Format(const LogRecord& record) const {
  const auto seconds =
      std::chrono::time_point_cast<std::chrono::seconds>(record.timestamp);
  const auto millis = std::chrono::duration_cast<std::chrono::milliseconds>(
                          record.timestamp - seconds)
                          .count();
  const std::time_t time =
      std::chrono::system_clock::to_time_t(record.timestamp);
  std::tm local_tm{};
#if defined(_WIN32)
  localtime_s(&local_tm, &time);
#else
  localtime_r(&time, &local_tm);
#endif
  char time_buf[32];
  std::strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", &local_tm);

  const std::string_view time_text(time_buf);
  const std::string_view level_text = ToString(record.level);
  const char* file = BaseName(record.location.file);
  const std::string logger_segment =
      record.logger_name.empty() ? std::string()
                                 : std::format("[{}] ", record.logger_name);

  if (!color_) {
    return std::format("{}.{:03d} [{}] {}[{}:{}] {}", time_text, millis,
                       level_text, logger_segment, file,
                       record.location.line, record.message);
  }
  return std::format("{}.{:03d} [{}{}\x1b[0m] {}[{}:{}] {}", time_text,
                     millis, LevelColor(record.level), level_text,
                     logger_segment, file, record.location.line,
                     record.message);
}

}  // namespace mgkl::logkit
