#include "mgkl/logkit/adapter/spdlog.h"

#include <memory>
#include <string>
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

Logger CreateSpdlogLogger(const SpdlogConfig& config) {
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
    if (config.max_files > 0 && config.max_file_size > 0) {
      sinks.push_back(
          std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
              filename, config.max_file_size, config.max_files));
    } else {
      sinks.push_back(
          std::make_shared<spdlog::sinks::basic_file_sink_mt>(filename));
    }
  }

  if (!config.pattern.empty()) {
    for (const auto& sink : sinks) sink->set_pattern(config.pattern);
  }

  auto logger = std::make_shared<spdlog::logger>(
      "mgkl_logkit", sinks.begin(), sinks.end());
  // The frontend Logger owns level filtering.
  logger->set_level(spdlog::level::trace);
  return detail::LoggerAccess::Make(
      config.level, std::make_shared<SpdlogBackend>(std::move(logger)));
}

}  // namespace

Logger SpdlogConfig::CreateLogger() const {
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || \
    defined(_CPPUNWIND)
  try {
    return CreateSpdlogLogger(*this);
  } catch (...) {
    return detail::LoggerAccess::Make(level, nullptr);
  }
#else
  return CreateSpdlogLogger(*this);
#endif
}

}  // namespace mgkl::logkit
