#ifndef MGKL_LOGKIT_LOG_RECORD_H_
#define MGKL_LOGKIT_LOG_RECORD_H_

#include <chrono>
#include <cstdint>
#include <string>
#include <thread>

#include "mgkl/logkit/log_level.h"

namespace mgkl::logkit {

struct SourceLocation {
  const char* file = "";
  std::uint32_t line = 0;
  const char* function = "";
};

// Owns all strings so backends (including async ones) may copy or move it
// freely.
struct LogRecord {
  Level level = Level::kInfo;
  std::chrono::system_clock::time_point timestamp;
  SourceLocation location;
  std::string logger_name;
  std::thread::id thread_id;
  std::string message;
};

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_LOG_RECORD_H_
