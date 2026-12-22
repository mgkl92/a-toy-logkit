#include "mgkl/logkit/adapter/spdlog.h"

#include <charconv>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <spdlog/spdlog.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/stdout_sinks.h>

#include "internal/backend.h"

namespace mgkl::logkit {
namespace {

spdlog::level::level_enum ToSpdlogLevel(Level level) {
  switch (level) {
    case Level::kTrace:
      return spdlog::level::trace;
    case Level::kDebug:
      return spdlog::level::debug;
    case Level::kInfo:
      return spdlog::level::info;
    case Level::kWarn:
      return spdlog::level::warn;
    case Level::kError:
      return spdlog::level::err;
    case Level::kCritical:
      return spdlog::level::critical;
    case Level::kOff:
      return spdlog::level::off;
  }
  return spdlog::level::info;
}

std::optional<std::size_t> ParsePositiveSize(std::string_view text) {
  if (text.empty()) return std::nullopt;
  std::size_t value = 0;
  const char* begin = text.data();
  const char* end = begin + text.size();
  const auto [ptr, ec] = std::from_chars(begin, end, value);
  if (ec != std::errc() || ptr != end || value == 0) return std::nullopt;
  return value;
}

class SpdlogBackend final : public LogBackend {
 public:
  explicit SpdlogBackend(std::shared_ptr<spdlog::logger> logger)
      : logger_(std::move(logger)) {}

  void Write(const LogRecord& record) override {
    if (!logger_) return;
    const spdlog::source_loc location(
        record.location.file, static_cast<int>(record.location.line),
        record.location.function);
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || \
    defined(_CPPUNWIND)
    try {
      logger_->log(location, ToSpdlogLevel(record.level), "{}",
                   record.message);
    } catch (...) {
      // Logging must not propagate third-party exceptions.
    }
#else
    logger_->log(location, ToSpdlogLevel(record.level), "{}",
                 record.message);
#endif
  }

  void Flush() override {
    if (!logger_) return;
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || \
    defined(_CPPUNWIND)
    try {
      logger_->flush();
    } catch (...) {
    }
#else
    logger_->flush();
#endif
  }

 private:
  std::shared_ptr<spdlog::logger> logger_;
};

Logger CreateSpdlogLoggerImpl(const Config& config) {
  if (!config.console && !config.file.has_value()) {
    return detail::LoggerAccess::Make(config.level, nullptr);
  }

  std::vector<spdlog::sink_ptr> sinks;
  if (config.console) {
    if (config.color) {
      sinks.push_back(
          std::make_shared<spdlog::sinks::stderr_color_sink_mt>());
    } else {
      sinks.push_back(std::make_shared<spdlog::sinks::stderr_sink_mt>());
    }
  }

  if (config.file.has_value()) {
    const std::string filename = config.file->string();
    const auto max_files_it = config.options.find("max_files");
    const auto max_size_it = config.options.find("max_file_size");
    std::optional<std::size_t> max_files;
    std::optional<std::size_t> max_size;
    if (max_files_it != config.options.end()) {
      max_files = ParsePositiveSize(max_files_it->second);
    }
    if (max_size_it != config.options.end()) {
      max_size = ParsePositiveSize(max_size_it->second);
    }
    if (max_files.has_value() && max_size.has_value()) {
      sinks.push_back(
          std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
              filename, *max_size, *max_files));
    } else {
      sinks.push_back(
          std::make_shared<spdlog::sinks::basic_file_sink_mt>(filename));
    }
  }

  const auto pattern_it = config.options.find("pattern");
  if (pattern_it != config.options.end() && !pattern_it->second.empty()) {
    for (const auto& sink : sinks) sink->set_pattern(pattern_it->second);
  }

  auto logger = std::make_shared<spdlog::logger>(
      "mgkl_logkit", sinks.begin(), sinks.end());
  // The frontend Logger owns level filtering.
  logger->set_level(spdlog::level::trace);
  return detail::LoggerAccess::Make(
      config.level, std::make_shared<SpdlogBackend>(std::move(logger)));
}

Logger CreateSpdlogLogger(const Config& config) {
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || \
    defined(_CPPUNWIND)
  try {
    return CreateSpdlogLoggerImpl(config);
  } catch (...) {
    return detail::LoggerAccess::Make(config.level, nullptr);
  }
#else
  return CreateSpdlogLoggerImpl(config);
#endif
}

}  // namespace

void RegisterSpdlogAdapter() {
  LoggerRegistry::RegisterAdapter("spdlog", CreateSpdlogLogger);
}

}  // namespace mgkl::logkit
