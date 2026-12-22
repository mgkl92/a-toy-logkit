#include "mgkl/logkit/backend/glog_backend.h"

#include <glog/logging.h>

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>

#include "internal/backend.h"

namespace mgkl::logkit {
namespace {

int ToGlogSeverity(Level level) {
  switch (level) {
    case Level::kWarn:
      return google::GLOG_WARNING;
    case Level::kError:
    case Level::kCritical:
      return google::GLOG_ERROR;
    case Level::kTrace:
    case Level::kDebug:
    case Level::kInfo:
    case Level::kOff:
      return google::GLOG_INFO;
  }
  return google::GLOG_INFO;
}

class GlogBackend final : public LoggerBackend {
 public:
  void Write(const LogRecord& record) override {
    if (record.level == Level::kOff) return;
    google::LogMessage(record.location.file,
                       static_cast<int>(record.location.line),
                       ToGlogSeverity(record.level))
            .stream()
        << record.message;
  }

  void Flush() override { google::FlushLogFiles(google::GLOG_INFO); }
};

void InitGlogOnce() {
  static std::once_flag once;
  std::call_once(once, [] { google::InitGoogleLogging("mgkl_logkit"); });
}

std::mutex& GlogMutex() {
  static std::mutex mutex;
  return mutex;
}

std::optional<Logger> CreateGlogLogger(const GlogConfig& config) {
  if (!config.console && !config.file.has_value()) {
    return std::nullopt;
  }

  InitGlogOnce();
  std::lock_guard<std::mutex> lock(GlogMutex());

  std::string log_dir = config.log_dir;
  if (log_dir.empty() && config.file.has_value()) {
    log_dir = config.file->parent_path().string();
  }
  if (!log_dir.empty()) FLAGS_log_dir = log_dir;

  if (config.console) {
    if (config.file.has_value()) {
      FLAGS_logtostderr = false;
      FLAGS_alsologtostderr = true;
    } else {
      FLAGS_logtostderr = true;
      FLAGS_alsologtostderr = false;
    }
  } else {
    FLAGS_logtostderr = false;
    FLAGS_alsologtostderr = false;
  }
  FLAGS_colorlogtostderr = config.color;
  FLAGS_minloglevel = 0;

  return detail::LoggerAccess::Make(config.level,
                                    std::make_shared<GlogBackend>());
}

}  // namespace

std::optional<Logger> LoggerFactory<GlogConfig>::Create(
    const GlogConfig& config) noexcept {
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
  try {
    return CreateGlogLogger(config);
  } catch (...) {
    return std::nullopt;
  }
#else
  return CreateGlogLogger(config);
#endif
}

}  // namespace mgkl::logkit
