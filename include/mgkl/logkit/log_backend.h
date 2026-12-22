#ifndef MGKL_LOGKIT_LOG_BACKEND_H_
#define MGKL_LOGKIT_LOG_BACKEND_H_

#include "mgkl/logkit/log_record.h"

namespace mgkl::logkit {

// The single backend SPI.
//
// Implementations must be thread-safe: Write() and Flush() may be called
// concurrently from multiple threads. Write() must not retain references to
// |record| after returning and must not throw.
class LogBackend {
 public:
  virtual ~LogBackend() = default;

  virtual void Write(const LogRecord& record) = 0;
  virtual void Flush() = 0;
};

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_LOG_BACKEND_H_
