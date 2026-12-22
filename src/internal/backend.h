#ifndef MGKL_LOGKIT_INTERNAL_BACKEND_H_
#define MGKL_LOGKIT_INTERNAL_BACKEND_H_

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>

#include "mgkl/logkit/logger.h"

namespace mgkl::logkit {

struct SourceLocation {
  const char* file = "";
  std::uint32_t line = 0;
  const char* function = "";
};

struct LogRecord {
  Level level = Level::kInfo;
  std::chrono::system_clock::time_point timestamp;
  SourceLocation location;
  std::thread::id thread_id;
  std::string message;
};

class LoggerBackend {
 public:
  virtual ~LoggerBackend() = default;

  virtual void Write(const LogRecord& record) = 0;
  virtual void Flush() = 0;
};

namespace detail {

struct LoggerAccess {
  static Logger Make(Level level, std::shared_ptr<LoggerBackend> backend);
};

}  // namespace detail

}  // namespace mgkl::logkit

#endif
