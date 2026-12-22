#include "mgkl/logkit/adapters/glog_backend.h"

#include <glog/logging.h>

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

}  // namespace

void GlogBackend::Write(const LogRecord& record) {
  if (record.level == Level::kOff) return;
  google::LogMessage(record.location.file,
                     static_cast<int>(record.location.line),
                     ToGlogSeverity(record.level))
      .stream()
      << record.message;
}

void GlogBackend::Flush() { google::FlushLogFiles(google::GLOG_INFO); }

}  // namespace mgkl::logkit
