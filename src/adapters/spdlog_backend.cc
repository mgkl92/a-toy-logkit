#include "mgkl/logkit/adapters/spdlog_backend.h"

#include <memory>
#include <utility>

#include <spdlog/spdlog.h>

#include "mgkl/logkit/log_level.h"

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

}  // namespace

SpdlogBackend::SpdlogBackend(std::shared_ptr<spdlog::logger> logger)
    : logger_(std::move(logger)) {}

void SpdlogBackend::Write(const LogRecord& record) {
  if (!logger_) return;
  const spdlog::source_loc location(record.location.file,
                                    static_cast<int>(record.location.line),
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
  logger_->log(location, ToSpdlogLevel(record.level), "{}", record.message);
#endif
}

void SpdlogBackend::Flush() {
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

}  // namespace mgkl::logkit
