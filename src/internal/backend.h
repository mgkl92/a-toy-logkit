#ifndef MGKL_LOGKIT_INTERNAL_BACKEND_H_
#define MGKL_LOGKIT_INTERNAL_BACKEND_H_

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>

#include "mgkl/logkit/log.h"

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

// Backend SPI. Implementations must be thread-safe and must not retain
// references to the record after Write() returns.
class LogBackend {
 public:
  virtual ~LogBackend() = default;

  virtual void Write(const LogRecord& record) = 0;
  virtual void Flush() = 0;
};

namespace detail {

struct LoggerAccess {
  static Logger Make(Level level, std::shared_ptr<LogBackend> backend);
  static Logger MakeDisabled(Level level = Level::kOff);
  static bool HasState(const Logger& logger);

  // Replace the target state in place. Returns the previous backend when it
  // differs from the new one; the caller is responsible for flushing it.
  static std::shared_ptr<LogBackend> Reset(Logger& target,
                                           const Logger& source);
  static std::shared_ptr<LogBackend> Reset(
      Logger& target, Level level, std::shared_ptr<LogBackend> backend);
};

}  // namespace detail

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_INTERNAL_BACKEND_H_
