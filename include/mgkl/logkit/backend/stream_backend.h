#ifndef MGKL_LOGKIT_BACKEND_STREAM_BACKEND_H_
#define MGKL_LOGKIT_BACKEND_STREAM_BACKEND_H_

#include <cstdio>
#include <memory>
#include <mutex>

#include "mgkl/logkit/formatter/formatter.h"
#include "mgkl/logkit/log_backend.h"

namespace mgkl::logkit {

// Writes formatted records to a non-owned C stream (e.g. stderr).
class StreamBackend final : public LogBackend {
 public:
  StreamBackend(FILE* stream, std::shared_ptr<Formatter> formatter);

  void Write(const LogRecord& record) override;
  void Flush() override;

 private:
  FILE* stream_;
  std::shared_ptr<Formatter> formatter_;
  std::mutex mutex_;
};

// Returns true if |stream| refers to a terminal.
bool IsTty(FILE* stream) noexcept;

}  // namespace mgkl::logkit

#endif  // MGKL_LOGKIT_BACKEND_STREAM_BACKEND_H_
