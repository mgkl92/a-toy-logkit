#include "mgkl/logkit/backend/glog_backend.h"

#include <glog/logging.h>

#include <memory>
#include <mutex>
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
  void Write(Level level, const char* file, std::uint32_t line_number,
             const char*, const std::string& message) override {
    if (level == Level::kOff) return;
    google::LogMessage(file, static_cast<int>(line_number),
                       ToGlogSeverity(level))
            .stream()
        << message;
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

std::unique_ptr<LoggerBackend> CreateGlogBackend(const GlogConfig& cfg) {
  if (!cfg.console && !cfg.file.has_value()) {
    return nullptr;
  }

  InitGlogOnce();
  std::lock_guard<std::mutex> lock(GlogMutex());

  std::string log_dir = cfg.log_dir;
  if (log_dir.empty() && cfg.file.has_value()) {
    log_dir = cfg.file->parent_path().string();
  }
  if (!log_dir.empty()) FLAGS_log_dir = log_dir;

  if (cfg.console) {
    if (cfg.file.has_value()) {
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
  FLAGS_colorlogtostderr = cfg.color;
  FLAGS_minloglevel = 0;

  return std::make_unique<GlogBackend>();
}

}  // namespace

bool LoggerInit<GlogConfig>::Run(const GlogConfig& cfg) noexcept {
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
  try {
    return detail::InstallLogger(cfg.level, CreateGlogBackend(cfg));
  } catch (...) {
    return false;
  }
#else
  return detail::InstallLogger(cfg.level, CreateGlogBackend(cfg));
#endif
}

}  // namespace mgkl::logkit
